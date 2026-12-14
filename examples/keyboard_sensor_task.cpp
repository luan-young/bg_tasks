/// @file
/// Background task with a custom loop: like sensor_statistics, but the user changes the
/// temperature with the keyboard. `i` raises it by 1 degree, `d` lowers it, and `q` ends the task.
///
/// Usage: `keyboard_sensor`
#include <chrono>
#include <cstdint>
#include <format>
#include <iostream>
#include <stdexcept>

#include "bg_task/context.hpp"
#include "bg_task/run.hpp"
#include "robot_channels.hpp"
#include "robot_work/keyboard.hpp"
#include "robot_work/moving_average.hpp"
#include "robot_work/simulated_sensor.hpp"

namespace {

using Clock = std::chrono::steady_clock;

constexpr std::chrono::milliseconds kSamplePeriod{5};
constexpr double kStep = 1;  ///< Degrees per key press.

// Each pass of the loop beats, and waits for a key no longer than until the next reading. So the
// beats are never further apart than this, plus one reading, even while no key is pressed.
static_assert(kSamplePeriod <= robot::kStatisticsHealth.heartbeat);

void read_keys_and_sensor(bg_task::Context& context) {
  robot::StatisticsChannel::Writer statistics{context.open(robot::kStatistics)};
  robot::SimulatedSensor sensor;
  robot::MovingAverage<10> average;
  std::uint64_t readings = 0;
  double heating = 0;
  robot::Keyboard keyboard;

  auto next = Clock::now();
  while (!context.heartbeat_and_check_stop()) {
    const auto now = Clock::now();
    if (now >= next) {
      average.add(sensor.read());
      ++readings;
      if (statistics.write({.average = average.average(), .readings = readings}) !=
          shm_transport::WriteStatus::Ok) {
        throw std::runtime_error("the statistics channel is corrupt");
      }
      next += kSamplePeriod;
      if (next <= now) next = now + kSamplePeriod;  // Skips the readings a slow pass missed.
      continue;
    }

    const auto key = keyboard.wait_for_key(next - now);
    if (key == 'q') return;
    if (key == 'i' || key == 'd') {
      const double change = key == 'i' ? kStep : -kStep;
      sensor.heat(change);
      heating += change;
      std::cout << std::format("temperature changed by {:+.0f} degrees\n", heating) << std::flush;
    }
  }
}

}  // namespace

int main() { return bg_task::run(read_keys_and_sensor, robot::kStatisticsHealth); }
