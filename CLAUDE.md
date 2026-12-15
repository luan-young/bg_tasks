# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project

A C++23 framework for background tasks that run beside a 1 kHz robot job. Each task is its own executable and exchanges data with the job through shared memory.

This is a technical interview project that must be presentable in about 20 minutes, so keep it minimal. The focus is on two things:

1. The task interface: users must be able to create their own custom tasks easily.
2. The wait-free transport between job and task.

The original assignment is in `docs/interview_task.md`. Read it before making design decisions, and do not edit it. What it requires of the code:

- Generic: adding a new task or a new exchanged data type must not require changing `shm_transport/` or `bg_task/`.
- Safe: a background task must not corrupt data or make the system behave incorrectly.
- Data flows both ways, with at least two example tasks: one that gives data to the job and one that receives data from it.
- The presentation must cover assumptions, alternatives considered, what was left out, and evidence that the framework works. Raise these with the user when a design decision creates one.

**Status:** `shm_transport/` (`Latest`, `Queue`, `SharedMemory`) and `bg_task/` (`Channel`, `Health`; `create_endpoint`, `create_channel`, `TaskMonitor` for the job; `Task`, `Context`, `run` for a task) and `examples/` (including `keyboard_sensor`, the custom-loop example) are implemented. Update this line as components land.

## Workflow: TDD with an approval gate

For every new component or behavior:

1. Write the tests first, plus only the boilerplate needed to compile them (declarations and stub bodies). The build must succeed and the new tests must fail.
2. Stop, show the user the tests and the interface, and ask for approval. Do not implement before getting it.
3. After approval, implement the minimum that makes the tests pass. It is done when the `release`, `asan` and `tsan` tests pass, the `tidy` build is clean and `format-check` passes.

Approval covers only the tests that were shown; the next component starts again at step 1.

## Architecture

- `shm_transport/`: library for the shared memory communication. Owns the wait-free transport and knows nothing about tasks.
- `bg_task/`: the customizable background tasks, as three libraries so that each program sees only its own side. All keep their headers under `bg_task/` and their code in namespace `bg_task`, and all depend on `shm_transport`:
  - `common/` (`bg_task_common`, header-only): what the job and its tasks share, `Channel` and `Health`.
  - `job/` (`bg_task_job`): for the job, `create_endpoint` (or the lower-level `create_channel`) and `TaskMonitor`. Only setup code and wait-free calls.
  - `task/` (`bg_task_task`): for a task's program, `Task`, `Context` and `run`, the loop that runs a task in its own executable. It blocks signals and sleeps, so the job must never link it.
- `examples/`: the `robot_job` program, which simulates the job, one executable per example task, and the launchers `run_example.sh`, `run_keyboard_example.sh` and `run_frozen_example.sh` (all three call `launch` in `launch.sh`). Example tasks live here, not in `bg_task/`. What they do is plain C++ in `examples/work/`, which must not link the framework; the `*_task.cpp` files only connect it to the channels.

The job never forks or spawns a task. A launcher (script or systemd) starts and stops all the executables, in any start order.

Each library keeps public headers in `include/<library>/` (for `bg_task`, in `<side>/include/bg_task/`), sources in `src/` (`<side>/src/`), its own tests in `tests/`, and fakes, mocks and test helpers in `testing/` (header-only target `<library>_testing`, which only test executables may link). Source files are listed explicitly in the `CMakeLists.txt` files, so add new ones there.

Comments are concise and in Doxygen style. `///` documents a declaration (what it is, its contract, why the interface is so); the first sentence is the brief, and `@param`, `@return`, `@throws` appear only when they add something. Examples go in `@code`/`@endcode`, members and enumerators use a trailing `///<`, and a file-level comment starts with `/// @file`. `//` is for implementation notes: inside bodies, notes covering several declarations, and test `.cpp` files.

Each main class or function gets its own header, and its definitions go in the `.cpp` of the same name (`context.hpp`, `context.cpp`). Only small helpers tightly coupled to it may share the file.

The transport offers two channel types, each for one writer and one reader; a task picks one per direction:

- `Latest<T>`: only the newest value matters (motion plan, statistic).
- `Queue<T, N>`: every value matters (recording). When full, a push is rejected and counted, never waited on.

`SharedMemory<T>` puts a channel in named shared memory. The job creates it and one task opens it, once: a restarted task cannot reattach. The creator holds a file lock while it lives, which is how `open` tells a live channel from what a crashed job left behind.

The channel object lives in shared memory. The endpoints attached to it (`Writer`/`Reader`, `Producer`/`Consumer`) keep their own state in private memory, so a faulty peer cannot corrupt it. Anything read back from shared memory is validated, and an impossible value yields a permanent `Fault`. A channel cannot tell a dead peer from a quiet one. The job learns about a task from its heartbeat (`TaskMonitor`, wait-free), and a task learns about the job from the file lock (`SharedMemory::creator_is_alive`, a system call, so never for the cycle).

Constraints that follow from this design:

- The job has a 1 ms cycle. Its side of the transport must finish in a bounded number of steps whatever the task process is doing, including when it is slow, stopped or crashed. That rules out locks, unbounded retry loops, and allocation or blocking syscalls in the cycle. Setup work (creating and mapping memory) happens before the cycle starts.
- Wait-free is stronger than lock-free: a CAS loop or a plain seqlock reader can retry indefinitely and does not qualify.
- Data in shared memory must be trivially copyable and contain no pointers or references, since each process may map it at a different address. Atomics placed there must be `is_always_lock_free`.

Design decisions in the task interface, and why:

- The heartbeat is updated by the task's loop, not by a helper thread. A thread would report "alive" while `update()` hangs, so `TaskMonitor`'s timeout must exceed the slowest `update()`, or the update calls `heartbeat_and_check_stop()` itself.
- `Task` has a constructor, `update()` and `stop()`, and no `init`/`start` hooks. Without pause and resume, extra hooks always run back to back. Endpoints cannot be default constructed or moved, so an `init()` would force `std::optional` members.
- There is no separate class for a task that owns its loop: it passes a function to `run` and calls `Context::heartbeat_and_check_stop()`, which beats and checks for a stop in one call, so neither can be forgotten.
- `Task` is not a template. Only `Context::open` sees a channel's type.
- The heartbeat period is part of the health channel's declaration (`.heartbeat`, default `kHeartbeatPeriod`), so the task and the job's `TaskMonitor` read it from the same header, and `TaskMonitor` rejects a timeout that is not longer than it. A task without a health channel keeps the default, which also sets how soon it notices the end of the job.

Left out (to be presented as such):

- Restarting a task while the job runs. It would need a new channel generation.
- The type check compares type name, size and alignment. It does not detect reordered fields of the same size, which can happen if the job and a task are built from different versions of a header.
- `Fault` catches impossible bookkeeping values, not plausible wrong ones or damaged payloads (that would need a checksum).
- Real-time setup of the example job (`SCHED_FIFO`, `mlockall`, CPU isolation). Without it, the operating system decides how late a cycle starts.
- Channels between two tasks. One end is always the job.

## Commands

Presets are `release`, `asan` (with UBSan), `tsan` and `tidy` (clang-tidy during the build, findings are errors; no tests to run). Each builds in `build/<preset>`.

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
ctest --preset release -R <test-name-regex>             # single test
ctest --preset tsan -j16 --repeat until-fail:50         # stress
cmake --build --preset release --target format          # or format-check
./examples/run_example.sh                               # or run_keyboard_example.sh, run_frozen_example.sh
```

The first configure of each preset needs network access: GoogleTest is downloaded with `FetchContent`, not taken from the system.

`tsan` binaries must be started with `setarch -R` (the preset does this for `ctest`), or they abort with "unexpected memory mapping". TSan sees races between threads but not between processes, so every concurrent behavior needs a thread-based test as well as a process-based one. TSan also does not relate two mappings of the same memory, so it cannot check the handover between `create` and `open`.

Every wait in a test needs a deadline (`shm_transport_testing::eventually`), so that a failing stub cannot hang the suite.

## Toolchain

The development machine has GCC 13.3 and CMake 3.28. The clang tools are version 19 and installed only under suffixed names (`clang-tidy-19`, `clang-format-19`, `clang++-19`); CMake looks for those first. libstdc++ 13 lacks some C++23 features, notably `<print>` and `std::start_lifetime_as`; `std::expected` is available.
