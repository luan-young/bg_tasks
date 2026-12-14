// The test plays the job, and presses the keys through a pipe.
#include <gtest/gtest.h>
#include <unistd.h>

#include <array>
#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <memory>
#include <optional>
#include <thread>

#include "bg_task/create_endpoint.hpp"
#include "bg_task/task_monitor.hpp"
#include "bg_task_testing/task_process.hpp"
#include "robot_channels.hpp"
#include "shm_transport_testing/deadline.hpp"

namespace {

using namespace std::chrono_literals;
using bg_task::TaskState;
using bg_task_testing::TaskProcess;
using shm_transport_testing::eventually;

class KeyboardSensorTaskTest : public ::testing::Test {
 protected:
  KeyboardSensorTaskTest() { EXPECT_EQ(::pipe(keys_.data()), 0); }
  ~KeyboardSensorTaskTest() override {
    ::close(keys_[0]);
    ::close(keys_[1]);
  }
  KeyboardSensorTaskTest(const KeyboardSensorTaskTest&) = delete;
  KeyboardSensorTaskTest& operator=(const KeyboardSensorTaskTest&) = delete;

  TaskProcess start_task() const {
    return TaskProcess{{PROGRAM_DIRECTORY "/keyboard_sensor"}, keys_[0]};
  }
  void press(const char* keys) const {
    for (; *keys != '\0'; ++keys) ASSERT_EQ(::write(keys_[1], keys, 1), 1);
  }
  // Waits for an average of readings taken after the last key.
  bool average_becomes_near(double temperature) {
    robot::SensorStatistics statistics{};
    std::optional<std::uint64_t> first;
    return eventually([&] {
      if (reader.read(statistics) != shm_transport::ReadStatus::Fresh) return false;
      if (!first) first = statistics.readings;
      return statistics.readings >= *first + 20 && std::abs(statistics.average - temperature) < 1;
    });
  }

  std::array<int, 2> keys_{-1, -1};
  // Long enough to tolerate a busy machine, still far less than the test's 5 s deadline.
  static constexpr auto kTimeout = 200ms;
  bg_task::JobEndpoint<robot::StatisticsChannel::Reader, robot::StatisticsChannel> reader =
      bg_task::create_endpoint<robot::StatisticsChannel::Reader>(robot::kStatistics);
  std::unique_ptr<bg_task::TaskMonitor> monitor =
      std::make_unique<bg_task::TaskMonitor>(robot::kStatisticsHealth, kTimeout);
};

TEST_F(KeyboardSensorTaskTest, KeysChangeTheTemperature) {
  const auto task = start_task();
  ASSERT_TRUE(average_becomes_near(20));
  press("iii");
  EXPECT_TRUE(average_becomes_near(23));
  press("ddddd");
  EXPECT_TRUE(average_becomes_near(18));
}

TEST_F(KeyboardSensorTaskTest, IgnoresOtherKeys) {
  const auto task = start_task();
  press("x1 \n");
  EXPECT_TRUE(average_becomes_near(20));
}

TEST_F(KeyboardSensorTaskTest, BeatsWhileNoKeyIsPressed) {
  const auto task = start_task();
  ASSERT_TRUE(eventually([&] { return monitor->state() == TaskState::Running; }));
  // Without beats, the task would be Unresponsive after kTimeout.
  const auto end = std::chrono::steady_clock::now() + 5 * kTimeout;
  while (std::chrono::steady_clock::now() < end) {
    ASSERT_EQ(monitor->state(), TaskState::Running);
    std::this_thread::sleep_for(1ms);
  }
}

TEST_F(KeyboardSensorTaskTest, QEndsTheTask) {
  auto task = start_task();
  ASSERT_TRUE(eventually([&] { return monitor->state() == TaskState::Running; }));
  press("q");
  EXPECT_EQ(task.exit_code(), 0);
  EXPECT_EQ(monitor->state(), TaskState::Stopped);
}

// Releasing one of its channels is enough for the task to see the end of the job.
TEST_F(KeyboardSensorTaskTest, StopsWhenTheJobEndsWhileNoKeyIsPressed) {
  auto task = start_task();
  ASSERT_TRUE(eventually([&] { return monitor->state() == TaskState::Running; }));
  monitor.reset();
  EXPECT_EQ(task.exit_code(), 0);
}

TEST_F(KeyboardSensorTaskTest, StopsOnSigtermWhileNoKeyIsPressed) {
  auto task = start_task();
  ASSERT_TRUE(eventually([&] { return monitor->state() == TaskState::Running; }));
  task.send(SIGTERM);
  EXPECT_EQ(task.exit_code(), 0);
}

}  // namespace
