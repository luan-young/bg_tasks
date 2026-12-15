# Sourced by the run_*.sh launchers, not run on its own.
#
# launch <sensor program> [program directory] [reference file] [output file] [freeze after]
#
# Starts the sensor task, the parts recorder and the job, and waits for all of them. The result is
# 0 if all three succeeded. With "freeze after" (seconds), both tasks are stopped with SIGSTOP that
# long after the start, and continued when the job has ended.
launch() {
  local here sensor programs reference output freeze
  here=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
  sensor=$1
  programs=${2:-$here/../build/release/examples}
  reference=${3:-$here/data/parts_reference.csv}
  output=${4:-$programs/parts_recorded.csv}
  freeze=${5:-}

  # A program started with & reads from /dev/null unless given the launcher's input.
  "$programs/$sensor" <&0 &
  local statistics=$!
  "$programs/parts_recorder" "$reference" "$output" &
  local recorder=$!

  local result
  if [ -z "$freeze" ]; then
    "$programs/robot_job" "$reference"
    result=$?
  else
    "$programs/robot_job" "$reference" &
    local job=$!
    sleep "$freeze"
    kill -STOP "$statistics" "$recorder" 2>/dev/null
    echo "tasks frozen:     $sensor and parts_recorder, $freeze s after the start"
    wait "$job"
    result=$?
    kill -CONT "$statistics" "$recorder" 2>/dev/null
  fi

  # The tasks stop by themselves when the job ends. SIGTERM is for one that never reached the job,
  # for example because the job could not start, and SIGKILL for one that hangs.
  kill "$statistics" "$recorder" 2>/dev/null
  for _ in {1..20}; do
    kill -0 "$statistics" 2>/dev/null || kill -0 "$recorder" 2>/dev/null || break
    sleep 0.1
  done
  kill -KILL "$statistics" "$recorder" 2>/dev/null

  wait "$statistics" || result=1
  wait "$recorder" || result=1
  [ "$result" -eq 0 ] && echo "recorded parts:   $output"
  return "$result"
}
