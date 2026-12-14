#pragma once

#include <chrono>
#include <thread>

namespace shm_transport_testing {

/// Keeps concurrent tests from hanging when the code under test misbehaves.
class Deadline {
 public:
  bool expired() const { return std::chrono::steady_clock::now() >= end_; }

 private:
  std::chrono::steady_clock::time_point end_ =
      std::chrono::steady_clock::now() + std::chrono::seconds{5};
};

/// Waits for a condition. False if it does not hold before the deadline.
template <typename Condition>
bool eventually(Condition condition) {
  const Deadline deadline;
  while (!condition()) {
    if (deadline.expired()) return false;
    std::this_thread::sleep_for(std::chrono::milliseconds{1});
  }
  return true;
}

}  // namespace shm_transport_testing
