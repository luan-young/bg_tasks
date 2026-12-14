#include "robot_work/keyboard.hpp"

#include <fcntl.h>
#include <gtest/gtest.h>
#include <stdlib.h>  // NOLINT(modernize-deprecated-headers): posix_openpt is not in <cstdlib>.
#include <termios.h>
#include <unistd.h>

#include <array>
#include <chrono>
#include <optional>

namespace {

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

// The keys come from a pipe, as when the program's input is redirected.
class KeyboardTest : public ::testing::Test {
 protected:
  KeyboardTest() = default;
  ~KeyboardTest() override {
    ::close(ends_[0]);
    close_writer();
  }
  KeyboardTest(const KeyboardTest&) = delete;
  KeyboardTest& operator=(const KeyboardTest&) = delete;

  void press(const char* keys) const {
    for (; *keys != '\0'; ++keys) ASSERT_EQ(::write(ends_[1], keys, 1), 1);
  }
  void close_writer() {
    if (ends_[1] >= 0) ::close(ends_[1]);
    ends_[1] = -1;
  }

  static std::array<int, 2> make_pipe() {
    std::array<int, 2> ends{-1, -1};
    EXPECT_EQ(::pipe(ends.data()), 0);
    return ends;
  }

  std::array<int, 2> ends_ = make_pipe();  // Before the keyboard, which reads from it.
  robot::Keyboard keyboard{ends_[0]};
};

TEST_F(KeyboardTest, ReturnsTheKeysInTheOrderPressed) {
  press("id");
  EXPECT_EQ(keyboard.wait_for_key(1s), 'i');
  EXPECT_EQ(keyboard.wait_for_key(1s), 'd');
}

TEST_F(KeyboardTest, ReturnsAsSoonAsAKeyIsPressed) {
  press("q");
  const auto start = Clock::now();
  EXPECT_EQ(keyboard.wait_for_key(5s), 'q');
  EXPECT_LT(Clock::now() - start, 1s);
}

TEST_F(KeyboardTest, ReturnsNothingAfterTheTimeout) {
  const auto start = Clock::now();
  EXPECT_EQ(keyboard.wait_for_key(20ms), std::nullopt);
  EXPECT_GE(Clock::now() - start, 20ms);
}

TEST_F(KeyboardTest, StillWaitsTheTimeoutOnceTheInputHasEnded) {
  press("i");
  close_writer();
  EXPECT_EQ(keyboard.wait_for_key(1s), 'i');
  for (int i = 0; i < 2; ++i) {
    const auto start = Clock::now();
    EXPECT_EQ(keyboard.wait_for_key(20ms), std::nullopt);
    EXPECT_GE(Clock::now() - start, 20ms);
  }
}

// A pseudo-terminal stands in for the user's terminal.
TEST(KeyboardTerminalTest, TurnsOffLineBufferingAndEchoUntilDestroyed) {
  const int controller = ::posix_openpt(O_RDWR | O_NOCTTY);
  ASSERT_GE(controller, 0);
  ASSERT_EQ(::grantpt(controller), 0);
  ASSERT_EQ(::unlockpt(controller), 0);
  const int terminal =
      ::open(::ptsname(controller), O_RDWR | O_NOCTTY);  // NOLINT(concurrency-mt-unsafe)
  ASSERT_GE(terminal, 0);

  termios settings{};
  {
    robot::Keyboard keyboard{terminal};
    ASSERT_EQ(::tcgetattr(terminal, &settings), 0);
    EXPECT_EQ(settings.c_lflag & (ICANON | ECHO), 0U);

    // Without line buffering, a key arrives without Enter.
    ASSERT_EQ(::write(controller, "i", 1), 1);
    EXPECT_EQ(keyboard.wait_for_key(1s), 'i');
  }
  ASSERT_EQ(::tcgetattr(terminal, &settings), 0);
  EXPECT_EQ(settings.c_lflag & (ICANON | ECHO), static_cast<tcflag_t>(ICANON | ECHO));

  ::close(terminal);
  ::close(controller);
}

}  // namespace
