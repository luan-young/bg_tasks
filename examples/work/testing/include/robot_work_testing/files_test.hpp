#pragma once

#include <gtest/gtest.h>
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

/// Gives each test a directory of its own, removed afterwards.
class FilesTest : public ::testing::Test {
 protected:
  FilesTest() { std::filesystem::create_directories(directory); }
  ~FilesTest() override { std::filesystem::remove_all(directory); }
  FilesTest(const FilesTest&) = delete;
  FilesTest& operator=(const FilesTest&) = delete;

  /// Writes @p text to a new file in the directory.
  /// @return Its path.
  [[nodiscard]] std::string write_file(const std::string& name, const std::string& text) const {
    const auto path = directory / name;
    std::ofstream{path} << text;
    return path;
  }

  static std::vector<std::string> read_lines(const std::filesystem::path& path) {
    std::ifstream file{path};
    std::vector<std::string> lines;
    for (std::string line; std::getline(file, line);) lines.push_back(line);
    return lines;
  }

  const std::filesystem::path directory =
      std::filesystem::path{::testing::TempDir()} / ("examples_test_" + std::to_string(::getpid()));
};
