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

}  // namespace
