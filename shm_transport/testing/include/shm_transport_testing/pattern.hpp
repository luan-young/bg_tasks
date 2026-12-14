#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace shm_transport_testing {

/// Wide enough that a torn copy shows up as words that differ.
struct Pattern {
  std::array<std::uint64_t, 32> words{};

  static Pattern make(std::uint64_t sequence) {
    Pattern pattern;
    pattern.words.fill(sequence);
    return pattern;
  }
  std::uint64_t sequence() const { return words.front(); }
  bool intact() const {
    return std::ranges::all_of(words, [&](auto w) { return w == words.front(); });
  }
};

}  // namespace shm_transport_testing
