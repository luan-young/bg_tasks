#pragma once

#include <signal.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <system_error>

namespace shm_transport_testing {

/// Runs a function in a forked process until it returns or is killed.
class ChildProcess {
 public:
  template <typename Body>
  explicit ChildProcess(Body body) : pid_{::fork()} {
    if (pid_ < 0) throw std::system_error(errno, std::generic_category(), "fork");
    if (pid_ == 0) {
      ::prctl(PR_SET_PDEATHSIG, SIGKILL);
      // An exception must not escape into the copied stack, where the child would go on to run the
      // remaining tests.
      try {
        body();
      } catch (...) {
        ::_exit(1);
      }
      ::_exit(0);
    }
  }
  ~ChildProcess() { kill(); }
  ChildProcess(const ChildProcess&) = delete;
  ChildProcess& operator=(const ChildProcess&) = delete;

  void kill() {
    if (pid_ <= 0) return;
    ::kill(pid_, SIGKILL);
    ::waitpid(pid_, nullptr, 0);
    pid_ = -1;
  }

 private:
  pid_t pid_;
};

}  // namespace shm_transport_testing
