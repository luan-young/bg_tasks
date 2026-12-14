#include "robot_work/reference_file.hpp"

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <stdexcept>

#include "robot_work_testing/files_test.hpp"

namespace {

using ::testing::HasSubstr;
using ::testing::ThrowsMessage;

using ReferenceFileTest = FilesTest;

TEST_F(ReferenceFileTest, ReadsAndNumbersTheParts) {
  const auto path = write_file("reference.csv",
                               "finished_ms,diameter_mm\n"
                               "100,25.013\n"
                               "250.5,24.991\n");
  const auto parts = robot::read_reference(path);
  ASSERT_EQ(parts.size(), 2U);
  EXPECT_EQ(parts[0].number, 1U);
  EXPECT_EQ(parts[0].finished_ms, 100);
  EXPECT_EQ(parts[0].diameter_mm, 25.013);
  EXPECT_EQ(parts[1].number, 2U);
  EXPECT_EQ(parts[1].finished_ms, 250.5);
  EXPECT_EQ(parts[1].diameter_mm, 24.991);
}

TEST_F(ReferenceFileTest, MalformedLineThrowsWithItsNumber) {
  const auto path = write_file("reference.csv",
                               "finished_ms,diameter_mm\n"
                               "100,25.013\n"
                               "200,wide\n");
  EXPECT_THAT([&] { robot::read_reference(path); },
              ThrowsMessage<std::runtime_error>(HasSubstr("line 3")));
}

TEST_F(ReferenceFileTest, MissingFileThrowsWithItsName) {
  EXPECT_THAT([&] { robot::read_reference(directory / "missing.csv"); },
              ThrowsMessage<std::runtime_error>(HasSubstr("missing.csv")));
}

}  // namespace
