#pragma once

#include "bg_task/channel.hpp"
#include "shm_transport/shared_memory.hpp"

namespace bg_task {

/// Creates the job's side of a channel, in setup. The task's side is Context::open.
/// @return The shared memory. Destroying it removes the channel.
/// @throws std::system_error if a live process holds the name.
template <typename T>
[[nodiscard]] shm_transport::SharedMemory<T> create_channel(const Channel<T>& channel) {
  return shm_transport::SharedMemory<T>::create(channel.name);
}

}  // namespace bg_task
