#pragma once

#include <cstring>

namespace shm_transport_testing {

/// Simulates a faulty peer overwriting the whole channel with garbage.
template <typename Channel>
void scribble(Channel& channel) {
  std::memset(static_cast<void*>(&channel), 0x7F, sizeof(Channel));
}

}  // namespace shm_transport_testing
