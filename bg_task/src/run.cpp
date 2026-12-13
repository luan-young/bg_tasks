#include "bg_task/run.hpp"

#include <chrono>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <stdexcept>

namespace bg_task {

int run(const std::function<void(Context&)>& body, const Channel<Health>& health) {
  try {
    Context context{health};
    body(context);
    return EXIT_SUCCESS;
  } catch (const StopRequested&) {
    return EXIT_SUCCESS;
  } catch (const std::exception& error) {
    std::cerr << "background task failed: " << error.what() << '\n';
  } catch (...) {
    std::cerr << "background task failed: unknown exception\n";
  }
  return EXIT_FAILURE;
}

namespace detail {

void update_until_stopped(Context& context, Task& task, const Options& options) {
  if (options.period <= std::chrono::nanoseconds{0}) {
    throw std::invalid_argument("the period must be positive");
  }
  auto next = Context::Clock::now();
  while (!context.wait_for_stop_until(next)) {
    task.update();
    next += options.period;
    const auto now = Context::Clock::now();
    if (next <= now) next += ((now - next) / options.period + 1) * options.period;
  }
  task.stop();
}

}  // namespace detail
}  // namespace bg_task
