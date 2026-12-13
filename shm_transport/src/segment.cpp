#include "shm_transport/segment.hpp"

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <system_error>
#include <utility>

namespace shm_transport::detail {
namespace {

[[noreturn]] void fail(int error, const std::string& what) {
  throw std::system_error(error, std::generic_category(), what);
}

class FileDescriptor {
 public:
  explicit FileDescriptor(int fd) noexcept : fd_{fd} {}
  ~FileDescriptor() {
    if (fd_ >= 0) ::close(fd_);
  }
  FileDescriptor(const FileDescriptor&) = delete;
  FileDescriptor& operator=(const FileDescriptor&) = delete;

  [[nodiscard]] int get() const noexcept { return fd_; }
  [[nodiscard]] int release() noexcept { return std::exchange(fd_, -1); }

 private:
  int fd_;
};

// Two bytes are locked separately. A creator holds both for as long as it lives. A process removing
// a leftover holds only kOwnership, so that nobody who opens it meanwhile takes it for a live one.
constexpr off_t kAlive = 0;
constexpr off_t kOwnership = 1;

struct flock write_lock(off_t first, off_t count) {
  struct flock lock{};
  lock.l_type = F_WRLCK;
  lock.l_whence = SEEK_SET;
  lock.l_start = first;
  lock.l_len = count;
  return lock;
}

// Open file description locks: released by the kernel when the process dies, and they also conflict
// between two creators in the same process.
void lock_or_throw(int fd, struct flock lock, const std::string& path) {
  if (::fcntl(fd, F_OFD_SETLK, &lock) == 0) return;
  if (errno == EAGAIN || errno == EACCES) fail(EBUSY, path + " is in use by a live process");
  fail(errno, "lock " + path);
}

bool is_locked_by_creator(int fd) {
  auto lock = write_lock(kAlive, 1);
  if (::fcntl(fd, F_OFD_GETLK, &lock) != 0) fail(errno, "query lock of shared memory");
  return lock.l_type != F_UNLCK;
}

struct stat status(int fd, const std::string& path) {
  struct stat result{};
  if (::fstat(fd, &result) != 0) fail(errno, "fstat " + path);
  return result;
}

// Only the holder of kOwnership may remove the name, and only while it still refers to its file.
void remove_leftover(const std::string& path) {
  const FileDescriptor fd{::shm_open(path.c_str(), O_RDWR, 0)};
  if (fd.get() < 0) {
    if (errno == ENOENT) return;
    fail(errno, "shm_open " + path);
  }
  lock_or_throw(fd.get(), write_lock(kOwnership, 1), path);
  if (status(fd.get(), path).st_nlink > 0) ::shm_unlink(path.c_str());
}

}  // namespace

Segment Segment::create(const std::string& name, std::size_t size) {
  const std::string path = "/" + name;
  remove_leftover(path);

  FileDescriptor fd{::shm_open(path.c_str(), O_RDWR | O_CREAT | O_EXCL, S_IRUSR | S_IWUSR)};
  if (fd.get() < 0) fail(errno, "shm_open " + path);
  lock_or_throw(fd.get(), write_lock(kAlive, 2), path);
  // Before the lock was taken, another creator could have removed the file as a leftover.
  if (status(fd.get(), path).st_nlink == 0) fail(EBUSY, path + " was taken by another process");

  Segment segment;
  segment.owned_path_ = path;
  segment.fd_ = fd.release();
  // Reserves the memory now. With ftruncate, running out would be a SIGBUS on first use.
  const int error = ::posix_fallocate(segment.fd_, 0, static_cast<off_t>(size));
  if (error != 0) fail(error, "posix_fallocate " + path);
  segment.map(size);
  return segment;
}

std::expected<Segment, OpenError> Segment::open(const std::string& name, std::size_t size,
                                                const TypeId& type) {
  const std::string path = "/" + name;
  FileDescriptor fd{::shm_open(path.c_str(), O_RDWR, 0)};
  if (fd.get() < 0) {
    if (errno == ENOENT) return std::unexpected{OpenError::NotReady};
    fail(errno, "shm_open " + path);
  }
  if (!is_locked_by_creator(fd.get())) return std::unexpected{OpenError::NotReady};
  // Touching a mapping past the end of its file is a SIGBUS, so check before reading the header.
  const auto file_size = static_cast<std::size_t>(status(fd.get(), path).st_size);
  if (file_size < sizeof(Header)) return std::unexpected{OpenError::NotReady};

  Segment segment;
  segment.fd_ = fd.release();
  segment.map(size);
  auto& header = *static_cast<Header*>(segment.memory_);
  // Acquire makes the header and the object behind Ready visible.
  if (header.state.load(std::memory_order_acquire) == State::Creating) {
    return std::unexpected{OpenError::NotReady};
  }
  if (header.type != type || file_size < size) return std::unexpected{OpenError::Mismatch};
  auto expected = State::Ready;
  if (!header.state.compare_exchange_strong(expected, State::Opened, std::memory_order_acquire)) {
    return std::unexpected{OpenError::AlreadyOpen};
  }
  return segment;
}

Segment::~Segment() {
  if (memory_ != nullptr) ::munmap(memory_, size_);
  // The name goes first: without the lock, it could already belong to a new creator.
  if (!owned_path_.empty()) ::shm_unlink(owned_path_.c_str());
  if (fd_ >= 0) ::close(fd_);
}

Segment::Segment(Segment&& other) noexcept
    : owned_path_{std::exchange(other.owned_path_, {})},
      fd_{std::exchange(other.fd_, -1)},
      memory_{std::exchange(other.memory_, nullptr)},
      size_{std::exchange(other.size_, 0)} {}

bool Segment::creator_is_alive() const { return is_locked_by_creator(fd_); }

void Segment::map(std::size_t size) {
  // MAP_POPULATE takes the page faults now instead of in the cycle.
  void* memory = ::mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_POPULATE, fd_, 0);
  if (memory == MAP_FAILED) fail(errno, "mmap");
  memory_ = memory;
  size_ = size;
}

}  // namespace shm_transport::detail
