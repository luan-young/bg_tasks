#include "robot_work/simulated_sensor.hpp"

#include <gtest/gtest.h>

namespace {

double average_of_1000(robot::SimulatedSensor& sensor) {
  double sum = 0;
  for (int i = 0; i < 1000; ++i) sum += sensor.read();
  return sum / 1000;
}

// The standard deviation of an average of 1000 readings is 0.016, so a difference of 0.2 is
// practically impossible.
TEST(SimulatedSensorTest, ReadsAround20) {
  robot::SimulatedSensor sensor;
  EXPECT_NEAR(average_of_1000(sensor), 20, 0.2);
}

TEST(SimulatedSensorTest, HeatingMovesTheReadings) {
  robot::SimulatedSensor sensor;
  sensor.heat(3);
  EXPECT_NEAR(average_of_1000(sensor), 23, 0.2);
  sensor.heat(-5);
  EXPECT_NEAR(average_of_1000(sensor), 18, 0.2);
}

}  // namespace
