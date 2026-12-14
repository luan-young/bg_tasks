// Does a task stop by itself, without a signal, when the job is gone? Its period is one hour, so it
// has to notice while it waits for the next update.
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <sys/mman.h>
#include <unistd.h>

#include <optional>
#include <string>

#include "shm_transport_testing/child_process.hpp"
#include "shm_transport_testing/deadline.hpp"
#include "task_test.hpp"

namespace {

using namespace test_channels;
using shm_transport_testing::ChildProcess;
using shm_transport_testing::eventually;
using ::testing::HasSubstr;

class JobEndTest : public TaskTest {
 protected:
  // A killed job cannot remove its channel, so nothing else would until the next job.
  void TearDown() override { ::shm_unlink((std::string{"/"} + channels.numbers().name).c_str()); }

  static bool has_started(const bg_task_testing::TaskProcess& task) {
    return eventually([&] { return task.error_output().contains("started"); });
  }
};

TEST_F(JobEndTest, TaskStopsWhenTheJobReleasesItsChannels) {
  std::optional memory{bg_task::create_channel(channels.numbers())};
  auto task = start_task("PrintingTaskWithOneHourPeriod");
  ASSERT_TRUE(has_started(task));
  memory.reset();
  EXPECT_EQ(task.exit_code(), 0);
  EXPECT_THAT(task.error_output(), HasSubstr("stopped")) << "stop() must be called";
}

TEST_F(JobEndTest, TaskStopsWhenTheJobIsKilled) {
  ChildProcess job{[&] {
    const auto memory = bg_task::create_channel(channels.numbers());
    while (true) ::pause();
  }};
  auto task = start_task("PrintingTaskWithOneHourPeriod");
  ASSERT_TRUE(has_started(task));
  job.kill();
  EXPECT_EQ(task.exit_code(), 0);
  EXPECT_THAT(task.error_output(), HasSubstr("stopped")) << "stop() must be called";
}

}  // namespace
