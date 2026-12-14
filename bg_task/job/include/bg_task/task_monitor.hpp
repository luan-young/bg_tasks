#pragma once

#include <chrono>
#include <cstdint>

#include "bg_task/channel.hpp"
#include "bg_task/health.hpp"
#include "shm_transport/shared_memory.hpp"

namespace bg_task {

enum class TaskState : std::uint8_t {
  NotStarted,    // No sign of life yet.
  Running,       // It gave a sign of life within the timeout.
  Unresponsive,  // It gave none for longer than that: it crashed or hangs, or an update is too
                 // slow. Goes back to Running if it recovers.
  Stopped,       // It ended by itself, after a stop request or an exception. Permanent.
};

// The job's view of one task.
class TaskMonitor {
 public:
  using Clock = std::chrono::steady_clock;

  // Creates the channel, so this belongs in setup. The task beats at least every 20 ms, whatever
  // its period, but not during an update. The timeout must therefore be longer than that plus its
  // slowest update plus the longest time the system may leave the task's process waiting for a CPU.
  // That last delay has no bound for a low-priority task under load, so no timeout rules out a
  // false Unresponsive; it only makes it rarer, at the cost of noticing a real hang later. A false
  // Unresponsive ends at the next beat.
  TaskMonitor(const Channel<Health>& channel, std::chrono::nanoseconds timeout);

  // Wait-free, for use in the cycle.
  [[nodiscard]] TaskState state(Clock::time_point now = Clock::now()) noexcept;

 private:
  shm_transport::SharedMemory<Health> health_;
  std::chrono::nanoseconds timeout_;

  // Private copies, out of reach of a faulty task.
  bool started_ = false;
  bool stopped_ = false;
  std::uint32_t last_beats_ = 0;
  Clock::time_point last_change_;  // When last_beats_ was seen to change.
};

}  // namespace bg_task
