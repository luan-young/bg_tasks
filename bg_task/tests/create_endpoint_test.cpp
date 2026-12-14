// Does one call give the job a working endpoint of a new channel? The test also plays the task,
// with the same calls that Context::open makes.
#include "bg_task/create_endpoint.hpp"

#include <gtest/gtest.h>

#include <optional>

#include "shm_transport/shared_memory.hpp"
#include "task_test.hpp"

namespace {

using namespace shm_transport;
using namespace test_channels;

using CreateEndpointTest = TaskTest;

TEST_F(CreateEndpointTest, JobGivesDataToTheTask) {
  auto numbers = bg_task::create_endpoint<Numbers::Producer>(channels.numbers());
  auto memory = SharedMemory<Numbers>::open(channels.numbers().name);
  ASSERT_TRUE(memory.has_value()) << "the channel must exist";
  Numbers::Consumer task{**memory};

  ASSERT_EQ(numbers.push(2.5), PushStatus::Ok);
  double number = 0;
  EXPECT_EQ(task.pop(number), PopStatus::Ok);
  EXPECT_EQ(number, 2.5);
}

TEST_F(CreateEndpointTest, JobReceivesDataFromTheTask) {
  auto sums = bg_task::create_endpoint<Sums::Reader>(channels.sums());
  auto memory = SharedMemory<Sums>::open(channels.sums().name);
  ASSERT_TRUE(memory.has_value()) << "the channel must exist";
  Sums::Writer task{**memory};

  ASSERT_EQ(task.write({.total = 7.5, .count = 3}), WriteStatus::Ok);
  Sum sum{};
  EXPECT_EQ(sums.read(sum), ReadStatus::Fresh);
  EXPECT_EQ(sum.count, 3);
}

// The task notices this and stops.
TEST_F(CreateEndpointTest, DestroyingTheEndpointReleasesTheChannel) {
  std::optional<SharedMemory<Numbers>> memory;
  {
    [[maybe_unused]] const auto numbers =
        bg_task::create_endpoint<Numbers::Producer>(channels.numbers());
    memory.emplace(SharedMemory<Numbers>::open(channels.numbers().name).value());
    EXPECT_TRUE(memory->creator_is_alive());
  }
  EXPECT_FALSE(memory->creator_is_alive());
}

}  // namespace
