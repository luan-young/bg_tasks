#pragma once

#include <atomic>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <new>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace shm_transport {

enum class OpenError : std::uint8_t {
  NotReady,     // No live creator has finished creating it. Trying again later may succeed.
  Mismatch,     // It holds a different type. Permanent.
  AlreadyOpen,  // It was opened before, even if that process is gone. Permanent.
};

namespace detail {

// What both executables must agree on before either touches the object.
struct TypeId {
  std::uint64_t name_hash;
  std::uint64_t size;
  std::uint64_t alignment;

  bool operator==(const TypeId&) const = default;
};

// FNV-1a, because std::hash may differ between two executables.
constexpr std::uint64_t hash(std::string_view text) noexcept {
  std::uint64_t result = 0xcbf29ce484222325;
  for (const char c : text) result = (result ^ static_cast<unsigned char>(c)) * 0x100000001b3;
  return result;
}

template <typename T>
TypeId type_id() noexcept {
  return {.name_hash = hash(typeid(T).name()), .size = sizeof(T), .alignment = alignof(T)};
}

// Creating is zero, the content of new shared memory.
enum class State : std::uint8_t { Creating = 0, Ready, Opened };

// First bytes of the shared memory, in front of the object.
struct Header {
  TypeId type;
  std::atomic<State> state{State::Creating};

  static_assert(std::atomic<State>::is_always_lock_free);
};

// Owns the mapping and, on the creator's side, the name and the lock that shows it is alive.
class Segment {
 public:
  // Returns zeroed memory. The caller constructs the header and the object.
  static Segment create(const std::string& name, std::size_t size);
  static std::expected<Segment, OpenError> open(const std::string& name, std::size_t size,
                                                const TypeId& type);
  ~Segment();
  Segment(Segment&& other) noexcept;
  Segment& operator=(Segment&&) = delete;

  [[nodiscard]] void* memory() const noexcept { return memory_; }

 private:
  Segment() = default;
  void map(int fd, std::size_t size);

  std::string owned_path_;  // Empty unless this is the creator.
  int lock_fd_ = -1;
  void* memory_ = nullptr;
  std::size_t size_ = 0;
};

}  // namespace detail

// A T in named shared memory, for exactly two processes: one creates it, the other opens it.
//
// Creating and opening make system calls, so both belong in setup, not in the 1 kHz cycle. System
// errors are thrown as std::system_error.
//
// The creator holds a file lock that the kernel drops when its process dies, so memory left behind
// by a crash is never mistaken for a live one. A child forked by the creator would keep the lock.
//
// T's destructor never runs, because the other process may still be using the object.
template <std::default_initializable T>
  requires std::is_trivially_destructible_v<T>
class SharedMemory {
 public:
  // Replaces what a crashed creator left behind. Throws if a live process holds the name.
  // Destroying the returned object removes the name; a process that has it open can keep using it.
  [[nodiscard]] static SharedMemory create(const std::string& name) {
    auto segment = detail::Segment::create(name, sizeof(Block));
    auto* block = new (segment.memory()) Block{.header = {.type = detail::type_id<T>()}};
    // Release publishes the header and the object to the process that opens them.
    block->header.state.store(detail::State::Ready, std::memory_order_release);
    return SharedMemory{std::move(segment)};
  }

  // Never waits. Succeeds at most once per creation; a failed attempt does not count.
  [[nodiscard]] static std::expected<SharedMemory, OpenError> open(const std::string& name) {
    auto segment = detail::Segment::open(name, sizeof(Block), detail::type_id<T>());
    if (!segment) return std::unexpected{segment.error()};
    return SharedMemory{std::move(*segment)};
  }

  // Stays at the same address when the SharedMemory is moved.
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
