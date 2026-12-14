#pragma once

#include <concepts>
#include <type_traits>

namespace shm_transport {

/// Data that can be copied between processes byte by byte. Pointers and references nested inside
/// T cannot be detected here and must not be used: they are meaningless in the other process.
template <typename T>
concept Shareable = std::is_trivially_copyable_v<T> && std::default_initializable<T> &&
                    !std::is_pointer_v<T> && !std::is_member_pointer_v<T>;

}  // namespace shm_transport
