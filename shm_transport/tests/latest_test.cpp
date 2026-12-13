#include "shm_transport/latest.hpp"

#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>

#include "shm_transport_testing/child_process.hpp"
#include "shm_transport_testing/deadline.hpp"
#include "shm_transport_testing/pattern.hpp"
#include "shm_transport_testing/scribble.hpp"
#include "shm_transport_testing/shared_object.hpp"

namespace {

using namespace shm_transport;
using namespace shm_transport_testing;

static_assert(Shareable<Pattern>);
static_assert(!Shareable<std::string>);
static_assert(!Shareable<int*>);

class LatestTest : public ::testing::Test {
 protected:
  Latest<int> channel;
  Latest<int>::Writer writer{channel};
  Latest<int>::Reader reader{channel};
  int out = -1;
};

TEST_F(LatestTest, ReadBeforeAnyWriteIsUnsetAndLeavesOutputUntouched) {
  EXPECT_EQ(reader.read(out), ReadStatus::Unset);
  EXPECT_EQ(reader.read(out), ReadStatus::Unset);
  EXPECT_EQ(out, -1);
}

TEST_F(LatestTest, FirstReadAfterWriteIsFresh) {
  ASSERT_EQ(writer.write(42), WriteStatus::Ok);
  EXPECT_EQ(reader.read(out), ReadStatus::Fresh);
  EXPECT_EQ(out, 42);
}

TEST_F(LatestTest, ReadingAgainIsStaleAndReturnsTheSameValue) {
  ASSERT_EQ(writer.write(42), WriteStatus::Ok);
  ASSERT_EQ(reader.read(out), ReadStatus::Fresh);
  for (int i = 0; i < 5; ++i) {
    out = -1;
    EXPECT_EQ(reader.read(out), ReadStatus::Stale);
    EXPECT_EQ(out, 42);
  }
}

TEST_F(LatestTest, ReaderGetsOnlyTheNewestValue) {
  for (int i = 1; i <= 10; ++i) ASSERT_EQ(writer.write(i), WriteStatus::Ok);
  EXPECT_EQ(reader.read(out), ReadStatus::Fresh);
  EXPECT_EQ(out, 10);
  EXPECT_EQ(reader.read(out), ReadStatus::Stale);
}

TEST_F(LatestTest, RewritingAnEqualValueIsFresh) {
  ASSERT_EQ(writer.write(42), WriteStatus::Ok);
  ASSERT_EQ(reader.read(out), ReadStatus::Fresh);
  ASSERT_EQ(writer.write(42), WriteStatus::Ok);
  EXPECT_EQ(reader.read(out), ReadStatus::Fresh);
}

TEST_F(LatestTest, CorruptedChannelFaultsTheReaderPermanently) {
  ASSERT_EQ(writer.write(42), WriteStatus::Ok);
  scribble(channel);
  EXPECT_EQ(reader.read(out), ReadStatus::Fault);
  EXPECT_EQ(reader.read(out), ReadStatus::Fault);
  EXPECT_EQ(out, -1);
}

TEST_F(LatestTest, CorruptedChannelFaultsTheWriterPermanently) {
  scribble(channel);
  EXPECT_EQ(writer.write(1), WriteStatus::Fault);
  EXPECT_EQ(writer.write(2), WriteStatus::Fault);
}

TEST_F(LatestTest, SecondWriterFaultsWhenHandedTheSlotItAlreadyOwns) {
  ASSERT_EQ(writer.write(1), WriteStatus::Ok);
  Latest<int>::Writer intruder{channel};
  EXPECT_EQ(intruder.write(2), WriteStatus::Fault);
}

// Reads while a peer writes sequences 1, 2, 3... and checks that values are whole and never go
// back.
void expect_consistent_reads(Latest<Pattern>::Reader& reader) {
  constexpr int kFreshReads = 10'000;
  const Deadline deadline;
  std::uint64_t last = 0;
  int fresh = 0;
  while (fresh < kFreshReads && !deadline.expired()) {
    Pattern out;
    const ReadStatus status = reader.read(out);
    if (status == ReadStatus::Unset) {
      ASSERT_EQ(last, 0u);
      continue;
    }
    ASSERT_TRUE(out.intact());
    if (status == ReadStatus::Fresh) {
      ASSERT_GT(out.sequence(), last);
      last = out.sequence();
      ++fresh;
    } else {
      ASSERT_EQ(status, ReadStatus::Stale);
      ASSERT_EQ(out.sequence(), last);
    }
  }
  EXPECT_EQ(fresh, kFreshReads) << "timed out";
}

TEST(LatestConcurrencyTest, ValuesAreNeverTornBetweenThreads) {
  Latest<Pattern> channel;
  std::atomic<bool> write_failed = false;
  std::jthread peer([&](const std::stop_token& stop) {
    Latest<Pattern>::Writer writer{channel};
    for (std::uint64_t i = 1; !stop.stop_requested(); ++i) {
      if (writer.write(Pattern::make(i)) != WriteStatus::Ok) write_failed = true;
    }
  });
  Latest<Pattern>::Reader reader{channel};
  expect_consistent_reads(reader);
  peer.request_stop();
  peer.join();
  EXPECT_FALSE(write_failed);
}

TEST(LatestProcessTest, ReaderSurvivesWriterKilledWhileWriting) {
  SharedObject<Latest<Pattern>> channel;
  ChildProcess peer([&] {
    Latest<Pattern>::Writer writer{*channel};
    for (std::uint64_t i = 1;; ++i) (void)writer.write(Pattern::make(i));
  });
  Latest<Pattern>::Reader reader{*channel};
  ASSERT_NO_FATAL_FAILURE(expect_consistent_reads(reader));
  peer.kill();

  Pattern out;
  ASSERT_NE(reader.read(out), ReadStatus::Fault);  // Fresh if a last value was pending.
  EXPECT_EQ(reader.read(out), ReadStatus::Stale);
  EXPECT_TRUE(out.intact());
}

TEST(LatestProcessTest, WriterSurvivesReaderKilledWhileReading) {
  SharedObject<Latest<Pattern>> channel;
  SharedObject<std::atomic<int>> reads;
  ChildProcess peer([&] {
    Latest<Pattern>::Reader reader{*channel};
    for (Pattern out;; ++*reads) (void)reader.read(out);
  });
  Latest<Pattern>::Writer writer{*channel};
  const Deadline deadline;
  std::uint64_t i = 0;
  while (*reads < 1'000 && !deadline.expired()) {
    ASSERT_EQ(writer.write(Pattern::make(++i)), WriteStatus::Ok);
  }
  ASSERT_GE(*reads, 1'000) << "timed out";
  peer.kill();

  for (int n = 0; n < 1'000; ++n) ASSERT_EQ(writer.write(Pattern::make(++i)), WriteStatus::Ok);
}

}  // namespace
