#pragma once

#include <filesystem>
#include <vector>

#include "robot_work/part.hpp"

namespace robot {

/// Reads the parts a job should produce, numbered from 1, from a file like this:
/// @code
/// finished_ms,diameter_mm
/// 100,25.013
/// @endcode
/// @throws std::runtime_error if the file cannot be read or a line is malformed.
std::vector<Part> read_reference(const std::filesystem::path& path);

}  // namespace robot
