// Does the framework call the task's functions in the right order and at the right time, and does
// the task stop when asked?
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <signal.h>

#include "task_test.hpp"

namespace {

using enum test_channels::Call;
using test_channels::kPeriod;
using ::testing::ElementsAre;

using LifecycleTest = ReportingTaskTest;

TEST_F(LifecycleTest, SigtermStopsTheTaskCleanly) {
  auto task = start_task("ReportingTask");
  wait_for_updates(3);
  task.send(SIGTERM);
  EXPECT_EQ(task.exit_code(), 0);
  EXPECT_THAT(calls(), ElementsAre(Constructed, Updated, Stopped, Destroyed));
}

TEST_F(LifecycleTest, SigintStopsTheTaskCleanly) {
  auto task = start_task("ReportingTask");
  wait_for_updates(3);
  task.send(SIGINT);
  EXPECT_EQ(task.exit_code(), 0);
  EXPECT_THAT(calls(), ElementsAre(Constructed, Updated, Stopped, Destroyed));
}

TEST_F(LifecycleTest, StoppingDoesNotWaitForTheNextPeriod) {
  auto task = start_task("ReportingTaskWithOneHourPeriod");
  wait_for_updates(1);
  task.send(SIGTERM);
  EXPECT_EQ(task.exit_code(), 0);
}

TEST_F(LifecycleTest, TaskWaitingForAChannelCanBeStopped) {
  auto task = start_task("WaitsForMissingChannel");
  wait_until_constructed();
  task.send(SIGTERM);
  EXPECT_EQ(task.exit_code(), 0);
  EXPECT_THAT(calls(), ElementsAre(Constructed, Destroyed)) << "it never got to run";
}

TEST_F(LifecycleTest, CustomLoopRunsUntilAskedToStop) {
  auto task = start_task("CustomLoop");
  wait_for_updates(3);
  task.send(SIGTERM);
  EXPECT_EQ(task.exit_code(), 0);
  EXPECT_THAT(calls(), ElementsAre(Constructed, Updated, Stopped, Destroyed));
}

// The timing tests check only that updates do not come too early. That holds on a busy machine,
// where they may come late.

TEST_F(LifecycleTest, UpdatesAreOnePeriodApart) {
  const auto task = start_task("ReportingTask");
  wait_for_updates(11);
  const auto constructed = events().at(0).time;
  const auto eleventh_update = events().at(11).time;
  EXPECT_GE(eleventh_update - constructed, 10 * kPeriod);
}

TEST_F(LifecycleTest, MissedPeriodsAreSkippedInsteadOfCaughtUp) {
  const auto task = start_task("SlowFirstUpdate");  // It takes 10 periods.
  wait_for_updates(4);
  const auto end_of_slow_update = events().at(1).time;
  const auto third_update_after_it = events().at(4).time;
  // Catching up would run all three at once.
  EXPECT_GE(third_update_after_it - end_of_slow_update, 2 * kPeriod);
}

}  // namespace
