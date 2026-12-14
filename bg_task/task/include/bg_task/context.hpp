#pragma once

#include <chrono>
#include <functional>
#include <utility>
#include <vector>

#include "bg_task/channel.hpp"
#include "bg_task/health.hpp"
#include "shm_transport/shared_memory.hpp"

namespace bg_task {

/// Thrown by Context::open() when the task must stop. Not a std::exception, so that a task
/// handling its own errors does not swallow it.
struct StopRequested {};

/// Connects a task to the framework. Made by run(), and outlives the task.
class Context {
 public:
  using Clock = std::chrono::steady_clock;

  Context(const Context&) = delete;
  Context& operator=(const Context&) = delete;

  /// Opens the task's side of a channel. Waits until the job has created it, so the job and the
  /// task can start in any order.
  /// @return The channel, valid for the life of the Context.
  /// @throws StopRequested if the task must stop while waiting. run() treats it as a normal exit.
  /// @throws std::runtime_error if the channel has another type or was opened before.
  template <typename T>
  [[nodiscard]] T& open(const Channel<T>& channel) {
    using Memory = shm_transport::SharedMemory<T>;
    while (true) {
      if (auto memory = Memory::open(channel.name)) {
        T& object = **memory;  // Stays at the same address when the memory is moved.
        job_checks_.emplace_back([kept = std::move(*memory)] { return kept.creator_is_alive(); });
        return object;
      } else if (memory.error() != shm_transport::OpenError::NotReady) {
        throw_open_error(channel.name, memory.error());
      }
      if (wait_for_stop_until(Clock::now() + kOpenRetryPeriod)) throw StopRequested{};
    }
  }

  /// Tells the job's TaskMonitor, if any, that the task is alive. A custom loop must call it at
  /// least once per heartbeat period (its health channel's `heartbeat`, or kHeartbeatPeriod), and
  /// a long update() should. The period also bounds how late the task notices a stop.
  /// @return Whether the task must stop: SIGTERM or SIGINT arrived, or the job has ended.
  [[nodiscard]] bool heartbeat_and_check_stop() { return wait_for_stop_until(Clock::now()); }

  /// Like heartbeat_and_check_stop(), but sleeps until @p deadline unless the task must stop
  /// first, beating meanwhile.
  /// @return Whether the task must stop. Once true, always true.
  [[nodiscard]] bool wait_for_stop_until(Clock::time_point deadline);

 private:
  static constexpr std::chrono::milliseconds kOpenRetryPeriod{10};

  friend int run(const std::function<void(Context&)>& body, const Channel<Health>& health);

  /// Blocks the stop signals and, if @p health has a name, starts beating at its period.
  explicit Context(const Channel<Health>& health);
  ~Context();  ///< Reports that the task has stopped.

  [[nodiscard]] bool job_is_alive() const;

  [[noreturn]] static void throw_open_error(const char* channel, shm_transport::OpenError error);

  bool stop_requested_ = false;
  Health* health_ = nullptr;                               ///< Null if nobody monitors the task.
  std::chrono::nanoseconds heartbeat_ = kHeartbeatPeriod;  ///< The longest step of a sleep.

  /// One per open channel: is its creator alive? Each also keeps its channel mapped.
  std::vector<std::move_only_function<bool() const>> job_checks_;
};

}  // namespace bg_task
