#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "robot_work/part.hpp"

namespace robot {

// Simulates the robot's work: produces the reference parts in order, each at its time.
class ProductionLine {
 public:
  explicit ProductionLine(std::vector<Part> reference);

  // The next part if it is finished by now, with `now_ms` as its finishing time. Several parts can
  // be due at once, so call it until it returns nothing. Does not allocate, for use in the cycle.
  std::optional<Part> take_finished(double now_ms);

  // True once every part has been taken.
  [[nodiscard]] bool done() const;

 private:
  std::vector<Part> reference_;
  std::size_t next_ = 0;
};

}  // namespace robot
