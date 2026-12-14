#include "bg_task/task_monitor.hpp"

#include "bg_task/create_channel.hpp"

namespace bg_task {

TaskMonitor::TaskMonitor(const Channel<Health>& channel, std::chrono::nanoseconds timeout)
    : health_{create_channel(channel)}, timeout_{timeout} {}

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
