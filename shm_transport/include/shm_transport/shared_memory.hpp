#pragma once

#include <atomic>
#include <concepts>
#include <expected>
#include <new>
#include <string>
#include <type_traits>
#include <utility>

#include "shm_transport/segment.hpp"

namespace shm_transport {

/// A T in named shared memory, for exactly two processes: one creates it, the other opens it.
///
/// Creating and opening make system calls, so both belong in setup, not in the 1 kHz cycle.
/// System errors are thrown as std::system_error.
///
/// The creator holds a file lock that the kernel drops when its process dies, so memory left
/// behind by a crash is never mistaken for a live one. A child forked by the creator would keep
/// the lock.
///
/// T's destructor never runs, because the other process may still be using the object.
template <std::default_initializable T>
  requires std::is_trivially_destructible_v<T>
class SharedMemory {
 public:
  /// Creates the memory, replacing what a crashed creator left behind. Destroying the result
  /// removes the name; a process that has it open can keep using it.
  /// @throws std::system_error if a live process holds the name.
  [[nodiscard]] static SharedMemory create(const std::string& name) {
    auto segment = detail::Segment::create(name, sizeof(Block));
    auto* block = new (segment.memory()) Block{.header = {.type = detail::type_id<T>()}};
    // Release publishes the header and the object to the process that opens them.
    block->header.state.store(detail::State::Ready, std::memory_order_release);
    return SharedMemory{std::move(segment)};
  }

  /// Opens the memory made by create(). Never waits. Succeeds at most once per creation; a failed
  /// attempt does not count.
  [[nodiscard]] static std::expected<SharedMemory, OpenError> open(const std::string& name) {
    auto segment = detail::Segment::open(name, sizeof(Block), detail::type_id<T>());
    if (!segment) return std::unexpected{segment.error()};
    return SharedMemory{std::move(*segment)};
  }

  /// For the side that opened it: false once the creator has destroyed its SharedMemory, or its
  /// process has ended in any way. Makes a system call.
  [[nodiscard]] bool creator_is_alive() const { return segment_.creator_is_alive(); }

  /// The object. Stays at the same address when the SharedMemory is moved.
  [[nodiscard]] T& operator*() const noexcept {
    return static_cast<Block*>(segment_.memory())->object;
  }

 private:
  struct Block {
    detail::Header header;
    T object{};
  };
  static_assert(alignof(Block) <= 4096, "mappings are only aligned to a page");

  explicit SharedMemory(detail::Segment segment) noexcept : segment_{std::move(segment)} {}

  detail::Segment segment_;
};

}  // namespace shm_transport
