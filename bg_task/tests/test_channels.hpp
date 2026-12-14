#pragma once

#include <chrono>
#include <cstdint>
#include <string>

#include "bg_task/channel.hpp"
#include "bg_task/health.hpp"
#include "shm_transport/latest.hpp"
#include "shm_transport/queue.hpp"

/// What the tests and the tasks in test_tasks.cpp share.
namespace test_channels {

// SumTask receives numbers and returns their sum.
struct Sum {
  double total;
  std::int32_t count;
};
using Numbers = shm_transport::Queue<double, 16>;
using Sums = shm_transport::Latest<Sum>;

// The other tasks report each call the framework makes to them.
enum class Call : std::uint8_t { Constructed, Updated, Stopped, Destroyed };
struct Event {
  Call call;
  std::chrono::steady_clock::time_point time;  ///< The same clock in every process.
};
using Events = shm_transport::Queue<Event, 1024>;

constexpr std::chrono::milliseconds kPeriod{10};

/// For the health channel that is not on the default heartbeat.
constexpr std::chrono::milliseconds kSlowHeartbeat{200};
/// Longer than a second, so that a sleep has both seconds and nanoseconds.
constexpr std::chrono::milliseconds kLongHeartbeat{1250};

/// The names start with a prefix that is unique to each test, so tests can run in parallel.
class Channels {
 public:
  explicit Channels(const std::string& prefix)
      : numbers_{prefix + "_numbers"},
        sums_{prefix + "_sums"},
        events_{prefix + "_events"},
        health_{prefix + "_health"},
        slow_health_{prefix + "_slow_health"},
        long_health_{prefix + "_long_health"} {}

  [[nodiscard]] bg_task::Channel<Numbers> numbers() const { return {numbers_.c_str()}; }
  [[nodiscard]] bg_task::Channel<Sums> sums() const { return {sums_.c_str()}; }
  [[nodiscard]] bg_task::Channel<Events> events() const { return {events_.c_str()}; }
  [[nodiscard]] bg_task::Channel<bg_task::Health> health() const {
    return {.name = health_.c_str()};
  }
  [[nodiscard]] bg_task::Channel<bg_task::Health> slow_health() const {
    return {.name = slow_health_.c_str(), .heartbeat = kSlowHeartbeat};
  }
  [[nodiscard]] bg_task::Channel<bg_task::Health> long_health() const {
    return {.name = long_health_.c_str(), .heartbeat = kLongHeartbeat};
  }

 private:
  std::string numbers_;
  std::string sums_;
  std::string events_;
  std::string health_;
  std::string slow_health_;
  std::string long_health_;
};

}  // namespace test_channels
