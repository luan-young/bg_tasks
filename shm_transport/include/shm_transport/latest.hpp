#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

#include "shm_transport/shareable.hpp"

namespace shm_transport {

/// Result of Latest::Reader::read().
enum class ReadStatus : std::uint8_t {
  Unset,  ///< Nothing has been written yet. The output is untouched.
  Fresh,  ///< The output holds a value this reader had not seen.
  Stale,  ///< Nothing new since the last read. The output holds the same value again.
  Fault,  ///< The shared state is corrupt. The output is untouched. Permanent.
};

/// Result of Latest::Writer::write().
enum class WriteStatus : std::uint8_t {
  Ok,     ///< Published. Replaces the previous value, whether or not it was read.
  Fault,  ///< The shared state is corrupt. Permanent.
};

/// Wait-free channel that keeps only the newest value, for one writer and one reader.
///
/// The Latest object lives in shared memory. Each side attaches one Writer or Reader, which keeps
/// its own state in private memory, out of reach of a misbehaving peer.
///
/// Triple buffer: the writer owns one slot, the reader owns one, and the third is in the middle.
/// Each side swaps its slot with the middle one in a single atomic exchange, so neither ever waits
/// for the other and no slot is accessed by both.
template <Shareable T>
class Latest {
 public:
  Latest() = default;
  Latest(const Latest&) = delete;
  Latest& operator=(const Latest&) = delete;

  /// The writing side. At most one per channel, over the channel's whole lifetime.
  class Writer {
   public:
    explicit Writer(Latest& channel) noexcept : channel_{channel} {}
    Writer(const Writer&) = delete;
    Writer& operator=(const Writer&) = delete;

    /// Publishes @p value.
    [[nodiscard]] WriteStatus write(const T& value) noexcept {
      if (faulted_) return WriteStatus::Fault;
      channel_.slots_[own_].value = value;
      // Release publishes the slot just filled; acquire waits for the reader's last access to the
      // slot received.
      const std::uint32_t previous =
          channel_.middle_.exchange(own_ | kFresh, std::memory_order_acq_rel);
      if (!can_take(previous, own_)) {
        faulted_ = true;
        return WriteStatus::Fault;
      }
      own_ = previous & kIndexMask;
      return WriteStatus::Ok;
    }

   private:
    Latest& channel_;
    std::uint32_t own_ = 0;
    bool faulted_ = false;
  };

  /// The reading side. At most one per channel, over the channel's whole lifetime.
  class Reader {
   public:
    explicit Reader(Latest& channel) noexcept : channel_{channel} {}
    Reader(const Reader&) = delete;
    Reader& operator=(const Reader&) = delete;

    /// Copies the newest value into @p out.
    [[nodiscard]] ReadStatus read(T& out) noexcept {
      if (faulted_) return ReadStatus::Fault;
      ReadStatus status = has_value_ ? ReadStatus::Stale : ReadStatus::Unset;
      std::uint32_t middle = channel_.middle_.load(std::memory_order_relaxed);
      if ((middle & kFresh) != 0) {
        middle = channel_.middle_.exchange(own_, std::memory_order_acq_rel);
        status = ReadStatus::Fresh;
      }
      if (!can_take(middle, own_)) {
        faulted_ = true;
        return ReadStatus::Fault;
      }
      if (status == ReadStatus::Fresh) {
        own_ = middle & kIndexMask;
        has_value_ = true;
      }
      if (status != ReadStatus::Unset) out = channel_.slots_[own_].value;
      return status;
    }

   private:
    Latest& channel_;
    std::uint32_t own_ = 2;
    bool has_value_ = false;
    bool faulted_ = false;
  };

 private:
  // middle_ holds a slot index, plus kFresh if the reader has not taken that slot yet.
  static constexpr std::uint32_t kIndexMask = 0b011;
  static constexpr std::uint32_t kFresh = 0b100;
  static constexpr std::size_t kSlots = 3;
  static constexpr std::size_t kCacheLine = 64;

  /// False if @p middle could not have come from a correct peer, given the slot this side owns.
  static constexpr bool can_take(std::uint32_t middle, std::uint32_t own) noexcept {
    const std::uint32_t index = middle & kIndexMask;
    return (middle & ~(kIndexMask | kFresh)) == 0 && index < kSlots && index != own;
  }

  /// On its own cache lines, so one side's writes do not slow down the other.
  struct alignas(kCacheLine) alignas(T) Slot {
    T value{};
  };

  static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

  std::array<Slot, kSlots> slots_{};
  alignas(kCacheLine) std::atomic<std::uint32_t> middle_{1};
};

}  // namespace shm_transport
