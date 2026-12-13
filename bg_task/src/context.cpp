#include "bg_task/context.hpp"

#include <signal.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <ctime>
#include <stdexcept>
#include <string>
#include <system_error>

namespace bg_task {
namespace {

sigset_t stop_signals() {
  sigset_t signals;
  ::sigemptyset(&signals);
  ::sigaddset(&signals, SIGTERM);
  ::sigaddset(&signals, SIGINT);
  return signals;
}

}  // namespace

// Blocked signals stay pending until sigtimedwait takes them. With a handler instead, one arriving
// just before a sleep would be noticed only after it.
Context::Context() {
  const sigset_t signals = stop_signals();
  const int error = ::pthread_sigmask(SIG_BLOCK, &signals, nullptr);
  if (error != 0) throw std::system_error(error, std::generic_category(), "pthread_sigmask");
}

bool Context::wait_for_stop_until(Clock::time_point deadline) {
  using std::chrono::nanoseconds;
  using std::chrono::seconds;

  const sigset_t signals = stop_signals();
  while (!stop_requested_) {
    const auto left = std::max(nanoseconds{deadline - Clock::now()}, nanoseconds{0});
    const auto whole_seconds = std::chrono::duration_cast<seconds>(left);
    const timespec timeout{.tv_sec = whole_seconds.count(),
                           .tv_nsec = (left - whole_seconds).count()};
    if (::sigtimedwait(&signals, nullptr, &timeout) > 0) {
      stop_requested_ = true;
    } else if (errno != EAGAIN && errno != EINTR) {
      throw std::system_error(errno, std::generic_category(), "sigtimedwait");
    } else if (errno == EAGAIN && Clock::now() >= deadline) {
      return false;
    }
  }
  return true;
}

void Context::throw_open_error(const char* channel, shm_transport::OpenError error) {
  const std::string name = channel;
  if (error == shm_transport::OpenError::Mismatch) {
    throw std::runtime_error("channel '" + name + "' was created with another type");
  }
  throw std::runtime_error("channel '" + name + "' was already opened by a task");
}

}  // namespace bg_task
