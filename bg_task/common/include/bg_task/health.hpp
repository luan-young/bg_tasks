#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>

#include "bg_task/channel.hpp"

namespace bg_task {

/// Heartbeat period of a health channel that does not set one.
inline constexpr std::chrono::milliseconds kHeartbeatPeriod{20};

/// What a task tells the job about itself, in shared memory. The framework writes it and
/// TaskMonitor reads it; users only declare its channel:
/// @code
/// inline constexpr bg_task::Channel<bg_task::Health> kForceMonitorHealth{"force_monitor_health"};
/// @endcode
class Health {
 public:
  /// Reports that the task is alive. Task side.
  void beat() noexcept { beats_.fetch_add(1, std::memory_order_relaxed); }
  /// Reports that the task has ended. Task side.
  void mark_stopped() noexcept { stopped_.store(1, std::memory_order_relaxed); }

  /// Beats so far, wrapping around. Job side, wait-free.
  [[nodiscard]] std::uint32_t beats() const noexcept {
    return beats_.load(std::memory_order_relaxed);
  }
  /// Whether the task has ended. Job side, wait-free.
  [[nodiscard]] bool stopped() const noexcept {
    return stopped_.load(std::memory_order_relaxed) != 0;
  }

 private:
  static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

  // Relaxed is enough: no other data depends on them.
  std::atomic<std::uint32_t> beats_{0};
  std::atomic<std::uint32_t> stopped_{0};  ///< Not a bool: a faulty task could make it invalid.
};

/// A health channel also fixes the heartbeat period, so the task and the job's TaskMonitor read it
/// from the same declaration:
/// @code
/// inline constexpr bg_task::Channel<bg_task::Health> kForceMonitorHealth{
///     .name = "force_monitor_health", .heartbeat = std::chrono::milliseconds{100}};
/// @endcode
template <>
struct Channel<Health> {
  using Type = Health;

  const char* name = nullptr;
  /// Longest time between two beats while the task waits for its next update. Must be positive.
  /// Longer means fewer wake-ups for the task, but a longer TaskMonitor timeout.
  std::chrono::nanoseconds heartbeat = kHeartbeatPeriod;
};

}  // namespace bg_task
