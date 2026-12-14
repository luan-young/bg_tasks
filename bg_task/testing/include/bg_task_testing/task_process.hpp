#pragma once

#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstddef>
#include <cstdio>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

#include "shm_transport_testing/deadline.hpp"

namespace bg_task_testing {

/// A task running as its own program, started as a launcher would. Killed on destruction.
class TaskProcess {
 public:
  /// @param input If not negative, a file descriptor that becomes the program's stdin.
  explicit TaskProcess(std::vector<std::string> command, int input = -1) : stderr_{std::tmpfile()} {
    if (stderr_ == nullptr) throw std::system_error(errno, std::generic_category(), "tmpfile");
    std::vector<char*> arguments;
    arguments.reserve(command.size() + 1);
    for (auto& argument : command) arguments.push_back(argument.data());
    arguments.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    ::posix_spawn_file_actions_init(&actions);
    ::posix_spawn_file_actions_adddup2(&actions, ::fileno(stderr_), STDERR_FILENO);
    if (input >= 0) ::posix_spawn_file_actions_adddup2(&actions, input, STDIN_FILENO);
    const int error =
        ::posix_spawn(&pid_, arguments.front(), &actions, nullptr, arguments.data(), environ);
    ::posix_spawn_file_actions_destroy(&actions);
    if (error != 0) {
      std::fclose(stderr_);
      throw std::system_error(error, std::generic_category(), "posix_spawn");
    }
  }
  ~TaskProcess() {
    if (!finished_) {
      ::kill(pid_, SIGKILL);
      ::waitpid(pid_, nullptr, 0);
    }
    std::fclose(stderr_);
  }
  TaskProcess(const TaskProcess&) = delete;
  TaskProcess& operator=(const TaskProcess&) = delete;

  void send(int signal) const {
    if (!finished_) ::kill(pid_, signal);
  }

  /// Waits for the exit. Empty if a signal ended the program, or if it still runs at the deadline.
  std::optional<int> exit_code() {
    finished_ = finished_ || shm_transport_testing::eventually(
                                 [&] { return ::waitpid(pid_, &status_, WNOHANG) == pid_; });
    if (!finished_ || !WIFEXITED(status_)) return std::nullopt;
    return WEXITSTATUS(status_);
  }

  /// What the program has written to stderr so far.
  std::string error_output() const {
    std::array<char, 4096> text{};
    const auto size = ::pread(::fileno(stderr_), text.data(), text.size(), 0);
    return size > 0 ? std::string(text.data(), static_cast<std::size_t>(size)) : std::string{};
  }

 private:
  std::FILE* stderr_;
  pid_t pid_ = -1;
  bool finished_ = false;
  int status_ = 0;
};

}  // namespace bg_task_testing
