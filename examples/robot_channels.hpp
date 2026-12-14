#pragma once

#include <cstddef>
#include <cstdint>

#include "bg_task/channel.hpp"
#include "bg_task/health.hpp"
#include "robot_work/part.hpp"
#include "shm_transport/latest.hpp"
#include "shm_transport/queue.hpp"

/// @file
/// What the job and its background tasks exchange. All three programs include this file.

namespace robot {

// Sensor statistics -> job. Only the newest value matters.
struct SensorStatistics {
  double average;          ///< Of the last 10 readings.
  std::uint64_t readings;  ///< Since the task started.
};
using StatisticsChannel = shm_transport::Latest<SensorStatistics>;
inline constexpr bg_task::Channel<StatisticsChannel> kStatistics{"robot_sensor_statistics"};

// Job -> parts recorder. Every part matters.
inline constexpr std::size_t kPartsCapacity = 64;
using PartsChannel = shm_transport::Queue<Part, kPartsCapacity>;
inline constexpr bg_task::Channel<PartsChannel> kParts{"robot_parts"};

inline constexpr bg_task::Channel<bg_task::Health> kStatisticsHealth{"robot_statistics_health"};
inline constexpr bg_task::Channel<bg_task::Health> kRecorderHealth{"robot_recorder_health"};

}  // namespace robot
