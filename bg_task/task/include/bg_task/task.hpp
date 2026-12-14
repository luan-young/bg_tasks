#pragma once

namespace bg_task {

/// Base class of a task whose loop is run by the framework. The constructor opens the channels;
/// the destructor cleans up.
class Task {
 public:
  Task() = default;
  virtual ~Task() = default;
  Task(const Task&) = delete;
  Task& operator=(const Task&) = delete;

  /// Called once per period. Must return: a stop request waits for it. Throwing ends the task.
  virtual void update() = 0;

  /// Called once after the last update when asked to stop, but not after a failure. For work that
  /// can fail, such as writing out the last data.
  virtual void stop() {}
};

}  // namespace bg_task
