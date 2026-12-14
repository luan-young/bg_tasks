#include "robot_work/moving_average.hpp"

#include <gtest/gtest.h>

namespace {

TEST(MovingAverageTest, AveragesAllValuesWhileThereAreFewerThanTheWindow) {
  robot::MovingAverage<10> average;
  average.add(10);
  EXPECT_DOUBLE_EQ(average.average(), 10);
  average.add(20);
  EXPECT_DOUBLE_EQ(average.average(), 15);
}

TEST(MovingAverageTest, ForgetsValuesOlderThanTheWindow) {
  robot::MovingAverage<10> average;
  for (int i = 0; i < 25; ++i) average.add(1000);
  for (int i = 1; i <= 10; ++i) average.add(i);
  EXPECT_DOUBLE_EQ(average.average(), 5.5) << "the average of 1 to 10";
}

}  // namespace
