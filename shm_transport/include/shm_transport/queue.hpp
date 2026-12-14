#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>

#include "shm_transport/shareable.hpp"

namespace shm_transport {

/// Result of Queue::Producer::push().
enum class PushStatus : std::uint8_t {
  Ok,     ///< Queued.
  Full,   ///< Rejected and counted in dropped(). Queued values are untouched.
  Fault,  ///< The shared state is corrupt. Permanent.
};

/// Result of Queue::Consumer::pop().
enum class PopStatus : std::uint8_t {
  Ok,     ///< The output holds the oldest queued value, now removed.
  Empty,  ///< Nothing is queued. The output is untouched.
  Fault,  ///< The shared state is corrupt. The output is untouched. Permanent.
};

/// Wait-free FIFO channel holding up to N values, for one producer and one consumer.
///
/// The Queue object lives in shared memory. Each side attaches one Producer or Consumer, which
/// keeps its own state in private memory, out of reach of a misbehaving peer.
///
/// Ring buffer: pushed_ and popped_ only grow, and only their own side writes them. Their
/// difference is the number of queued values, so anything above N means the shared state is
/// corrupt.
template <Shareable T, std::size_t N>
  requires(N > 0)
class Queue {
 public:
  Queue() = default;
  Queue(const Queue&) = delete;
  Queue& operator=(const Queue&) = delete;

  /// The producing side. At most one per channel, over the channel's whole lifetime.
  class Producer {
   public:
    explicit Producer(Queue& channel) noexcept : channel_{channel} {}
    Producer(const Producer&) = delete;
    Producer& operator=(const Producer&) = delete;

    /// Appends @p value, or rejects it if the queue is full.
    [[nodiscard]] PushStatus push(const T& value) noexcept {
      if (faulted_) return PushStatus::Fault;
      // Acquire waits for the consumer's last access to the slots it freed.
      const std::uint64_t queued = pushed_ - channel_.popped_.load(std::memory_order_acquire);
      if (queued > N) {
        faulted_ = true;
        return PushStatus::Fault;
      }
      if (queued == N) {
        channel_.dropped_.store(++dropped_, std::memory_order_relaxed);
        return PushStatus::Full;
      }
      channel_.slots_[pushed_ % N] = value;
      channel_.pushed_.store(++pushed_, std::memory_order_release);
      return PushStatus::Ok;
    }

   private:
    Queue& channel_;
    std::uint64_t pushed_ = 0;
    std::uint64_t dropped_ = 0;
    bool faulted_ = false;
  };

  /// The consuming side. At most one per channel, over the channel's whole lifetime.
  class Consumer {
   public:
    explicit Consumer(Queue& channel) noexcept : channel_{channel} {}
    Consumer(const Consumer&) = delete;
    Consumer& operator=(const Consumer&) = delete;

    /// Moves the oldest queued value into @p out.
    [[nodiscard]] PopStatus pop(T& out) noexcept {
      if (faulted_) return PopStatus::Fault;
      // Acquire makes the values behind pushed_ visible.
      const std::uint64_t queued = channel_.pushed_.load(std::memory_order_acquire) - popped_;
      if (queued > N) {
        faulted_ = true;
        return PopStatus::Fault;
      }
      if (queued == 0) return PopStatus::Empty;
      out = channel_.slots_[popped_ % N];
      channel_.popped_.store(++popped_, std::memory_order_release);
      return PopStatus::Ok;
    }

    /// Pushes rejected with Full so far, so the consumer knows its data has gaps.
    [[nodiscard]] std::uint64_t dropped() const noexcept {
      return channel_.dropped_.load(std::memory_order_relaxed);
    }

   private:
    Queue& channel_;
    std::uint64_t popped_ = 0;
    bool faulted_ = false;
  };

 private:
  static constexpr std::size_t kCacheLine = 64;
  static_assert(std::atomic<std::uint64_t>::is_always_lock_free);

  // Own cache lines, so one side's writes do not slow down the other.
  alignas(kCacheLine) std::atomic<std::uint64_t> pushed_{0};
  std::atomic<std::uint64_t> dropped_{0};
  alignas(kCacheLine) std::atomic<std::uint64_t> popped_{0};
  alignas(kCacheLine) std::array<T, N> slots_{};
};

}  // namespace shm_transport
