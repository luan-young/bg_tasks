// Do the job and the task exchange data through the channels?
#include <gtest/gtest.h>
#include <signal.h>

#include <optional>

#include "shm_transport_testing/deadline.hpp"
#include "task_test.hpp"

namespace {

using namespace shm_transport;
using namespace test_channels;
using shm_transport_testing::eventually;

using DataExchangeTest = TaskTest;

TEST_F(DataExchangeTest, TaskReceivesNumbersAndReturnsTheirSum) {
  auto task = start_task("SumTask");  // Before the channels exist, so it has to wait for them.
  const auto numbers_memory = bg_task::create_channel(channels.numbers());
  const auto sums_memory = bg_task::create_channel(channels.sums());
  Numbers::Producer numbers{*numbers_memory};
  Sums::Reader sums{*sums_memory};

  ASSERT_EQ(numbers.push(1.5), PushStatus::Ok);
  ASSERT_EQ(numbers.push(2.0), PushStatus::Ok);
  ASSERT_EQ(numbers.push(4.0), PushStatus::Ok);

  Sum sum{};
  EXPECT_TRUE(eventually([&] { return sums.read(sum) == ReadStatus::Fresh && sum.count == 3; }));
  EXPECT_DOUBLE_EQ(sum.total, 7.5);
}

TEST_F(DataExchangeTest, JobCanStillUseItsChannelsAfterTheTaskIsKilled) {
  const auto numbers_memory = bg_task::create_channel(channels.numbers());
  const auto sums_memory = bg_task::create_channel(channels.sums());
  Numbers::Producer numbers{*numbers_memory};
  Sums::Reader sums{*sums_memory};
  auto task = start_task("SumTask");
  Sum sum{};
  ASSERT_TRUE(eventually([&] { return sums.read(sum) == ReadStatus::Fresh; }));

  task.send(SIGKILL);
  ASSERT_EQ(task.exit_code(), std::nullopt);

  // Nobody empties the queue any more: it fills up, then refuses without blocking.
  for (int i = 0; i < 16; ++i) EXPECT_EQ(numbers.push(1.0), PushStatus::Ok);
  EXPECT_EQ(numbers.push(1.0), PushStatus::Full);
  // The last sum stays readable.
  EXPECT_NE(sums.read(sum), ReadStatus::Fault);
  EXPECT_EQ(sums.read(sum), ReadStatus::Stale);
}

}  // namespace
