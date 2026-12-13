#pragma once

#include "shm_transport/shared_memory.hpp"

namespace bg_task {

// Names a channel and fixes its type. Declare each one once, in a header that both the job and the
// task include:
//
//   inline constexpr bg_task::Channel<Latest<ForceStat>> kForceStat{"force_stat"};
template <typename T>
struct Channel {
  using Type = T;

  const char* name = nullptr;
};

// The job's side. Call it during setup, and keep the result for as long as the channel is in use.
template <typename T>
[[nodiscard]] shm_transport::SharedMemory<T> create(const Channel<T>& channel) {
  return shm_transport::SharedMemory<T>::create(channel.name);
}

}  // namespace bg_task
