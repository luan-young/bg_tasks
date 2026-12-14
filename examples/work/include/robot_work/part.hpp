#pragma once

#include <cstdint>

namespace robot {

struct Part {
  std::uint32_t number;  // Counts from 1.
  double finished_ms;    // Since the job started.
  double diameter_mm;
};

}  // namespace robot
