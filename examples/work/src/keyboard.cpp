#include "robot_work/keyboard.hpp"

#include <poll.h>
#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <chrono>
#include <optional>
#include <system_error>
#include <thread>

namespace robot {

Keyboard::Keyboard(int input) : input_{input} {
  termios settings{};
  if (::tcgetattr(input_, &settings) != 0) return;  // Not a terminal: nothing to change.
  restore_ = settings;
  settings.c_lflag &= ~static_cast<tcflag_t>(ICANON | ECHO);
  settings.c_cc[VMIN] = 1;
  settings.c_cc[VTIME] = 0;
  if (::tcsetattr(input_, TCSANOW, &settings) != 0) {
    throw std::system_error(errno, std::generic_category(), "tcsetattr");
  }
}

Keyboard::~Keyboard() {
  if (restore_) ::tcsetattr(input_, TCSANOW, &*restore_);
}

std::optional<char> Keyboard::wait_for_key(std::chrono::nanoseconds timeout) {
  timeout = std::max(timeout, std::chrono::nanoseconds{0});
  if (ended_) {
    std::this_thread::sleep_for(timeout);
    return std::nullopt;
  }
  const auto seconds = std::chrono::floor<std::chrono::seconds>(timeout);
  const timespec limit{.tv_sec = seconds.count(), .tv_nsec = (timeout - seconds).count()};
  pollfd input{.fd = input_, .events = POLLIN, .revents = 0};
  const int ready = ::ppoll(&input, 1, &limit, nullptr);
  if (ready < 0) {
    if (errno == EINTR) return std::nullopt;
    throw std::system_error(errno, std::generic_category(), "ppoll");
  }
  if (ready == 0) return std::nullopt;

  char key = 0;
  const auto size = ::read(input_, &key, 1);
  if (size == 1) return key;
  if (size < 0 && errno == EINTR) return std::nullopt;
  // The end of the input, or an error that would repeat: behave as if no key will ever come.
  ended_ = true;
  std::this_thread::sleep_for(timeout);
  return std::nullopt;
}

}  // namespace robot
