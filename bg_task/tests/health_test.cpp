// Does the job see the right state of a real task?
#include <gtest/gtest.h>
#include <signal.h>

#include <chrono>
#include <cstdint>
#include <thread>

#include "bg_task/create_channel.hpp"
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

  // Watches for much longer than the timeout, from the first beat after the task's first sleep. A
  // loaded system delays the wake-up from that sleep most, because the process has just used the
  // CPU without a break since its start. That can exceed any timeout and is not what this checks.
  ::testing::AssertionResult stays_running() {
    wait_for_updates(1);
    (void)monitor.state();  // Takes in the beat given just before that update.
    std::this_thread::sleep_for(2 * kTimeout);
    if (!becomes(TaskState::Running)) return ::testing::AssertionFailure() << "never woke up";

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

// Counts beats between updates, so the task's period is one hour.
TEST_F(HealthTest, TaskBeatsAtTheHeartbeatPeriodOfItsChannel) {
  using test_channels::kSlowHeartbeat;
  const auto memory = bg_task::create_channel(channels.slow_health());
  const bg_task::Health& health = *memory;
  const auto task = start_task("MonitoredWithSlowHeartbeat");
  wait_for_updates(1);

  const std::uint32_t before = health.beats();
  std::this_thread::sleep_for(5 * kSlowHeartbeat);
  // A busy machine can only make it fewer. The default period would give 50.
  EXPECT_LE(health.beats() - before, 6U);
}

// Two more beats take at least one whole sleep between updates.
TEST_F(HealthTest, TaskWithAHeartbeatPeriodOfSecondsKeepsBeating) {
  const auto memory = bg_task::create_channel(channels.long_health());
  const bg_task::Health& health = *memory;
  const auto task = start_task("MonitoredWithLongHeartbeat");
  wait_for_updates(1);

  const std::uint32_t before = health.beats();
  EXPECT_TRUE(shm_transport_testing::eventually([&] { return health.beats() - before >= 2; }));
  EXPECT_FALSE(health.stopped());
}

TEST_F(HealthTest, HangingTaskIsUnresponsive) {
  const auto task = start_task("MonitoredHangsInUpdate");
  EXPECT_TRUE(becomes(TaskState::Running));
  EXPECT_TRUE(becomes(TaskState::Unresponsive));
}

}  // namespace
