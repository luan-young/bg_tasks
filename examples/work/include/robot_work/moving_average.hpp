#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <numeric>

namespace robot {

/// Average of the last @p Window values, or of all of them while there are fewer.
template <std::size_t Window>
  requires(Window > 0)
class MovingAverage {
 public:
  void add(double value) {
    values_[next_] = value;
    next_ = (next_ + 1) % Window;
    count_ = std::min(count_ + 1, Window);
  }

  /// The average, or zero before the first value.
  [[nodiscard]] double average() const {
    if (count_ == 0) return 0;
    // Slots not used yet are zero.
    return std::accumulate(values_.begin(), values_.end(), 0.0) / static_cast<double>(count_);
  }

 private:
  std::array<double, Window> values_{};
  std::size_t next_ = 0;
  std::size_t count_ = 0;
};

}  // namespace robot
