#pragma once

#include <atomic>
#include <chrono>
#include <cstdint>

#include "bg_task/channel.hpp"

namespace bg_task {

// The heartbeat period of a health channel that does not set one.
inline constexpr std::chrono::milliseconds kHeartbeatPeriod{20};

// What a task tells the job about itself, in shared memory. The framework writes it and TaskMonitor
// reads it; users only declare a channel for it:
//
//   inline constexpr bg_task::Channel<bg_task::Health> kForceMonitorHealth{"force_monitor_health"};
class Health {
 public:
  // Called by the task's process.
  void beat() noexcept { beats_.fetch_add(1, std::memory_order_relaxed); }
  void mark_stopped() noexcept { stopped_.store(1, std::memory_order_relaxed); }

  // Called by the job. Wait-free.
  [[nodiscard]] std::uint32_t beats() const noexcept {
    return beats_.load(std::memory_order_relaxed);
  }
  [[nodiscard]] bool stopped() const noexcept {
    return stopped_.load(std::memory_order_relaxed) != 0;
  }

 private:
  static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

  // Relaxed is enough: no other data depends on them.
  std::atomic<std::uint32_t> beats_{0};
  std::atomic<std::uint32_t> stopped_{0};  // Not a bool: a faulty task could make it invalid.
};

// A health channel also fixes how often the task beats while it waits for its next update. The task
// and the job's TaskMonitor both read it from this declaration:
//
//   inline constexpr bg_task::Channel<bg_task::Health> kForceMonitorHealth{
//       .name = "force_monitor_health", .heartbeat = std::chrono::milliseconds{100}};
template <>
struct Channel<Health> {
  using Type = Health;

  const char* name = nullptr;
  // Must be positive. Longer means fewer wake-ups for the task, but a longer TaskMonitor timeout.
  std::chrono::nanoseconds heartbeat = kHeartbeatPeriod;
};

}  // namespace bg_task
