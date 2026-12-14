#pragma once

#include <chrono>
#include <concepts>
#include <functional>
#include <utility>

#include "bg_task/channel.hpp"
#include "bg_task/context.hpp"
#include "bg_task/health.hpp"
#include "bg_task/task.hpp"

namespace bg_task {

struct Options {
  // Must be positive. Time between the starts of two updates. Periods missed by a slow update are
  // skipped.
  std::chrono::nanoseconds period = std::chrono::milliseconds{10};

  // Set it if the job has a TaskMonitor on this channel.
  Channel<Health> health = {};
};

namespace detail {
void update_until_stopped(Context& context, Task& task, const Options& options);
}  // namespace detail

// The two run() functions are the whole main() of a task and return its exit code: zero after a
// stop request or the end of the job, non-zero with a message on stderr if anything throws. Call
// them before starting any thread.
//
// They block SIGTERM and SIGINT and look for them between updates. A signal therefore never
// interrupts a blocking call, so a custom loop must give such calls a timeout.

// Runs a custom loop, for a task that waits on something else than a period, such as a socket. The
// body must call heartbeat_and_check_stop() regularly. Returning earlier is a normal exit.
// Set `health` if the job has a TaskMonitor on that channel.
int run(const std::function<void(Context&)>& body, const Channel<Health>& health = {});

// Constructs a T from the Context and the arguments, then updates it until asked to stop.
template <std::derived_from<Task> T, typename... Args>
  requires std::constructible_from<T, Context&, Args...>
int run(const Options& options, Args&&... args) {
  return run(
      [&](Context& context) {
        T task(context, std::forward<Args>(args)...);
        detail::update_until_stopped(context, task, options);
      },
      options.health);
}

}  // namespace bg_task
