#!/usr/bin/env bash
# The launcher: starts the tasks and the job, and waits for all of them.
#
#   examples/run_example.sh [program directory] [reference file] [output file]
#
# SENSOR=keyboard_sensor runs the keyboard-controlled sensor in place of sensor_statistics.
set -u
here=$(cd "$(dirname "$0")" && pwd)
programs=${1:-$here/../build/release/examples}
reference=${2:-$here/data/parts_reference.csv}
output=${3:-$programs/parts_recorded.csv}
sensor=${SENSOR:-sensor_statistics}

# A program started with & reads from /dev/null unless given the launcher's input.
"$programs/$sensor" <&0 &
statistics=$!
"$programs/parts_recorder" "$reference" "$output" &
recorder=$!

"$programs/robot_job" "$reference"
result=$?

# The tasks stop by themselves when the job ends. SIGTERM is for one that never reached the job, for
# example because the job could not start, and SIGKILL for one that hangs.
kill "$statistics" "$recorder" 2>/dev/null
for _ in {1..20}; do
  kill -0 "$statistics" 2>/dev/null || kill -0 "$recorder" 2>/dev/null || break
  sleep 0.1
done
kill -KILL "$statistics" "$recorder" 2>/dev/null

wait "$statistics" || result=1
wait "$recorder" || result=1
[ "$result" -eq 0 ] && echo "recorded parts:   $output"
exit "$result"
