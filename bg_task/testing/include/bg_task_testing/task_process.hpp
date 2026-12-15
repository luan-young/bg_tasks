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
  explicit TaskProcess(std::vector<std::string> command, int input = -1)
      : stdout_{std::tmpfile()}, stderr_{std::tmpfile()} {
    if (stdout_ == nullptr || stderr_ == nullptr) {
      close_files();
      throw std::system_error(errno, std::generic_category(), "tmpfile");
    }
    std::vector<char*> arguments;
    arguments.reserve(command.size() + 1);
    for (auto& argument : command) arguments.push_back(argument.data());
    arguments.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    ::posix_spawn_file_actions_init(&actions);
    ::posix_spawn_file_actions_adddup2(&actions, ::fileno(stdout_), STDOUT_FILENO);
    ::posix_spawn_file_actions_adddup2(&actions, ::fileno(stderr_), STDERR_FILENO);
    if (input >= 0) ::posix_spawn_file_actions_adddup2(&actions, input, STDIN_FILENO);
    const int error =
        ::posix_spawn(&pid_, arguments.front(), &actions, nullptr, arguments.data(), environ);
    ::posix_spawn_file_actions_destroy(&actions);
    if (error != 0) {
      close_files();
      throw std::system_error(error, std::generic_category(), "posix_spawn");
    }
  }
  ~TaskProcess() {
    if (!finished_) {
      ::kill(pid_, SIGKILL);
      ::waitpid(pid_, nullptr, 0);
    }
    close_files();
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

  /// What the program has written to stdout so far.
  std::string output() const { return read_all(stdout_); }

  /// What the program has written to stderr so far.
  std::string error_output() const { return read_all(stderr_); }

 private:
  static std::string read_all(std::FILE* file) {
    std::array<char, 4096> text{};
    const auto size = ::pread(::fileno(file), text.data(), text.size(), 0);
    return size > 0 ? std::string(text.data(), static_cast<std::size_t>(size)) : std::string{};
  }

  void close_files() {
    if (stdout_ != nullptr) std::fclose(stdout_);
    if (stderr_ != nullptr) std::fclose(stderr_);
  }

  std::FILE* stdout_;
  std::FILE* stderr_;
  pid_t pid_ = -1;
  bool finished_ = false;
  int status_ = 0;
};

}  // namespace bg_task_testing
