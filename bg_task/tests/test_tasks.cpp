// The program that the tests start. It runs one of the tasks below:
//
//   bg_task_test_tasks <task name> <channel prefix>
#include <chrono>
#include <iostream>
#include <stdexcept>
#include <string>
#include <thread>

#include "bg_task/context.hpp"
#include "bg_task/run.hpp"
#include "bg_task/task.hpp"
#include "test_channels.hpp"

namespace {

using namespace std::chrono_literals;
using namespace shm_transport;
using namespace test_channels;

// Receives numbers from the job and returns their sum.
class SumTask : public bg_task::Task {
 public:
  SumTask(bg_task::Context& context, const Channels& channels)
      : numbers_{context.open(channels.numbers())}, sums_{context.open(channels.sums())} {}

  void update() override {
    double number = 0;
    for (int i = 0; i < 16 && numbers_.pop(number) == PopStatus::Ok; ++i) {
      sum_.total += number;
      ++sum_.count;
    }
    if (sums_.write(sum_) != WriteStatus::Ok) throw std::runtime_error("sums channel fault");
  }

 private:
  Numbers::Consumer numbers_;
  Sums::Writer sums_;
  Sum sum_{};
};

// Reports every call the framework makes. The tasks below change one thing about it.
class ReportingTask : public bg_task::Task {
 public:
  ReportingTask(bg_task::Context& context, const Channels& channels)
      : events_{context.open(channels.events())} {
    report(Call::Constructed);
  }
  ~ReportingTask() override { report(Call::Destroyed); }
  ReportingTask(const ReportingTask&) = delete;
  ReportingTask& operator=(const ReportingTask&) = delete;

  void update() override { report(Call::Updated); }
  void stop() override { report(Call::Stopped); }

 private:
  void report(Call call) {
    // The queue has room for far more events than any test waits for.
    (void)events_.push({.call = call, .time = std::chrono::steady_clock::now()});
  }

  Events::Producer events_;
};

class SlowFirstUpdate : public ReportingTask {
 public:
  using ReportingTask::ReportingTask;
  void update() override {
    if (first_) std::this_thread::sleep_for(10 * kPeriod);
    first_ = false;
    ReportingTask::update();
  }

 private:
  bool first_ = true;
};

class WaitsForMissingChannel : public ReportingTask {
 public:
  WaitsForMissingChannel(bg_task::Context& context, const Channels& channels)
      : ReportingTask{context, channels} {
    (void)context.open(channels.numbers());  // The test never creates it.
  }
};

class ThrowsInConstructor : public ReportingTask {
 public:
  ThrowsInConstructor(bg_task::Context& context, const Channels& channels)
      : ReportingTask{context, channels} {
    throw std::runtime_error("broken constructor");
  }
};

class ThrowsInUpdate : public ReportingTask {
 public:
  using ReportingTask::ReportingTask;
  void update() override {
    ReportingTask::update();
    throw std::runtime_error("broken update");
  }
};

class ThrowsInStop : public ReportingTask {
 public:
  using ReportingTask::ReportingTask;
  void stop() override {
    ReportingTask::stop();
    throw std::runtime_error("broken stop");
  }
};

class ThrowsAnInt : public ReportingTask {
 public:
  using ReportingTask::ReportingTask;
  void update() override {
    ReportingTask::update();
    throw 42;
  }
};

// Its first update never returns.
class HangsInUpdate : public ReportingTask {
 public:
  using ReportingTask::ReportingTask;
  void update() override {
    ReportingTask::update();
    while (true) std::this_thread::sleep_for(1h);
  }
};

// Reports on stderr instead, because the test ends the job that would read the events.
class PrintingTask : public bg_task::Task {
 public:
  PrintingTask(bg_task::Context& context, const Channels& channels)
      : numbers_{context.open(channels.numbers())} {
    std::cerr << "started\n";
  }
  void update() override {}
  void stop() override { std::cerr << "stopped\n"; }

 private:
  Numbers::Consumer numbers_;
};

// Not a Task: it owns its loop and calls update() and stop() itself.
void custom_loop(bg_task::Context& context, const Channels& channels) {
  ReportingTask reporter{context, channels};
  while (!context.heartbeat_and_check_stop()) {
    reporter.update();
    std::this_thread::sleep_for(kPeriod);
  }
  reporter.stop();
}

int run_task(const std::string& name, const Channels& channels) {
  using bg_task::run;
  const bg_task::Options options{.period = kPeriod};
  const bg_task::Options one_hour_period{.period = 1h};
  const bg_task::Options monitored{.period = kPeriod, .health = channels.health()};
  const bg_task::Options monitored_one_hour_period{.period = 1h, .health = channels.health()};

  if (name == "SumTask") return run<SumTask>(options, channels);
  if (name == "ReportingTask") return run<ReportingTask>(options, channels);
  if (name == "ReportingTaskWithOneHourPeriod")
    return run<ReportingTask>(one_hour_period, channels);
  if (name == "ReportingTaskWithZeroPeriod") return run<ReportingTask>({.period = 0s}, channels);
  if (name == "SlowFirstUpdate") return run<SlowFirstUpdate>(options, channels);
  if (name == "WaitsForMissingChannel") return run<WaitsForMissingChannel>(options, channels);
  if (name == "ThrowsInConstructor") return run<ThrowsInConstructor>(options, channels);
  if (name == "ThrowsInUpdate") return run<ThrowsInUpdate>(options, channels);
  if (name == "ThrowsInStop") return run<ThrowsInStop>(options, channels);
  if (name == "ThrowsAnInt") return run<ThrowsAnInt>(options, channels);
  if (name == "PrintingTaskWithOneHourPeriod") return run<PrintingTask>(one_hour_period, channels);
  if (name == "MonitoredTask") return run<ReportingTask>(monitored, channels);
  if (name == "MonitoredTaskWithOneHourPeriod") {
    return run<ReportingTask>(monitored_one_hour_period, channels);
  }
  if (name == "MonitoredWithSlowHeartbeat") {
    return run<ReportingTask>({.period = 1h, .health = channels.slow_health()}, channels);
  }
  if (name == "MonitoredWithLongHeartbeat") {
    return run<ReportingTask>({.period = 1h, .health = channels.long_health()}, channels);
  }
  if (name == "ReportingTaskWithZeroHeartbeat") {
    return run<ReportingTask>(
        {.period = kPeriod, .health = {.name = channels.health().name, .heartbeat = 0ns}},
        channels);
  }
  if (name == "MonitoredThrowsInUpdate") return run<ThrowsInUpdate>(monitored, channels);
  if (name == "MonitoredHangsInUpdate") return run<HangsInUpdate>(monitored, channels);
  if (name == "MonitoredCustomLoop") {
    return run([&](bg_task::Context& context) { custom_loop(context, channels); },
               channels.health());
  }
  if (name == "CustomLoop") {
    return run([&](bg_task::Context& context) { custom_loop(context, channels); });
  }
  std::cerr << "unknown test task: " << name << '\n';
  return 99;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc != 3) return 99;
  return run_task(argv[1], Channels{argv[2]});
}
