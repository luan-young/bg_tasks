# bg_tasks

A C++23 framework for background tasks that run beside a 1 kHz robot job. Each task is its own
executable and exchanges data with the job through shared memory. The job's side of every
exchange is wait-free, so a slow, hung or crashed task can never delay the job's cycle.

## Layout

| Directory | What it is |
|---|---|
| `shm_transport/` | The wait-free channels (`Latest`, `Queue`) and `SharedMemory`, which places a channel in named shared memory. Knows nothing about tasks. |
| `bg_task/common/` | What the job and its tasks share: `Channel`, which names a channel and fixes its type, and `Health`. |
| `bg_task/job/` | For the job: `create_endpoint`, which creates a channel and attaches the job's endpoint, and `TaskMonitor`, which watches a task. |
| `bg_task/task/` | For a task's program: the interface a task is written against (`Task`, `Context`, `run`). |
| `examples/` | A simulated job (`robot_job`), three example tasks, and launchers that run them (`run_*.sh`). |

The job links `bg_task_job` and each task links `bg_task_task`, so neither can include the other's
headers. The task side blocks signals and sleeps, which has no place in the job's cycle.

## Channels

Each channel has one writer and one reader, and one end is always the job.

- `Latest<T>`: only the newest value matters, for example a statistic or a motion plan.
- `Queue<T, N>`: every value matters, for example a recording. When the queue is full, a push is
  rejected and counted, never waited on.

`T` must be trivially copyable and must not contain pointers. Each endpoint keeps its state in
private memory and validates what it reads from shared memory. A corrupted channel reports a
permanent `Fault` instead of handing out bad data.

## Writing a task

Declare the channels in a header that the job and the task both include. If the task lives in a
separate code base, ship this header as a small interface package owned by the job: copying it by
hand risks a mismatch the type check cannot see, such as reordered fields or a different heartbeat
period.

```cpp
using StatisticsChannel = shm_transport::Latest<SensorStatistics>;
inline constexpr bg_task::Channel<StatisticsChannel> kStatistics{"robot_sensor_statistics"};
inline constexpr bg_task::Channel<bg_task::Health> kStatisticsHealth{"robot_statistics_health"};
```

A task opens its channels in its constructor, and the framework calls `update()` once per period:

```cpp
class SensorStatisticsTask : public bg_task::Task {
 public:
  explicit SensorStatisticsTask(bg_task::Context& context)
      : statistics_{context.open(robot::kStatistics)} {}

  void update() override { /* read the sensor, write the average */ }
  // void stop() override;  // optional: runs once when the task is asked to stop

 private:
  robot::StatisticsChannel::Writer statistics_;
};

int main() {
  return bg_task::run<SensorStatisticsTask>(
      {.period = std::chrono::milliseconds{5}, .health = robot::kStatisticsHealth});
}
```

`run` is the whole `main`:

- **Waiting for the job.** `open` waits until the job has created the channel, so the job and the
  tasks can start in any order.
- **Stopping.** The task stops after the current update when it receives `SIGTERM` or `SIGINT`, or
  when the job ends or crashes.
- **Errors.** An exception ends the task with a message on stderr and a non-zero exit code.

A task that waits on something other than a timer, such as a socket or the keyboard, can pass its
own loop to `run` instead. That loop must call `Context::heartbeat_and_check_stop()` at least once
per heartbeat period, so every blocking call in it needs a timeout. From
`examples/keyboard_sensor_task.cpp`:

```cpp
void read_keys_and_sensor(bg_task::Context& context) {
  robot::StatisticsChannel::Writer statistics{context.open(robot::kStatistics)};
  // ...
  while (!context.heartbeat_and_check_stop()) {
    // read the sensor every 5 ms, and in between wait for a key until the next reading
  }
}

int main() { return bg_task::run(read_keys_and_sensor, robot::kStatisticsHealth); }
```

## The job's side

During setup, before the cycle starts, the job creates each channel and attaches its endpoint in
one call. The result is the endpoint, and it removes the channel when destroyed:

```cpp
auto statistics = bg_task::create_endpoint<robot::StatisticsChannel::Reader>(robot::kStatistics);
bg_task::TaskMonitor sensor{robot::kStatisticsHealth, 500ms};
```

The timeout must be longer than the health channel's heartbeat period: 20 ms, unless the
channel's declaration sets another with `.heartbeat`. The task beats at that period while it waits
for its next update.

In the cycle, `statistics.read(...)` and `sensor.state()` are wait-free. `state()` reports whether
the task has not started yet, is running, is unresponsive or has stopped. When the job releases
its channels, the tasks notice and stop.

## Building and testing

The project needs GCC 13 or later, CMake 3.28, and the clang 19 tools for `tidy` and formatting.
The first configure downloads GoogleTest.

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
```

| Preset | What it does |
|---|---|
| `release` | Optimized build. |
| `asan` | AddressSanitizer and UndefinedBehaviorSanitizer. |
| `tsan` | ThreadSanitizer. The binaries must run under `setarch -R`; `ctest` does this. |
| `tidy` | Runs clang-tidy during the build. Has no tests. |

All presets treat compiler warnings as errors (`--compile-no-warning-as-error` turns this off).
`-DBG_TASKS_BUILD_TESTS=OFF` builds without the tests and without downloading GoogleTest.
Formatting is checked with `cmake --build --preset release --target format-check`.

## The examples

The examples simulate a robot that produces parts, with one task in each direction. The channels
are declared in `examples/robot_channels.hpp`, which all the programs include. What the tasks do
is plain C++ in `examples/work/`, which does not depend on the framework; each `*_task.cpp` only
connects it to its channels.

| Program | Direction | Channel | What it does |
|---|---|---|---|
| `robot_job` | | | The job. Runs a 1 ms cycle and finishes each part of a reference file at the time given there. At the end it prints what it received, the state of each task, and its cycle times. |
| `sensor_statistics` | task → job | `Latest<SensorStatistics>` | Reads a simulated temperature sensor (around 20 degrees) every 5 ms and gives the job the average of the last 10 readings. Only the newest average matters. |
| `parts_recorder` | job → task | `Queue<Part, 64>` | Receives every part the job finishes and writes it to a CSV file, with its difference from the reference part. Every part matters, so the recorder fails at exit if the job had to drop any. |
| `keyboard_sensor` | task → job | `Latest<SensorStatistics>` | `sensor_statistics` with its own loop instead of `update()`: it waits for keys between readings. `i` and `d` raise and lower the temperature by 1 degree, `q` ends the task. |

The reference files in `examples/data/` list the parts as `finished_ms,diameter_mm`:

| File | Parts | Job runs for |
|---|---|---|
| `parts_reference.csv` (default) | 20 | about 3 s |
| `parts_reference_1min.csv` | 20 | 1 minute |
| `parts_reference_1000.csv` | 1000 | 30 s |

### Running them

After a `release` build, each launcher starts the tasks and the job, in no particular order, and
waits for all of them. When the job finishes and releases its channels, the tasks stop by
themselves. All three take the same optional arguments: program directory (default
`build/release/examples`), reference file and output file (default `parts_recorded.csv` in the
program directory).

**`./examples/run_example.sh`** runs `sensor_statistics`, `parts_recorder` and the job:

```text
parts finished:   20 (0 could not be sent to the recorder)
sensor average:   20.010 (last 10 of 570 readings)
tasks:            parts recorder running, sensor statistics running
cycles:           2848, slowest work 0.0280 ms, latest start 0.8811 ms
```

"Slowest work" is the longest time the job spent in one cycle, transport included. "Latest start"
is how late the operating system woke the job for a cycle, which the example does not control (it
has no real-time setup). The recorded file holds each part next to its difference from the
reference:

```text
part,finished_ms,diameter_mm,finished_difference_ms,diameter_difference_mm
1,140.071,25.019,0.071,0
2,263.071,24.994,0.071,0
```

**`./examples/run_keyboard_example.sh`** runs `keyboard_sensor` in place of `sensor_statistics`.
Press `i` a few times and the sensor average the job prints rises accordingly. Press `q` and the
job reports the task as stopped while it keeps running. The default run lasts only about 3 s, so
use the 1-minute file to have time to type:

```sh
./examples/run_keyboard_example.sh "" examples/data/parts_reference_1min.csv
```

**`./examples/run_frozen_example.sh`** shows that a stopped task cannot delay the job. It freezes
both tasks with `SIGSTOP` 1 s after the start and continues them when the job has ended:

```text
tasks frozen:     sensor_statistics and parts_recorder, 1 s after the start
parts finished:   20 (0 could not be sent to the recorder)
sensor average:   19.911 (last 10 of 199 readings)
tasks:            parts recorder unresponsive, sensor statistics unresponsive
cycles:           2848, slowest work 0.0031 ms, latest start 1.3105 ms
```

The job reports both tasks unresponsive, its cycle times stay in the range of a normal run, and the
sensor average is the last one written before the freeze. The 20 parts fit in the queue, so once
continued, the recorder writes all of them and none is lost. With `parts_reference_1000.csv` they
do not: the job rejects the parts that find the queue full, counts them, and goes on without
waiting, and the recorder then exits with an error:

```text
parts finished:   1000 (903 could not be sent to the recorder)
...
background task failed: 903 parts were not recorded
```
