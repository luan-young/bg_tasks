#pragma once

#include <signal.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <new>
#include <system_error>

namespace shm_transport_testing {

// A T in memory that stays shared with processes forked afterwards.
template <typename T>
class SharedObject {
 public:
  SharedObject() {
    void* memory =
        ::mmap(nullptr, sizeof(T), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
    if (memory == MAP_FAILED) throw std::system_error(errno, std::generic_category(), "mmap");
    object_ = new (memory) T{};
  }
  ~SharedObject() { ::munmap(object_, sizeof(T)); }
  SharedObject(const SharedObject&) = delete;
  SharedObject& operator=(const SharedObject&) = delete;

  T& operator*() const { return *object_; }

 private:
  T* object_;
};

// Runs a function in a forked process until it returns or is killed.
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

// Simulates a faulty peer overwriting the whole channel with garbage.
template <typename Channel>
void scribble(Channel& channel) {
  std::memset(static_cast<void*>(&channel), 0x7F, sizeof(Channel));
}

// Wide enough that a torn copy shows up as words that differ.
struct Pattern {
  std::array<std::uint64_t, 32> words{};

  static Pattern make(std::uint64_t sequence) {
    Pattern pattern;
    pattern.words.fill(sequence);
    return pattern;
  }
  std::uint64_t sequence() const { return words.front(); }
  bool intact() const {
    return std::ranges::all_of(words, [&](auto w) { return w == words.front(); });
  }
};

// Keeps concurrent tests from hanging when the code under test misbehaves.
class Deadline {
 public:
  bool expired() const { return std::chrono::steady_clock::now() >= end_; }

 private:
  std::chrono::steady_clock::time_point end_ =
      std::chrono::steady_clock::now() + std::chrono::seconds{5};
};

}  // namespace shm_transport_testing
