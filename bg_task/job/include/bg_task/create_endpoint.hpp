#pragma once

#include <concepts>

#include "bg_task/channel.hpp"
#include "bg_task/create_channel.hpp"
#include "shm_transport/shared_memory.hpp"

namespace bg_task {

/// The job's endpoint of a channel, together with the shared memory it lives in, so that neither
/// outlives the other. Made by create_endpoint().
template <typename Endpoint, typename T>
  requires std::constructible_from<Endpoint, T&>
class JobEndpoint : private shm_transport::SharedMemory<T>, public Endpoint {
  using Memory = shm_transport::SharedMemory<T>;

 public:
  // Bases are built in the order listed, so the memory exists before the endpoint attaches to it,
  // and is destroyed after it.
  explicit JobEndpoint(const Channel<T>& channel)
      : Memory{create_channel(channel)}, Endpoint{*static_cast<Memory&>(*this)} {}
};

/// Creates a channel and attaches the job's endpoint to it, in setup:
/// @code
/// auto parts = bg_task::create_endpoint<robot::PartsChannel::Producer>(robot::kParts);
/// parts.push(part);  // In the cycle.
/// @endcode
/// @return The endpoint. Destroying it removes the channel.
/// @throws std::system_error if a live process holds the name.
template <typename Endpoint, typename T>
[[nodiscard]] JobEndpoint<Endpoint, T> create_endpoint(const Channel<T>& channel) {
  return JobEndpoint<Endpoint, T>{channel};
}

}  // namespace bg_task
