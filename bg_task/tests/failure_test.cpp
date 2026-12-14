// Does a task that cannot continue end with exit code 1 and a message that says why?
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <signal.h>

#include "task_test.hpp"

namespace {

using namespace test_channels;
using enum Call;
using ::testing::ElementsAre;
using ::testing::HasSubstr;

using ExceptionTest = ReportingTaskTest;

TEST_F(ExceptionTest, InConstructor) {
  auto task = start_task("ThrowsInConstructor");
  EXPECT_EQ(task.exit_code(), 1);
  EXPECT_THAT(task.error_output(), HasSubstr("broken constructor"));
  EXPECT_THAT(calls(), ElementsAre(Constructed, Destroyed));
}

TEST_F(ExceptionTest, InUpdate) {
  auto task = start_task("ThrowsInUpdate");
  EXPECT_EQ(task.exit_code(), 1);
  EXPECT_THAT(task.error_output(), HasSubstr("broken update"));
  EXPECT_THAT(calls(), ElementsAre(Constructed, Updated, Destroyed)) << "stop() is not called";
}

TEST_F(ExceptionTest, InStop) {
  auto task = start_task("ThrowsInStop");
  wait_for_updates(1);
  task.send(SIGTERM);
  EXPECT_EQ(task.exit_code(), 1);
  EXPECT_THAT(task.error_output(), HasSubstr("broken stop"));
  EXPECT_THAT(calls(), ElementsAre(Constructed, Updated, Stopped, Destroyed));
}

TEST_F(ExceptionTest, ThatIsNotAStdException) {
  auto task = start_task("ThrowsAnInt");
  EXPECT_EQ(task.exit_code(), 1);
  EXPECT_THAT(task.error_output(), HasSubstr("unknown exception"));
  EXPECT_THAT(calls(), ElementsAre(Constructed, Updated, Destroyed));
}

using OpenFailureTest = TaskTest;

TEST_F(OpenFailureTest, ChannelHasAnotherType) {
  // The job creates a Sums channel under the name where the task expects Events.
  const char* name = channels.events().name;
  const auto memory = bg_task::create_channel(bg_task::Channel<Sums>{name});
  auto task = start_task("ReportingTask");
  EXPECT_EQ(task.exit_code(), 1);
  EXPECT_THAT(task.error_output(), HasSubstr(name));
}

using OptionsTest = ReportingTaskTest;

TEST_F(OptionsTest, PeriodMustBePositive) {
  auto task = start_task("ReportingTaskWithZeroPeriod");
  EXPECT_EQ(task.exit_code(), 1);
  EXPECT_THAT(task.error_output(), HasSubstr("period must be positive"));
}

// Checked before the task waits for the job, which never creates the channel here.
TEST_F(OptionsTest, HeartbeatPeriodMustBePositive) {
  auto task = start_task("ReportingTaskWithZeroHeartbeat");
  EXPECT_EQ(task.exit_code(), 1);
  EXPECT_THAT(task.error_output(), HasSubstr("heartbeat period must be positive"));
}

using SecondTaskTest = ReportingTaskTest;

TEST_F(SecondTaskTest, IsRefusedAndTheFirstKeepsRunning) {
  auto first = start_task("ReportingTask");
  wait_until_constructed();

  auto second = start_task("ReportingTask");
  EXPECT_EQ(second.exit_code(), 1);
  EXPECT_THAT(second.error_output(), HasSubstr(channels.events().name));

  first.send(SIGTERM);
  EXPECT_EQ(first.exit_code(), 0);
}

}  // namespace
