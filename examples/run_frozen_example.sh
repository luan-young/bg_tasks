#!/usr/bin/env bash
# Runs the example and freezes both tasks with SIGSTOP while the job runs, to show that a stopped
# task does not delay the job's cycle. The tasks resume after the job ends, and the recorder then
# records the parts that waited in the queue.
#
#   examples/run_frozen_example.sh [program directory] [reference file] [output file]
set -u
source "$(dirname "$0")/launch.sh"
launch sensor_statistics "${1:-}" "${2:-}" "${3:-}" 1
