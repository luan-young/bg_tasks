#!/usr/bin/env bash
# Runs the example: sensor_statistics, parts_recorder and the job.
#
#   examples/run_example.sh [program directory] [reference file] [output file]
set -u
source "$(dirname "$0")/launch.sh"
launch sensor_statistics "$@"
