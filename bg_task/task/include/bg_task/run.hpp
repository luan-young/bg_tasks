#pragma once

#include <chrono>
#include <concepts>
#include <functional>
#include <utility>

#include "bg_task/channel.hpp"
#include "bg_task/context.hpp"
#include "bg_task/health.hpp"
#include "bg_task/task.hpp"

/// @file
/// The entry points of a task's program. Each run() is the whole main() of a task and returns its
/// exit code: zero after a stop request or the end of the job, non-zero with a message on stderr if
/// anything throws. Call it before starting any thread.
///
/// SIGTERM and SIGINT are blocked and only checked between updates, so they never interrupt a
/// blocking call: a custom loop must give such calls a timeout.

namespace bg_task {

/// How run() drives a Task.
struct Options {
  /// Time between the starts of two updates. Must be positive. Periods missed by a slow update are
  /// skipped.
  std::chrono::nanoseconds period = std::chrono::milliseconds{10};

  /// Set it if the job has a TaskMonitor on this channel.
  Channel<Health> health = {};
};

namespace detail {
/// Calls update() once per period until the task must stop, then stop().
void update_until_stopped(Context& context, Task& task, const Options& options);
}  // namespace detail

/// Runs a custom loop, for a task that waits on something other than a period, such as a socket.
/// @param body Must call Context::heartbeat_and_check_stop() regularly. Returning is a normal exit.
/// @param health Set it if the job has a TaskMonitor on this channel.
/// @return The exit code.
int run(const std::function<void(Context&)>& body, const Channel<Health>& health = {});

/// Constructs a T from the Context and @p args, then updates it until it must stop.
/// @return The exit code.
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
