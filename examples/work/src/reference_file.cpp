#include "robot_work/reference_file.hpp"

#include <cstdint>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace robot {

std::vector<Part> read_reference(const std::filesystem::path& path) {
  std::ifstream file{path};
  std::string line;
  if (!std::getline(file, line)) throw std::runtime_error("cannot read " + path.string());

  std::vector<Part> parts;
  while (std::getline(file, line)) {
    Part part{
        .number = static_cast<std::uint32_t>(parts.size() + 1), .finished_ms = 0, .diameter_mm = 0};
    char comma = '\0';
    std::istringstream fields{line};
    fields >> part.finished_ms >> comma >> part.diameter_mm;
    if (!fields || comma != ',' || !(fields >> std::ws).eof()) {
      throw std::runtime_error(path.string() + ": malformed line " +
                               std::to_string(parts.size() + 2));
    }
    parts.push_back(part);
  }
  return parts;
}

}  // namespace robot
