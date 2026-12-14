#pragma once

#include "bg_task/channel.hpp"
#include "shm_transport/shared_memory.hpp"

namespace bg_task {

// The job's side of a channel. Call it during setup, and keep the result for as long as the channel
// is in use. The task's side is Context::open.
template <typename T>
[[nodiscard]] shm_transport::SharedMemory<T> create_channel(const Channel<T>& channel) {
  return shm_transport::SharedMemory<T>::create(channel.name);
}

}  // namespace bg_task
