#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>
#include <string_view>
#include <typeinfo>

namespace shm_transport {

/// Why SharedMemory::open() failed.
enum class OpenError : std::uint8_t {
  NotReady,     ///< No live creator has finished creating it. Trying again later may succeed.
  Mismatch,     ///< It holds a different type. Permanent.
  AlreadyOpen,  ///< It was opened before, even if that process is gone. Permanent.
};

/// The untyped part of SharedMemory. Use SharedMemory instead.
namespace detail {

/// What both executables must agree on before either touches the object.
struct TypeId {
  std::uint64_t name_hash;
  std::uint64_t size;
  std::uint64_t alignment;

  bool operator==(const TypeId&) const = default;
};

/// FNV-1a, because std::hash may differ between two executables.
constexpr std::uint64_t hash(std::string_view text) noexcept {
  std::uint64_t result = 0xcbf29ce484222325;
  for (const char c : text) result = (result ^ static_cast<unsigned char>(c)) * 0x100000001b3;
  return result;
}

template <typename T>
TypeId type_id() noexcept {
  return {.name_hash = hash(typeid(T).name()), .size = sizeof(T), .alignment = alignof(T)};
}

/// Progress of the handover. Creating is zero, the content of new shared memory.
enum class State : std::uint8_t { Creating = 0, Ready, Opened };

/// First bytes of the shared memory, in front of the object.
struct Header {
  TypeId type;
  std::atomic<State> state{State::Creating};

  static_assert(std::atomic<State>::is_always_lock_free);
};

/// Owns the mapping and the file. On the creator's side also the name, and the lock on the file
/// that shows it is alive.
class Segment {
 public:
  /// Creates and maps zeroed memory. The caller constructs the header and the object.
  static Segment create(const std::string& name, std::size_t size);
  static std::expected<Segment, OpenError> open(const std::string& name, std::size_t size,
                                                const TypeId& type);
  ~Segment();
  Segment(Segment&& other) noexcept;
  Segment& operator=(Segment&&) = delete;

  /// For the side that opened it.
  [[nodiscard]] bool creator_is_alive() const;

  [[nodiscard]] void* memory() const noexcept { return memory_; }

 private:
  Segment() = default;
  void map(std::size_t size);

  std::string owned_path_;  ///< Empty unless this is the creator.
  int fd_ = -1;
  void* memory_ = nullptr;
  std::size_t size_ = 0;
};

}  // namespace detail

}  // namespace shm_transport
