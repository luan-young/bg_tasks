#include "shm_transport/shared_memory.hpp"

#include <gtest/gtest.h>
#include <sys/mman.h>
#include <unistd.h>

#include <array>
#include <atomic>
#include <chrono>
#include <optional>
#include <string>
#include <system_error>
#include <thread>
#include <tuple>
#include <type_traits>
#include <utility>

#include "shm_transport/latest.hpp"
#include "shm_transport/queue.hpp"
#include "shm_transport_testing/child_process.hpp"
#include "shm_transport_testing/deadline.hpp"
#include "shm_transport_testing/pattern.hpp"
#include "shm_transport_testing/shared_object.hpp"

namespace {

using namespace shm_transport;
using namespace shm_transport_testing;

using IntQueue = Queue<int, 4>;
using IntQueueMemory = SharedMemory<IntQueue>;

static_assert(!std::is_copy_constructible_v<IntQueueMemory>);
static_assert(std::is_move_constructible_v<IntQueueMemory>);

void pause() { std::this_thread::sleep_for(std::chrono::milliseconds{1}); }

// Retries while the memory is not ready, as a task started before the job does.
template <typename T>
std::optional<SharedMemory<T>> open_when_ready(const std::string& name) {
  const Deadline deadline;
  while (!deadline.expired()) {
    auto memory = SharedMemory<T>::open(name);
    if (memory) return std::move(*memory);
    if (memory.error() != OpenError::NotReady) return std::nullopt;
    pause();
  }
  return std::nullopt;
}

class SharedMemoryTest : public ::testing::Test {
 protected:
  // A leftover from a failed test must not reach the next run.
  void TearDown() override { ::shm_unlink(("/" + name).c_str()); }

  template <typename T>
  std::optional<OpenError> open_error() const {
    const auto memory = SharedMemory<T>::open(name);
    if (memory) return std::nullopt;
    return memory.error();
  }

  // Leaves behind what a job killed in mid-run would, opened by a task or not.
  void crash_a_creator(bool opened) const {
    const SharedObject<std::atomic<bool>> created;
    ChildProcess creator{[&] {
      const auto memory = IntQueueMemory::create(name);
      if (opened && !IntQueueMemory::open(name)) return;
      IntQueue::Producer producer{*memory};
      if (producer.push(13) != PushStatus::Ok) return;
      *created = true;
      while (true) ::pause();
    }};
    ASSERT_TRUE(eventually([&] { return (*created).load(); }));
    creator.kill();
  }

  const std::string name = "shm_transport_test_" + std::to_string(::getpid()) + "_" +
                           ::testing::UnitTest::GetInstance()->current_test_info()->name();
};

TEST_F(SharedMemoryTest, BothSidesUseTheSameObject) {
  const auto created = IntQueueMemory::create(name);
  const auto opened = IntQueueMemory::open(name);
  ASSERT_TRUE(opened.has_value());
  EXPECT_NE(&*created, &**opened) << "expected two mappings, as two processes would have";

  IntQueue::Producer producer{*created};
  IntQueue::Consumer consumer{**opened};
  ASSERT_EQ(producer.push(42), PushStatus::Ok);
  int out = -1;
  EXPECT_EQ(consumer.pop(out), PopStatus::Ok);
  EXPECT_EQ(out, 42);
}

TEST_F(SharedMemoryTest, OpenBeforeCreateIsNotReady) {
  EXPECT_EQ(open_error<IntQueue>(), OpenError::NotReady);
}

TEST_F(SharedMemoryTest, ProcessStartedBeforeCreationExchangesData) {
  const ChildProcess task{[&] {
    const auto memory = open_when_ready<Latest<Pattern>>(name);
    if (!memory) return;
    Latest<Pattern>::Writer writer{**memory};
    if (writer.write(Pattern::make(42)) != WriteStatus::Ok) return;
  }};

  const auto memory = SharedMemory<Latest<Pattern>>::create(name);
  Latest<Pattern>::Reader reader{*memory};
  Pattern out;
  ASSERT_TRUE(eventually([&] { return reader.read(out) == ReadStatus::Fresh; }));
  EXPECT_TRUE(out.intact());
  EXPECT_EQ(out.sequence(), 42U);
}

TEST_F(SharedMemoryTest, SecondOpenIsRefusedEvenAfterTheFirstIsGone) {
  const auto created = IntQueueMemory::create(name);
  {
    const auto first = IntQueueMemory::open(name);
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(open_error<IntQueue>(), OpenError::AlreadyOpen);
  }
  EXPECT_EQ(open_error<IntQueue>(), OpenError::AlreadyOpen);
}

TEST_F(SharedMemoryTest, OnlyOneOfManyThreadsCanOpen) {
  const auto created = IntQueueMemory::create(name);
  std::atomic<bool> go = false;
  std::atomic<int> successes = 0;
  {
    std::array<std::jthread, 8> threads;
    for (auto& thread : threads) {
      thread = std::jthread{[&] {
        go.wait(false);
        if (IntQueueMemory::open(name)) ++successes;
      }};
    }
    go = true;
    go.notify_all();
  }
  EXPECT_EQ(successes, 1);
}

TEST_F(SharedMemoryTest, OnlyOneOfTwoProcessesCanOpen) {
  const SharedObject<std::atomic<int>> successes;
  const SharedObject<std::atomic<int>> finished;
  const auto compete = [&] {
    if (open_when_ready<IntQueue>(name)) ++*successes;
    ++*finished;
  };
  const ChildProcess first{compete};
  const ChildProcess second{compete};

  const auto created = IntQueueMemory::create(name);
  ASSERT_TRUE(eventually([&] { return *finished == 2; }));
  EXPECT_EQ(*successes, 1);
}

TEST_F(SharedMemoryTest, OpeningAsAnotherTypeIsAMismatch) {
  static_assert(sizeof(Queue<float, 4>) == sizeof(IntQueue));
  const auto created = IntQueueMemory::create(name);
  EXPECT_EQ((open_error<Queue<float, 4>>()), OpenError::Mismatch) << "same size";
  EXPECT_EQ((open_error<Queue<int, 1024>>()), OpenError::Mismatch) << "larger than the memory";
  EXPECT_EQ(open_error<Latest<int>>(), OpenError::Mismatch) << "another kind of channel";

  EXPECT_TRUE(IntQueueMemory::open(name).has_value()) << "a mismatch must not use up the open";
}

TEST_F(SharedMemoryTest, DestroyingTheCreatorRemovesTheName) {
  {
    const auto created = IntQueueMemory::create(name);
  }
  EXPECT_EQ(open_error<IntQueue>(), OpenError::NotReady);
}

TEST_F(SharedMemoryTest, OpenedMemoryOutlivesTheCreator) {
  std::optional<IntQueueMemory> created{IntQueueMemory::create(name)};
  const auto opened = IntQueueMemory::open(name);
  ASSERT_TRUE(opened.has_value());
  IntQueue::Producer producer{**created};
  ASSERT_EQ(producer.push(42), PushStatus::Ok);
  created.reset();

  IntQueue::Consumer consumer{**opened};
  int out = -1;
  EXPECT_EQ(consumer.pop(out), PopStatus::Ok);
  EXPECT_EQ(out, 42);
}

TEST_F(SharedMemoryTest, MovingKeepsTheNameAndTheAddress) {
  std::optional<IntQueueMemory> original{IntQueueMemory::create(name)};
  const IntQueue* const address = &**original;
  const IntQueueMemory moved{std::move(*original)};
  original.reset();
  EXPECT_EQ(&*moved, address);
  EXPECT_TRUE(IntQueueMemory::open(name).has_value());
}

TEST_F(SharedMemoryTest, LeftoverOfACrashedCreatorIsNotReady) {
  ASSERT_NO_FATAL_FAILURE(crash_a_creator(/*opened=*/false));
  EXPECT_EQ(open_error<IntQueue>(), OpenError::NotReady);
}

// Otherwise a task started before the new job would give up instead of waiting for it.
TEST_F(SharedMemoryTest, OpenedLeftoverOfACrashedCreatorIsNotReady) {
  ASSERT_NO_FATAL_FAILURE(crash_a_creator(/*opened=*/true));
  EXPECT_EQ(open_error<IntQueue>(), OpenError::NotReady);
}

TEST_F(SharedMemoryTest, CreateReplacesTheLeftoverOfACrashedCreator) {
  ASSERT_NO_FATAL_FAILURE(crash_a_creator(/*opened=*/true));
  const auto created = IntQueueMemory::create(name);
  const auto opened = IntQueueMemory::open(name);
  ASSERT_TRUE(opened.has_value());
  IntQueue::Consumer consumer{**opened};
  int out = -1;
  EXPECT_EQ(consumer.pop(out), PopStatus::Empty) << "old data must be gone";
}

TEST_F(SharedMemoryTest, OpenerSeesWhenTheCreatorLetsGo) {
  std::optional<IntQueueMemory> created{IntQueueMemory::create(name)};
  const auto opened = IntQueueMemory::open(name);
  ASSERT_TRUE(opened.has_value());
  EXPECT_TRUE(opened->creator_is_alive());
  created.reset();
  EXPECT_FALSE(opened->creator_is_alive());
}

TEST_F(SharedMemoryTest, OpenerSeesWhenTheCreatorIsKilled) {
  ChildProcess creator{[&] {
    const auto memory = IntQueueMemory::create(name);
    while (true) ::pause();
  }};
  const auto opened = open_when_ready<IntQueue>(name);
  if (!opened) FAIL() << "could not open the memory";
  EXPECT_TRUE(opened->creator_is_alive());
  creator.kill();
  EXPECT_FALSE(opened->creator_is_alive());
}

TEST_F(SharedMemoryTest, CreateThrowsWhileTheNameIsInUse) {
  const auto created = IntQueueMemory::create(name);
  EXPECT_THROW(std::ignore = IntQueueMemory::create(name), std::system_error);
  EXPECT_TRUE(IntQueueMemory::open(name).has_value()) << "the first one must be unaffected";
}

TEST_F(SharedMemoryTest, InvalidNameThrows) {
  EXPECT_THROW(std::ignore = IntQueueMemory::create("a/b"), std::system_error);
  EXPECT_THROW(std::ignore = IntQueueMemory::open("a/b"), std::system_error);
}

}  // namespace
