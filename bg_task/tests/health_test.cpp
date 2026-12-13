// Does the job see the right state of a real task?
#include <gtest/gtest.h>
#include <signal.h>

#include <chrono>
#include <thread>

#include "bg_task/task_monitor.hpp"
#include "shm_transport_testing/deadline.hpp"
#include "task_test.hpp"

namespace {

using namespace std::chrono_literals;
using bg_task::TaskMonitor;
using bg_task::TaskState;

class HealthTest : public ReportingTaskTest {
 protected:
  static constexpr auto kTimeout = 500ms;

  bool becomes(TaskState expected) {
    return shm_transport_testing::eventually([&] { return monitor.state() == expected; });
  }

  // Watches for much longer than the timeout.
  ::testing::AssertionResult stays_running() {
    const auto start = TaskMonitor::Clock::now();
    auto last = start;
    while (last < start + 3 * kTimeout) {
      const auto now = TaskMonitor::Clock::now();
      const auto state = monitor.state(now);
      if (state != TaskState::Running) {
        return ::testing::AssertionFailure()
               << "state " << static_cast<int>(state) << " after " << (now - start) / 1ms << " ms, "
               << (now - last) / 1ms << " ms after the previous check";
      }
      last = now;
      std::this_thread::sleep_for(1ms);
    }
    return ::testing::AssertionSuccess();
  }

  TaskMonitor monitor{channels.health(), kTimeout};
};

TEST_F(HealthTest, TaskIsRunningUntilItIsStopped) {
  EXPECT_EQ(monitor.state(), TaskState::NotStarted);
  auto task = start_task("MonitoredTask");
  EXPECT_TRUE(becomes(TaskState::Running));
  EXPECT_TRUE(stays_running());
  task.send(SIGTERM);
  EXPECT_TRUE(becomes(TaskState::Stopped));
}

TEST_F(HealthTest, TaskWithALongPeriodStaysRunning) {
  const auto task = start_task("MonitoredTaskWithOneHourPeriod");
  EXPECT_TRUE(becomes(TaskState::Running));
  EXPECT_TRUE(stays_running());
}

TEST_F(HealthTest, CustomLoopStaysRunning) {
  const auto task = start_task("MonitoredCustomLoop");
  EXPECT_TRUE(becomes(TaskState::Running));
  EXPECT_TRUE(stays_running());
}

TEST_F(HealthTest, TaskThatThrowsIsStopped) {
  const auto task = start_task("MonitoredThrowsInUpdate");
  EXPECT_TRUE(becomes(TaskState::Stopped));
}

TEST_F(HealthTest, KilledTaskIsUnresponsive) {
  auto task = start_task("MonitoredTask");
  EXPECT_TRUE(becomes(TaskState::Running));
  task.send(SIGKILL);
  EXPECT_TRUE(becomes(TaskState::Unresponsive));
}

TEST_F(HealthTest, HangingTaskIsUnresponsive) {
  const auto task = start_task("MonitoredHangsInUpdate");
  EXPECT_TRUE(becomes(TaskState::Running));
  EXPECT_TRUE(becomes(TaskState::Unresponsive));
}

}  // namespace
