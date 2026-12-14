#pragma once

#include <gtest/gtest.h>
#include <unistd.h>

#include <algorithm>
#include <cstddef>
#include <ostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "bg_task/create_channel.hpp"
#include "bg_task_testing/task_process.hpp"
#include "shm_transport_testing/deadline.hpp"
#include "test_channels.hpp"

namespace test_channels {
/// Makes a failed comparison print names instead of numbers.
inline void PrintTo(Call call, std::ostream* out) {
  switch (call) {
    case Call::Constructed:
      *out << "Constructed";
      return;
    case Call::Updated:
      *out << "Updated";
      return;
    case Call::Stopped:
      *out << "Stopped";
      return;
    case Call::Destroyed:
      *out << "Destroyed";
      return;
  }
}
}  // namespace test_channels

/// The test process plays two roles: the job, which creates the channels, and the launcher, which
/// starts and stops the task. The task runs in another process, from test_tasks.cpp.
class TaskTest : public ::testing::Test {
 protected:
  /// Starts the task with this name in test_tasks.cpp. It is killed when the result is destroyed.
  [[nodiscard]] bg_task_testing::TaskProcess start_task(const std::string& name) const {
    return bg_task_testing::TaskProcess{{TEST_TASKS_PROGRAM, name, prefix_}};
  }

 private:
  const std::string prefix_ = "bg_task_test_" + std::to_string(::getpid()) + "_" +
                              ::testing::UnitTest::GetInstance()->current_test_info()->name();

 protected:
  const test_channels::Channels channels{prefix_};
};

/// For the tasks that report the calls the framework makes to them.
class ReportingTaskTest : public TaskTest {
 protected:
  // Both throw, which fails the test, if it takes longer than 5 seconds.
  void wait_until_constructed() { wait_for(test_channels::Call::Constructed, 1); }
  void wait_for_updates(int count) { wait_for(test_channels::Call::Updated, count); }

  /// Every call reported so far, oldest first.
  const std::vector<test_channels::Event>& events() {
    test_channels::Event event{};
    while (consumer_.pop(event) == shm_transport::PopStatus::Ok) events_.push_back(event);
    return events_;
  }

  /// The same without the times. Updates in a row count as one, because their number varies.
  std::vector<test_channels::Call> calls() {
    std::vector<test_channels::Call> result;
    for (const auto& event : events()) {
      if (result.empty() || result.back() != event.call) result.push_back(event.call);
    }
    return result;
  }

 private:
  void wait_for(test_channels::Call call, int count) {
    const bool reported = shm_transport_testing::eventually(
        [&] { return std::ranges::count(events(), call, &test_channels::Event::call) >= count; });
    if (!reported) throw std::runtime_error("the task did not report the expected calls in time");
  }

  shm_transport::SharedMemory<test_channels::Events> memory_ =
      bg_task::create_channel(channels.events());
  test_channels::Events::Consumer consumer_{*memory_};
  std::vector<test_channels::Event> events_;
};
