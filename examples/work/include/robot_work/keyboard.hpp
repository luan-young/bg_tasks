#pragma once

#include <termios.h>
#include <unistd.h>

#include <chrono>
#include <optional>

namespace robot {

/// Reads single key presses, without waiting for Enter.
class Keyboard {
 public:
  /// If @p input is a terminal, turns off its line buffering and echo until destruction.
  explicit Keyboard(int input = STDIN_FILENO);
  ~Keyboard();
  Keyboard(const Keyboard&) = delete;
  Keyboard& operator=(const Keyboard&) = delete;

  /// Waits at most @p timeout for a key.
  /// @return The key, or nothing after the timeout. Once the input has ended, always nothing, but
  ///         still after the timeout, so that a loop calling it does not spin.
  [[nodiscard]] std::optional<char> wait_for_key(std::chrono::nanoseconds timeout);

 private:
  int input_;
  bool ended_ = false;
  std::optional<termios> restore_;  ///< The terminal's settings before, if it is one.
};

}  // namespace robot
