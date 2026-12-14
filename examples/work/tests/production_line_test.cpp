#include "robot_work/production_line.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>

namespace {

class ProductionLineTest : public ::testing::Test {
 protected:
  // The number of the part finished by now, or 0 if there is none.
  std::uint32_t take(double now_ms) {
    const auto part = line.take_finished(now_ms);
    return part ? part->number : 0;
  }

  robot::ProductionLine line{{{.number = 1, .finished_ms = 100, .diameter_mm = 25},
                              {.number = 2, .finished_ms = 200, .diameter_mm = 26},
                              {.number = 3, .finished_ms = 200, .diameter_mm = 27}}};
};

TEST_F(ProductionLineTest, PartIsFinishedAtItsTimeAndNotBefore) {
  EXPECT_EQ(take(99.9), 0U);
  EXPECT_EQ(take(100), 1U);
  EXPECT_EQ(take(100), 0U) << "each part only once";
}

TEST_F(ProductionLineTest, PartHasTheReferenceDiameterAndTheRealTime) {
  const auto part = line.take_finished(100.7);
  if (!part) FAIL() << "the part is due";
  EXPECT_EQ(part->diameter_mm, 25);
  EXPECT_EQ(part->finished_ms, 100.7);
}

TEST_F(ProductionLineTest, PartsDueTogetherComeInOrderUntilDone) {
  EXPECT_EQ(take(300), 1U);
  EXPECT_EQ(take(300), 2U);
  EXPECT_FALSE(line.done());
  EXPECT_EQ(take(300), 3U);
  EXPECT_TRUE(line.done());
  EXPECT_EQ(take(300), 0U);
}

}  // namespace
