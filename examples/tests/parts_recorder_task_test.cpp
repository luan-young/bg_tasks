// The test plays the job. What a line looks like is tested in work/tests/parts_recorder_test.cpp.
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <optional>
#include <string>

#include "bg_task/create_channel.hpp"
#include "bg_task_testing/task_process.hpp"
#include "robot_channels.hpp"
#include "robot_work_testing/files_test.hpp"
#include "shm_transport_testing/deadline.hpp"

namespace {

using bg_task_testing::TaskProcess;
using shm_transport::PushStatus;
using shm_transport_testing::eventually;
using ::testing::HasSubstr;

class PartsRecorderTaskTest : public FilesTest {
 protected:
  TaskProcess start_recorder() const {
    return TaskProcess{{PROGRAM_DIRECTORY "/parts_recorder", reference, output}};
  }

  // The recorder then stops by itself.
  void end_the_job() {
    parts_memory.reset();
    health_memory.reset();
  }

  const std::string reference = write_file("reference.csv",
                                           "finished_ms,diameter_mm\n"
                                           "100,25\n"
                                           "200,25.5\n");
  std::string output = directory / "recorded.csv";

  std::optional<shm_transport::SharedMemory<robot::PartsChannel>> parts_memory{
      bg_task::create_channel(robot::kParts)};
  std::optional<shm_transport::SharedMemory<bg_task::Health>> health_memory{
      bg_task::create_channel(robot::kRecorderHealth)};
  robot::PartsChannel::Producer parts{**parts_memory};
};

TEST_F(PartsRecorderTaskTest, RecordsPartsWhileTheJobRuns) {
  const auto recorder = start_recorder();
  ASSERT_EQ(parts.push({.number = 1, .finished_ms = 100, .diameter_mm = 25}), PushStatus::Ok);
  ASSERT_EQ(parts.push({.number = 2, .finished_ms = 200, .diameter_mm = 25.5}), PushStatus::Ok);
  EXPECT_TRUE(eventually([&] { return read_lines(output).size() == 3; })) << "header and 2 parts";
}

TEST_F(PartsRecorderTaskTest, RecordsThePartsStillQueuedWhenTheJobEnds) {
  auto recorder = start_recorder();
  // The header shows that the recorder is attached.
  ASSERT_TRUE(eventually([&] { return read_lines(output).size() == 1; }));
  ASSERT_EQ(parts.push({.number = 1, .finished_ms = 100, .diameter_mm = 25}), PushStatus::Ok);
  ASSERT_EQ(parts.push({.number = 2, .finished_ms = 200, .diameter_mm = 25.5}), PushStatus::Ok);
  end_the_job();
  EXPECT_EQ(recorder.exit_code(), 0);
  EXPECT_EQ(read_lines(output).size(), 3U) << "header and 2 parts";
}

TEST_F(PartsRecorderTaskTest, FailsAtOnceIfItCannotWrite) {
  output = directory / "missing" / "recorded.csv";
  auto recorder = start_recorder();
  EXPECT_EQ(recorder.exit_code(), 1);
  EXPECT_THAT(recorder.error_output(), HasSubstr(output));
}

}  // namespace
