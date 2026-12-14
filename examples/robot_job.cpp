// Simulates the job and its 1 kHz main thread. It finishes each part of the reference file at the
// time given there, reports it to the recorder, and reads the sensor statistics.
//
//   robot_job <reference file>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <format>
#include <iostream>
#include <thread>

#include "bg_task/create_channel.hpp"
#include "bg_task/task_monitor.hpp"
#include "robot_channels.hpp"
#include "robot_work/production_line.hpp"
#include "robot_work/reference_file.hpp"

namespace {

using namespace std::chrono_literals;
using bg_task::TaskMonitor;
using bg_task::TaskState;
using Clock = std::chrono::steady_clock;

constexpr auto kCycle = 1ms;
constexpr auto kTaskTimeout = 500ms;
constexpr auto kTaskStartTimeout = 1s;

const char* to_string(TaskState state) {
  switch (state) {
    case TaskState::NotStarted:
      return "not started";
    case TaskState::Running:
      return "running";
    case TaskState::Unresponsive:
      return "unresponsive";
    case TaskState::Stopped:
      return "stopped";
  }
  return "unknown";
}

double to_ms(Clock::duration duration) {
  return std::chrono::duration<double, std::milli>{duration}.count();
}

// Only for the setup. Gives up after a while, because the job can do its work without the tasks.
void wait_for_tasks(TaskMonitor& first, TaskMonitor& second) {
  const auto deadline = Clock::now() + kTaskStartTimeout;
  while ((first.state() != TaskState::Running || second.state() != TaskState::Running) &&
         Clock::now() < deadline) {
    std::this_thread::sleep_for(kCycle);
  }
}

void run_job(const char* reference) {
  // Setup: everything that can block or allocate happens here.
  robot::ProductionLine line{robot::read_reference(reference)};
  const auto parts_memory = bg_task::create_channel(robot::kParts);
  const auto statistics_memory = bg_task::create_channel(robot::kStatistics);
  robot::PartsChannel::Producer parts{*parts_memory};
  robot::StatisticsChannel::Reader statistics_reader{*statistics_memory};
  TaskMonitor recorder{robot::kRecorderHealth, kTaskTimeout};
  TaskMonitor sensor{robot::kStatisticsHealth, kTaskTimeout};
  wait_for_tasks(recorder, sensor);

  robot::SensorStatistics statistics{};
  auto statistics_status = shm_transport::ReadStatus::Unset;
  auto recorder_state = TaskState::NotStarted;
  auto sensor_state = TaskState::NotStarted;
  std::uint32_t finished = 0;
  std::uint32_t not_sent = 0;
  std::uint64_t cycles = 0;
  Clock::duration slowest_work{0};
  Clock::duration latest_start{0};

  // The cycle: no locks, no allocation, no waiting for a task.
  const auto start = Clock::now();
  auto next = start;
  while (!line.done()) {
    next += kCycle;
    std::this_thread::sleep_until(next);
    const auto now = Clock::now();

    while (const auto part = line.take_finished(to_ms(now - start))) {
      ++finished;
      if (parts.push(*part) != shm_transport::PushStatus::Ok) ++not_sent;
    }
    statistics_status = statistics_reader.read(statistics);
    recorder_state = recorder.state(now);
    sensor_state = sensor.state(now);

    ++cycles;
    slowest_work = std::max(slowest_work, Clock::now() - now);
    latest_start = std::max(latest_start, now - next);
  }

  std::cout << std::format("parts finished:   {} ({} could not be sent to the recorder)\n",
                           finished, not_sent);
  if (statistics_status == shm_transport::ReadStatus::Fresh ||
      statistics_status == shm_transport::ReadStatus::Stale) {
    std::cout << std::format("sensor average:   {:.3f} (last 10 of {} readings)\n",
                             statistics.average, statistics.readings);
  } else {
    std::cout << "sensor average:   not available\n";
  }
  std::cout << std::format("tasks:            parts recorder {}, sensor statistics {}\n",
                           to_string(recorder_state), to_string(sensor_state))
            << std::format("cycles:           {}, slowest work {:.4f} ms, latest start {:.4f} ms\n",
                           cycles, to_ms(slowest_work), to_ms(latest_start));
  // Releasing the channels here tells the tasks to stop.
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 2) {
    std::cerr << "usage: robot_job <reference file>\n";
    return 2;
  }
  try {
    run_job(argv[1]);
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::cerr << "job failed: " << error.what() << '\n';
    return EXIT_FAILURE;
  }
}
