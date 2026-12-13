#pragma once

#include <chrono>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

#include "bg_task/channel.hpp"
#include "bg_task/health.hpp"
#include "shm_transport/shared_memory.hpp"

namespace bg_task {

class Context;
class Task;
struct Options;

namespace detail {
void update_until_stopped(Context& context, Task& task, const Options& options);
}  // namespace detail

// Thrown by Context::open. Not a std::exception, so that a task handling its own errors does not
// swallow it.
struct StopRequested {};

// Connects a task to the framework. It outlives the task.
class Context {
 public:
  Context(const Context&) = delete;
  Context& operator=(const Context&) = delete;

  // The task's side of a channel, valid for the life of the Context. Waits until the job has
  // created it, so the job and the task can start in any order. Throws if the channel can never be
  // opened: it has another type, or it was opened before.
  //
  // If the process is asked to stop while waiting, this throws StopRequested, which run() treats as
  // a normal exit.
  template <typename T>
  [[nodiscard]] T& open(const Channel<T>& channel) {
    using Memory = shm_transport::SharedMemory<T>;
    while (true) {
      if (auto memory = Memory::open(channel.name)) {
        auto kept = std::make_shared<Memory>(std::move(*memory));
        job_checks_.push_back([kept] { return kept->creator_is_alive(); });
        return **kept;
      } else if (memory.error() != shm_transport::OpenError::NotReady) {
        throw_open_error(channel.name, memory.error());
      }
      if (wait_for_stop_until(Clock::now() + kOpenRetryPeriod)) throw StopRequested{};
    }
  }

  // Tells the job's TaskMonitor, if there is one, that the task is alive. Returns whether the task
  // must stop: the process has received SIGTERM or SIGINT, or the job has ended or crashed.
  // A custom loop must call it regularly, and a long update() should.
  [[nodiscard]] bool heartbeat_and_check_stop() { return wait_for_stop_until(Clock::now()); }

 private:
  using Clock = std::chrono::steady_clock;
  static constexpr std::chrono::milliseconds kOpenRetryPeriod{10};
  static constexpr std::chrono::milliseconds kHeartbeatPeriod{20};

  friend int run(const std::function<void(Context&)>& body, const Channel<Health>& health);
  friend void detail::update_until_stopped(Context&, Task&, const Options&);

  // Blocks the stop signals and, if the channel has a name, starts reporting health.
  explicit Context(const Channel<Health>& health);
  ~Context();  // Reports that the task has stopped.

  // Sleeps until the task must stop, but no longer than the deadline, and keeps beating meanwhile.
  // Returns whether it must stop; from then on, every call returns true at once.
  bool wait_for_stop_until(Clock::time_point deadline);

  [[nodiscard]] bool job_is_alive() const;

  [[noreturn]] static void throw_open_error(const char* channel, shm_transport::OpenError error);

  bool stop_requested_ = false;
  Health* health_ = nullptr;  // Null if nobody monitors this task.

  // One per open channel: is its creator alive? Each also keeps its channel mapped.
  std::vector<std::function<bool()>> job_checks_;
};

}  // namespace bg_task
