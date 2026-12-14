/// @file
/// Background task: passes each part that the job reports to a PartsRecorder.
///
/// Usage: `parts_recorder <reference file> <output file>`
#include <chrono>
#include <cstddef>
#include <iostream>
#include <stdexcept>
#include <string>

#include "bg_task/context.hpp"
#include "bg_task/run.hpp"
#include "bg_task/task.hpp"
#include "robot_channels.hpp"
#include "robot_work/parts_recorder.hpp"
#include "robot_work/reference_file.hpp"

namespace {

class PartsRecorderTask : public bg_task::Task {
 public:
  PartsRecorderTask(bg_task::Context& context, const char* reference, const char* output)
      : parts_{context.open(robot::kParts)}, recorder_{robot::read_reference(reference), output} {}

  void update() override {
    robot::Part part{};
    // At most one full queue per update, so that it always returns.
    for (std::size_t i = 0; i < robot::kPartsCapacity; ++i) {
      const auto status = parts_.pop(part);
      if (status == shm_transport::PopStatus::Empty) return;
      if (status == shm_transport::PopStatus::Fault) {
        throw std::runtime_error("the parts channel is corrupt");
      }
      recorder_.record(part);
    }
  }

  void stop() override {
    update();  // Whatever the job reported last.
    if (parts_.dropped() > 0) {
      throw std::runtime_error(std::to_string(parts_.dropped()) + " parts were not recorded");
    }
  }

 private:
  robot::PartsChannel::Consumer parts_;
  robot::PartsRecorder recorder_;
};

}  // namespace

int main(int argc, char** argv) {
  if (argc != 3) {
    std::cerr << "usage: parts_recorder <reference file> <output file>\n";
    return 2;
  }
  return bg_task::run<PartsRecorderTask>(
      {.period = std::chrono::milliseconds{10}, .health = robot::kRecorderHealth}, argv[1],
      argv[2]);
}
