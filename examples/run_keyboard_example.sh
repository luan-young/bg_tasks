#!/usr/bin/env bash
# Runs the example with keyboard_sensor in place of sensor_statistics: i and d raise and lower the
# temperature, q ends the task.
#
#   examples/run_keyboard_example.sh [program directory] [reference file] [output file]
set -u
source "$(dirname "$0")/launch.sh"
launch keyboard_sensor "$@"
