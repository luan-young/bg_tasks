/// @file
/// Background task: connects SimulatedSensor and MovingAverage to the job, which receives the
/// average of the last 10 readings.
///
/// Usage: `sensor_statistics`
#include <chrono>
#include <cstdint>
#include <stdexcept>

#include "bg_task/context.hpp"
#include "bg_task/run.hpp"
#include "bg_task/task.hpp"
#include "robot_channels.hpp"
#include "robot_work/moving_average.hpp"
#include "robot_work/simulated_sensor.hpp"

namespace {

class SensorStatisticsTask : public bg_task::Task {
 public:
  explicit SensorStatisticsTask(bg_task::Context& context)
      : statistics_{context.open(robot::kStatistics)} {}

  void update() override {
    average_.add(sensor_.read());
    ++readings_;
    if (statistics_.write({.average = average_.average(), .readings = readings_}) !=
        shm_transport::WriteStatus::Ok) {
      throw std::runtime_error("the statistics channel is corrupt");
    }
  }

 private:
  robot::SimulatedSensor sensor_;
  robot::MovingAverage<10> average_;
  std::uint64_t readings_ = 0;
  robot::StatisticsChannel::Writer statistics_;
};

}  // namespace

int main() {
  return bg_task::run<SensorStatisticsTask>(
      {.period = std::chrono::milliseconds{5}, .health = robot::kStatisticsHealth});
}
