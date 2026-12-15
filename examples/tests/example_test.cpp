// Runs the real programs together.
#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <cstddef>
#include <cstdio>
#include <string>

#include "bg_task_testing/task_process.hpp"
#include "robot_work_testing/files_test.hpp"

namespace {

using bg_task_testing::TaskProcess;

class ExampleTest : public FilesTest {
 protected:
  const std::string reference = write_file("reference.csv",
                                           "finished_ms,diameter_mm\n"
                                           "100,25.013\n"
                                           "150,24.991\n"
                                           "150,25.002\n"
                                           "300,25.020\n");
  const std::string output = directory / "recorded.csv";
};

TEST_F(ExampleTest, EveryPartIsRecordedUnchanged) {
  TaskProcess launcher{{LAUNCHER, PROGRAM_DIRECTORY, reference, output}};
  EXPECT_EQ(launcher.exit_code(), 0) << launcher.error_output();

  const auto lines = read_lines(output);
  ASSERT_EQ(lines.size(), 5U) << "the header and four parts";
  for (std::size_t i = 1; i < lines.size(); ++i) {
    unsigned number = 0;
    double finished = 0;
    double diameter = 0;
    double finished_difference = 0;
    double diameter_difference = 0;
    ASSERT_EQ(std::sscanf(lines[i].c_str(), "%u,%lf,%lf,%lf,%lf", &number, &finished, &diameter,
                          &finished_difference, &diameter_difference),
              5)
        << lines[i];
    EXPECT_EQ(number, i);
    EXPECT_EQ(diameter_difference, 0) << lines[i];
    // A part can be late on a busy machine, but never early.
    EXPECT_GE(finished_difference, 0) << lines[i];
  }
}

TEST_F(ExampleTest, JobFinishesWithoutItsTasks) {
  TaskProcess job{{PROGRAM_DIRECTORY "/robot_job", reference}};
  EXPECT_EQ(job.exit_code(), 0) << job.error_output();
}

// The tasks are already waiting for the job, so the launcher has to stop them.
TEST_F(ExampleTest, LauncherEndsWhenTheJobCannotStart) {
  TaskProcess launcher{{LAUNCHER, PROGRAM_DIRECTORY, directory / "missing.csv", output}};
  EXPECT_EQ(launcher.exit_code(), 1);
  EXPECT_THAT(launcher.error_output(), ::testing::HasSubstr("missing.csv"));
}

// The demo freezes both tasks with SIGSTOP while the job runs and resumes them after it ends.
TEST_F(ExampleTest, JobRunsOnWhileItsTasksAreFrozen) {
  // Long enough for the tasks to be frozen for more than the job's timeout of 500 ms.
  const auto long_reference = write_file("long_reference.csv",
                                         "finished_ms,diameter_mm\n"
                                         "200,25.013\n"
                                         "400,24.991\n"
                                         "2000,25.002\n"
                                         "2500,25.020\n");
  TaskProcess demo{{FROZEN_LAUNCHER, PROGRAM_DIRECTORY, long_reference, output}};
  EXPECT_EQ(demo.exit_code(), 0) << demo.error_output();
  EXPECT_THAT(demo.output(),
              ::testing::HasSubstr("parts recorder unresponsive, sensor statistics unresponsive"));
  EXPECT_EQ(read_lines(output).size(), 5U)
      << "the header and four parts: the queue keeps them until the recorder resumes";
}

}  // namespace
