#include "robot_work/parts_recorder.hpp"

#include <format>
#include <stdexcept>
#include <utility>

namespace robot {

PartsRecorder::PartsRecorder(std::vector<Part> reference, const std::filesystem::path& output)
    : reference_{std::move(reference)}, path_{output}, file_{output} {
  write_line("part,finished_ms,diameter_mm,finished_difference_ms,diameter_difference_mm");
}

void PartsRecorder::record(const Part& part) {
  if (part.number < 1 || part.number > reference_.size()) {
    throw std::runtime_error(std::format("part {} is not in the reference", part.number));
  }
  const Part& expected = reference_[part.number - 1];
  // Diameters in full precision, so that even the smallest difference shows.
  write_line(std::format("{},{:.3f},{},{:.3f},{}", part.number, part.finished_ms, part.diameter_mm,
                         part.finished_ms - expected.finished_ms,
                         part.diameter_mm - expected.diameter_mm));
}

void PartsRecorder::write_line(const std::string& line) {
  file_ << line << '\n' << std::flush;
  if (!file_) throw std::runtime_error("cannot write " + path_.string());
}

}  // namespace robot
