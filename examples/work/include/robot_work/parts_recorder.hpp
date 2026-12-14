#pragma once

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "robot_work/part.hpp"

namespace robot {

// Writes parts to a new file, each with its difference to the reference part of the same number.
class PartsRecorder {
 public:
  // Writes the header. Throws if the file cannot be written.
  PartsRecorder(std::vector<Part> reference, const std::filesystem::path& output);

  // The line is in the file when this returns, so it survives a crash of the process. Throws if it
  // cannot be written, or if the reference has no such part.
  void record(const Part& part);

 private:
  void write_line(const std::string& line);

  std::vector<Part> reference_;
  std::filesystem::path path_;
  std::ofstream file_;
};

}  // namespace robot
