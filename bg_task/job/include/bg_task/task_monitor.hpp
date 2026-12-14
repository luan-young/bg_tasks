#pragma once

#include <chrono>
#include <cstdint>

#include "bg_task/channel.hpp"
#include "bg_task/health.hpp"
#include "shm_transport/shared_memory.hpp"

namespace bg_task {

/// A task's state as the job sees it.
enum class TaskState : std::uint8_t {
  NotStarted,    ///< No sign of life yet.
  Running,       ///< A sign of life within the timeout.
  Unresponsive,  ///< None for longer: crashed, hung or a slow update. Running again on recovery.
  Stopped,       ///< Ended by itself, after a stop request or an exception. Permanent.
};

/// The job's view of one task, through its health channel.
class TaskMonitor {
 public:
  using Clock = std::chrono::steady_clock;

  /// Creates the health channel, so it belongs in setup.
  ///
  /// The task beats at least once per heartbeat period, but not during an update. The timeout must
  /// exceed that period plus the slowest update plus the longest time the task's process may wait
  /// for a CPU. That delay is unbounded under load, so a longer timeout only makes a false
  /// Unresponsive rarer, at the cost of noticing a real hang later. A false one ends at the next
  /// beat.
  ///
  /// @throws std::invalid_argument if the heartbeat period is not positive or the timeout is not
  ///         longer than it.
  /// @throws std::system_error if a live process holds the channel's name.
  TaskMonitor(const Channel<Health>& channel, std::chrono::nanoseconds timeout);

  /// The task's state at @p now. Wait-free, for the cycle.
  [[nodiscard]] TaskState state(Clock::time_point now = Clock::now()) noexcept;

 private:
  shm_transport::SharedMemory<Health> health_;
  std::chrono::nanoseconds timeout_;

  // Private copies, out of reach of a faulty task.
  bool started_ = false;
  bool stopped_ = false;
  std::uint32_t last_beats_ = 0;
  Clock::time_point last_change_;  ///< When last_beats_ was seen to change.
};

}  // namespace bg_task
