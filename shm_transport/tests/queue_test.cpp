#include "shm_transport/queue.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <thread>

#include "shm_transport_testing/child_process.hpp"
#include "shm_transport_testing/deadline.hpp"
#include "shm_transport_testing/pattern.hpp"
#include "shm_transport_testing/scribble.hpp"
#include "shm_transport_testing/shared_object.hpp"

namespace {

using namespace shm_transport;
using namespace shm_transport_testing;

class QueueTest : public ::testing::Test {
 protected:
  using Channel = Queue<int, 3>;  // Not a power of two, on purpose.

  void fill() {
    for (int i = 1; i <= 3; ++i) ASSERT_EQ(producer.push(i), PushStatus::Ok);
  }

  Channel channel;
  Channel::Producer producer{channel};
  Channel::Consumer consumer{channel};
  int out = -1;
};

TEST_F(QueueTest, PopFromEmptyLeavesOutputUntouched) {
  EXPECT_EQ(consumer.pop(out), PopStatus::Empty);
  EXPECT_EQ(out, -1);
}

TEST_F(QueueTest, DeliversEveryValueOnceInOrder) {
  ASSERT_NO_FATAL_FAILURE(fill());
  for (int i = 1; i <= 3; ++i) {
    EXPECT_EQ(consumer.pop(out), PopStatus::Ok);
    EXPECT_EQ(out, i);
  }
  EXPECT_EQ(consumer.pop(out), PopStatus::Empty);
}

TEST_F(QueueTest, PushToFullIsRejectedAndKeepsQueuedValues) {
  ASSERT_NO_FATAL_FAILURE(fill());
  EXPECT_EQ(producer.push(99), PushStatus::Full);
  for (int i = 1; i <= 3; ++i) {
    EXPECT_EQ(consumer.pop(out), PopStatus::Ok);
    EXPECT_EQ(out, i);
  }
  EXPECT_EQ(consumer.pop(out), PopStatus::Empty);
}

TEST_F(QueueTest, ConsumerSeesHowManyValuesWereDropped) {
  ASSERT_NO_FATAL_FAILURE(fill());
  EXPECT_EQ(consumer.dropped(), 0u);
  EXPECT_EQ(producer.push(98), PushStatus::Full);
  EXPECT_EQ(producer.push(99), PushStatus::Full);
  EXPECT_EQ(consumer.dropped(), 2u);
}

TEST_F(QueueTest, PopMakesRoomForOnePush) {
  ASSERT_NO_FATAL_FAILURE(fill());
  ASSERT_EQ(consumer.pop(out), PopStatus::Ok);
  EXPECT_EQ(producer.push(4), PushStatus::Ok);
  EXPECT_EQ(producer.push(5), PushStatus::Full);
}

TEST_F(QueueTest, KeepsOrderAcrossManyWrapArounds) {
  for (int i = 0; i < 100; i += 2) {
    ASSERT_EQ(producer.push(i), PushStatus::Ok);
    ASSERT_EQ(producer.push(i + 1), PushStatus::Ok);
    ASSERT_EQ(consumer.pop(out), PopStatus::Ok);
    ASSERT_EQ(out, i);
    ASSERT_EQ(consumer.pop(out), PopStatus::Ok);
    ASSERT_EQ(out, i + 1);
  }
}

TEST_F(QueueTest, CorruptedChannelFaultsTheConsumerPermanently) {
  ASSERT_EQ(producer.push(42), PushStatus::Ok);
  scribble(channel);
  EXPECT_EQ(consumer.pop(out), PopStatus::Fault);
  EXPECT_EQ(consumer.pop(out), PopStatus::Fault);
  EXPECT_EQ(out, -1);
}

TEST_F(QueueTest, CorruptedChannelFaultsTheProducerPermanently) {
  scribble(channel);
  EXPECT_EQ(producer.push(1), PushStatus::Fault);
  EXPECT_EQ(producer.push(2), PushStatus::Fault);
}

using PatternQueue = Queue<Pattern, 8>;

// Pops while a peer pushes sequences 1, 2, 3... and checks that none is torn, lost or reordered.
void expect_complete_stream(PatternQueue::Consumer& consumer, std::uint64_t& last) {
  constexpr std::uint64_t kValues = 10'000;
  const Deadline deadline;
  while (last < kValues && !deadline.expired()) {
    Pattern out;
    const PopStatus status = consumer.pop(out);
    if (status == PopStatus::Empty) continue;
    ASSERT_EQ(status, PopStatus::Ok);
    ASSERT_TRUE(out.intact());
    ASSERT_EQ(out.sequence(), last + 1);
    last = out.sequence();
  }
  EXPECT_EQ(last, kValues) << "timed out";
}

TEST(QueueConcurrencyTest, NothingIsTornLostOrReorderedBetweenThreads) {
  PatternQueue channel;
  std::atomic<bool> push_failed = false;
  std::jthread peer([&](const std::stop_token& stop) {
    PatternQueue::Producer producer{channel};
    for (std::uint64_t i = 1; !stop.stop_requested();) {
      const PushStatus status = producer.push(Pattern::make(i));
      if (status == PushStatus::Ok)
        ++i;
      else if (status != PushStatus::Full)
        push_failed = true;
    }
  });
  PatternQueue::Consumer consumer{channel};
  std::uint64_t last = 0;
  expect_complete_stream(consumer, last);
  peer.request_stop();
  peer.join();
  EXPECT_FALSE(push_failed);
}

TEST(QueueProcessTest, ConsumerDrainsWhatAKilledProducerLeft) {
  SharedObject<PatternQueue> channel;
  ChildProcess peer([&] {
    PatternQueue::Producer producer{*channel};
    for (std::uint64_t i = 1;;) {
      if (producer.push(Pattern::make(i)) == PushStatus::Ok) ++i;
    }
  });
  PatternQueue::Consumer consumer{*channel};
  std::uint64_t last = 0;
  ASSERT_NO_FATAL_FAILURE(expect_complete_stream(consumer, last));
  peer.kill();

  Pattern out;
  PopStatus status = consumer.pop(out);
  for (int n = 0; n < 8 && status == PopStatus::Ok; ++n) {
    EXPECT_TRUE(out.intact());
    EXPECT_EQ(out.sequence(), ++last);
    status = consumer.pop(out);
  }
  EXPECT_EQ(status, PopStatus::Empty);
}

TEST(QueueProcessTest, ProducerGetsFullAfterConsumerIsKilled) {
  SharedObject<PatternQueue> channel;
  SharedObject<std::atomic<int>> pops;
  ChildProcess peer([&] {
    PatternQueue::Consumer consumer{*channel};
    for (Pattern out;; ++*pops) (void)consumer.pop(out);
  });
  PatternQueue::Producer producer{*channel};
  const Deadline deadline;
  std::uint64_t i = 0;
  while (*pops < 1'000 && !deadline.expired()) {
    ASSERT_NE(producer.push(Pattern::make(++i)), PushStatus::Fault);
  }
  ASSERT_GE(*pops, 1'000) << "timed out";
  peer.kill();

  for (int n = 0; n < 8; ++n) (void)producer.push(Pattern::make(++i));
  for (int n = 0; n < 1'000; ++n) ASSERT_EQ(producer.push(Pattern::make(++i)), PushStatus::Full);
}

}  // namespace
