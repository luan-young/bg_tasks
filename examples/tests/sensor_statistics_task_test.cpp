// The test plays the job.
#include <gtest/gtest.h>

#include "bg_task/create_channel.hpp"
#include "bg_task/create_endpoint.hpp"
#include "bg_task_testing/task_process.hpp"
#include "robot_channels.hpp"
#include "shm_transport_testing/deadline.hpp"

namespace {

using bg_task_testing::TaskProcess;
using shm_transport_testing::eventually;

TEST(SensorStatisticsTaskTest, GivesTheJobTheAverageOfTheSensor) {
  auto reader = bg_task::create_endpoint<robot::StatisticsChannel::Reader>(robot::kStatistics);
  const auto health = bg_task::create_channel(robot::kStatisticsHealth);
  const TaskProcess task{{PROGRAM_DIRECTORY "/sensor_statistics"}};

  robot::SensorStatistics statistics{};
  ASSERT_TRUE(eventually([&] {
    return reader.read(statistics) == shm_transport::ReadStatus::Fresh &&
           statistics.readings >= 100;
  }));
  // The sensor gives values around 20 with a standard deviation of 0.5, so it is practically
  // impossible that the average of the last 10 is off by 1.
  EXPECT_NEAR(statistics.average, 20, 1);
}

}  // namespace
