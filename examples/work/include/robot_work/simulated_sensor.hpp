#pragma once

#include <random>

namespace robot {

/// Stands in for real hardware: random values around 20, with a standard deviation of 0.5.
class SimulatedSensor {
 public:
  double read() { return distribution_(generator_); }

 private:
  std::mt19937 generator_{std::random_device{}()};
  std::normal_distribution<double> distribution_{20, 0.5};
};

}  // namespace robot
