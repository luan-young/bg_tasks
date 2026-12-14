#pragma once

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

}  // namespace bg_task
