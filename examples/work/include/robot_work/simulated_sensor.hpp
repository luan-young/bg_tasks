#pragma once

#include <random>

namespace robot {

/// Stands in for a real temperature sensor: random values around 20, with a standard deviation of
/// 0.5.
class SimulatedSensor {
 public:
  double read() { return distribution_(generator_); }

  /// Moves the readings that follow by @p degrees, which may be negative.
  void heat(double degrees) {
    distribution_.param(
        Distribution::param_type{distribution_.mean() + degrees, distribution_.stddev()});
  }

 private:
  std::mt19937 generator_{std::random_device{}()};
  using Distribution = std::normal_distribution<double>;
  Distribution distribution_{20, 0.5};
};

}  // namespace robot
