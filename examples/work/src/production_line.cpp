#include "robot_work/production_line.hpp"

#include <utility>

namespace robot {

ProductionLine::ProductionLine(std::vector<Part> reference) : reference_{std::move(reference)} {}

std::optional<Part> ProductionLine::take_finished(double now_ms) {
  if (done() || now_ms < reference_[next_].finished_ms) return std::nullopt;
  Part part = reference_[next_++];
  part.finished_ms = now_ms;
  return part;
}

bool ProductionLine::done() const { return next_ == reference_.size(); }

}  // namespace robot
