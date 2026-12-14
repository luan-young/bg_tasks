#include "robot_work/parts_recorder.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <stdexcept>
#include <vector>

#include "robot_work_testing/files_test.hpp"

namespace {

using ::testing::ElementsAre;
using ::testing::HasSubstr;
using ::testing::ThrowsMessage;

class PartsRecorderTest : public FilesTest {
 protected:
  const std::vector<robot::Part> reference{{.number = 1, .finished_ms = 100, .diameter_mm = 25},
                                           {.number = 2, .finished_ms = 200, .diameter_mm = 25.5}};
  const std::filesystem::path output = directory / "recorded.csv";
};

TEST_F(PartsRecorderTest, WritesEachPartWithItsDifferenceToTheReference) {
  robot::PartsRecorder recorder{reference, output};
  recorder.record({.number = 1, .finished_ms = 100.25, .diameter_mm = 25});
  recorder.record({.number = 2, .finished_ms = 199, .diameter_mm = 25.75});
  // Read while the recorder still exists: the lines must not wait in a buffer.
  EXPECT_THAT(
      read_lines(output),
      ElementsAre("part,finished_ms,diameter_mm,finished_difference_ms,diameter_difference_mm",
                  "1,100.250,25,0.250,0",  //
                  "2,199.000,25.75,-1.000,0.25"));
}

TEST_F(PartsRecorderTest, PartMissingInTheReferenceThrows) {
  robot::PartsRecorder recorder{reference, output};
  EXPECT_THAT([&] { recorder.record({.number = 3, .finished_ms = 300, .diameter_mm = 25}); },
              ThrowsMessage<std::runtime_error>(HasSubstr("part 3")));
}

TEST_F(PartsRecorderTest, UnwritableFileThrowsWithItsName) {
  EXPECT_THAT([&] { robot::PartsRecorder(reference, directory / "missing" / "recorded.csv"); },
              ThrowsMessage<std::runtime_error>(HasSubstr("recorded.csv")));
}

}  // namespace
