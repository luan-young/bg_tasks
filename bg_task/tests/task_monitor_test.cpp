// Does TaskMonitor turn signs of life into the right state? There is no task here: the test beats
// itself, and passes in the time, so nothing sleeps.
#include "bg_task/task_monitor.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <stdexcept>

#include "shm_transport/shared_memory.hpp"
#include "task_test.hpp"

namespace {

using namespace std::chrono_literals;
using bg_task::TaskMonitor;
using bg_task::TaskState;

class TaskMonitorTest : public TaskTest {
 protected:
  TaskMonitor monitor{channels.health(), 100ms};
  // The task's side of the same channel.
  shm_transport::SharedMemory<bg_task::Health> task_memory =
      shm_transport::SharedMemory<bg_task::Health>::open(channels.health().name).value();
  bg_task::Health& task = *task_memory;

  const TaskMonitor::Clock::time_point start = TaskMonitor::Clock::now();
};

TEST_F(TaskMonitorTest, NotStartedUntilTheFirstBeat) {
  EXPECT_EQ(monitor.state(start), TaskState::NotStarted);
  EXPECT_EQ(monitor.state(start + 1h), TaskState::NotStarted);
  task.beat();
  EXPECT_EQ(monitor.state(start + 1h), TaskState::Running);
}

TEST_F(TaskMonitorTest, RunningWhileItBeatsWithinTheTimeout) {
  task.beat();
  EXPECT_EQ(monitor.state(start), TaskState::Running);
  EXPECT_EQ(monitor.state(start + 90ms), TaskState::Running);
  task.beat();
  EXPECT_EQ(monitor.state(start + 95ms), TaskState::Running);
  EXPECT_EQ(monitor.state(start + 190ms), TaskState::Running) << "95 ms after the last beat";
}

TEST_F(TaskMonitorTest, UnresponsiveAfterTheTimeoutUntilItBeatsAgain) {
  task.beat();
  EXPECT_EQ(monitor.state(start), TaskState::Running);
  EXPECT_EQ(monitor.state(start + 101ms), TaskState::Unresponsive);
  task.beat();
  EXPECT_EQ(monitor.state(start + 102ms), TaskState::Running);
}

TEST_F(TaskMonitorTest, StoppedIsSeenAtOnceAndIsPermanent) {
  task.beat();
  EXPECT_EQ(monitor.state(start), TaskState::Running);
  task.mark_stopped();
  EXPECT_EQ(monitor.state(start), TaskState::Stopped);
  EXPECT_EQ(monitor.state(start + 1h), TaskState::Stopped);
}

}  // namespace

namespace {

using TaskMonitorTimeoutTest = TaskTest;
using test_channels::kSlowHeartbeat;

// A running task goes up to its channel's heartbeat period without a beat, so a timeout that short
// would show it as Unresponsive between two beats.
TEST_F(TaskMonitorTimeoutTest, MustBeLongerThanTheHeartbeatPeriodOfTheChannel) {
  EXPECT_THROW(TaskMonitor(channels.health(), bg_task::kHeartbeatPeriod), std::invalid_argument)
      << "the default period";
  EXPECT_NO_THROW(TaskMonitor(channels.health(), bg_task::kHeartbeatPeriod + 1ns));
  EXPECT_THROW(TaskMonitor(channels.slow_health(), kSlowHeartbeat), std::invalid_argument);
  EXPECT_NO_THROW(TaskMonitor(channels.slow_health(), kSlowHeartbeat + 1ns));
}

TEST_F(TaskMonitorTimeoutTest, HeartbeatPeriodMustBePositive) {
  const bg_task::Channel<bg_task::Health> channel{.name = channels.health().name, .heartbeat = 0ns};
  EXPECT_THROW(TaskMonitor(channel, 1s), std::invalid_argument);
}

}  // namespace
