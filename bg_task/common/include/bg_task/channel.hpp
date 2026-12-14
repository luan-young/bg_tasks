#pragma once

namespace bg_task {

/// Names a channel and fixes its type. Declare each once, in a header shared by the job and the
/// task:
/// @code
/// inline constexpr bg_task::Channel<Latest<ForceStat>> kForceStat{"force_stat"};
/// @endcode
template <typename T>
struct Channel {
  using Type = T;

  const char* name = nullptr;
};

}  // namespace bg_task
