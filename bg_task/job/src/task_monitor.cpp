#include "bg_task/task_monitor.hpp"

#include <stdexcept>

#include "bg_task/create_channel.hpp"

namespace bg_task {
namespace {

// Before the channel is created, so that a rejected monitor does not take its name.
Channel<Health> checked(const Channel<Health>& channel, std::chrono::nanoseconds timeout) {
  if (channel.heartbeat <= std::chrono::nanoseconds{0}) {
    throw std::invalid_argument("the heartbeat period must be positive");
  }
  if (timeout <= channel.heartbeat) {
    throw std::invalid_argument("the timeout must be longer than the heartbeat period");
  }
  return channel;
}

}  // namespace

TaskMonitor::TaskMonitor(const Channel<Health>& channel, std::chrono::nanoseconds timeout)
    : health_{create_channel(checked(channel, timeout))}, timeout_{timeout} {}

TaskState TaskMonitor::state(Clock::time_point now) noexcept {
  const Health& health = *health_;
  stopped_ = stopped_ || health.stopped();
  if (stopped_) return TaskState::Stopped;

  const std::uint32_t beats = health.beats();
  if (beats != last_beats_) {
    started_ = true;
    last_beats_ = beats;
    last_change_ = now;
  }
  if (!started_) return TaskState::NotStarted;
  return now - last_change_ > timeout_ ? TaskState::Unresponsive : TaskState::Running;
}

}  // namespace bg_task
