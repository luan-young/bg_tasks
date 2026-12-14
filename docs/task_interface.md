# Work item: the task interface

Build `bg_task/`: the interface users write tasks against, and the code that runs a task in its own executable. Read `CLAUDE.md` and `docs/interview_task.md` first; this file only adds what they do not say.

## Agreed design

```cpp
// robot_channels.hpp: the contract, included by both the job and the task
inline constexpr bg_task::Channel<Queue<ForceSample, 256>> kForceSamples{"force_samples"};
inline constexpr bg_task::Channel<Latest<ForceStat>> kForceStat{"force_stat"};

// force_monitor.cpp: everything a user writes
class ForceMonitor : public bg_task::Task {
 public:
  ForceMonitor(bg_task::Context& ctx, double threshold)
      : samples_{ctx.open(kForceSamples)}, stat_{ctx.open(kForceStat)}, threshold_{threshold} {}

  void update() override;  // required, called every period
  // void stop() override; // optional, e.g. drain and flush a file

 private:
  Queue<ForceSample, 256>::Consumer samples_;
  Latest<ForceStat>::Writer stat_;
  double threshold_;
};

int main() { return bg_task::run<ForceMonitor>({.period = 10ms}, /*threshold=*/50.0); }
```

| Decision | Why |
|---|---|
| Each task is its own executable; the job never forks or spawns it | Independent builds, and no inherited real-time priority, affinity or threads |
| Constructor, `update()`, `stop()`; no `init`/`start`/`uninitialize` | Without pause and resume, the extra hooks always run back to back. Endpoints cannot be default constructed or moved, so an `init()` would force `std::optional` members |
| No `IOTask` class | A user who owns the loop passes a function to `run` and calls `Context::heartbeat_and_check_stop()` in it. One call does both, so neither can be forgotten |
| `Task` is not a template | Only `Context::open` sees the channel type |
| The job creates every channel; a task opens it and waits until it exists | The job never waits, and start order does not matter |
| A channel can be opened once | Each endpoint's private state dies with its process, so a restarted task cannot reattach |
| A launcher (script or systemd) owns start and stop | Stopping the job is enough: the tasks notice and stop by themselves. `SIGTERM` also stops a task, and `SIGKILL` is the fallback for one that hangs |
| The heartbeat is updated by the loop, not a helper thread | A thread would report "alive" while `update()` hangs. The timeout must exceed the longest `update()`, or the update calls `heartbeat_and_check_stop()` itself |
| The job detects a dead task by heartbeat (`TaskMonitor`) | Wait-free, and also detects a hang. Checking a file lock would be a system call in the cycle |
| A task detects a dead job by the file lock on its channels | Exact, with no timeout and no work for the job. It does not detect a job that hangs |

## Steps

Each step goes through the TDD gate in `CLAUDE.md`. All are done.

1. **`shm_transport`: `SharedMemory<T>`.** Named memory with create, open, type check and claim.
2. **`bg_task`: `Task`, `Context`, `Channel`, `run`.** Tested with real child executables.
3. **Health.** `TaskMonitor` shows the job whether a task runs, hangs or has stopped, and a task stops when its job is gone.
4. **Examples.** Sensor statistics, a parts recorder, the simulated job and the launcher script.

## Requirements

1. A user adds a task by writing one small type and a one-line `main`, with no process, signal or shared memory code and no change to either library.
2. Channels work in both directions, and the user picks `Latest` or `Queue` for each.
3. A task that crashes, throws, hangs or exits early never blocks or crashes the job.
4. A task stops after the current `update()` on `SIGTERM` or `SIGINT`, without waiting for the rest of the period, and also while waiting for a channel to be created.
5. An exception in a task becomes a message and a non-zero exit code.
6. The job can find out whether a task is still running (step 3).

## Pitfalls

- An `update()` that pops until the queue is empty may never return if the job is faster. Pop at most `N` values per update.
- The loop must skip missed periods after a long `update()`, not run them in a burst.
- Waiting for a task to stop blocks, so it belongs to the launcher, never to the cycle.
- First access to mapped memory causes page faults. Touch it during setup.
- Every wait in a test needs a deadline, and failed stubs must not hang the suite.
- TSan does not relate two mappings of the same memory, so it cannot check the handover between `create` and `open`.

## For the "left out" list

- Restarting a task while the job runs. It would need a new channel generation.
- The type check compares type name, size and alignment. It does not detect reordered fields of the same size, which can happen if the job and a task are built from different versions of a header.
- `Fault` catches impossible bookkeeping values, not plausible wrong ones or damaged payloads (that would need a checksum).
- Real-time setup of the example job (`SCHED_FIFO`, `mlockall`, CPU isolation). Without it, the operating system decides how late a cycle starts.
- Channels between two tasks. One end is always the job.

## Carried over, not part of this item

- The test `LatestTest.SecondWriterFaultsWhenHandedTheSlotItAlreadyOwns` was added after the user approved the transport tests, and has not been explicitly reviewed.
- The development machine is a VirtualBox VM that stalls. A loop that only sleeps 1 ms at a time, without any of our code, woke up to 192 ms late, and 484 ms late while the example ran.
- `HealthTest.TaskIsRunningUntilItIsStopped` failed once under `asan`. Its output was not saved, and thousands of repeats did not reproduce it. A stall longer than the 500 ms timeout of the test is the likely cause, but not proven.
- The example job prints its slowest cycle work: 0.04 to 0.21 ms in ten runs on that VM, stalls included. A real worst case against the 1 ms cycle needs a real-time setup on real hardware.
