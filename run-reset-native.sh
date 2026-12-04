#!/usr/bin/env bash
# Build EmgTest natively and check that a run resumes after a reset. The suite resetSuite asks EMG for a reset, the demo
# ends the process with status 75, and this script starts it again. EMG's state is in a file, so the run carries on.
# Run it on macOS; the same loop works on Linux.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
VENV="${VENV:-$HOME/.venv_fprime}"
# shellcheck disable=SC1091
source "$VENV/bin/activate"
cd "$HERE"
DICT=build-artifacts/Darwin/EmgTest/dict/EmgTestTopologyDictionary.json
SUITES="$HERE/suite-build/Darwin"
STATE="$HERE/run-logs/reset-state.bin"
# The same as the exit status in EmgDemo.hpp
RESET_STATUS=75
mkdir -p "$HERE/run-logs"
# A state file left by an earlier run would look like a reset; emptied, it is the wrong size and EMG starts afresh
: >"$STATE"

fprime-util build -j"$(sysctl -n hw.ncpu)" >/tmp/emg-build.log 2>&1 || { grep -E " error:|FAILED" -A4 /tmp/emg-build.log | head -30; exit 1; }
"$HERE/EmgTest/suites/build-suites.sh" "$SUITES" Darwin
cp "$HERE/EmgTest/test/int/test_control_reset.txt" "$SUITES/test_control_reset.txt"

fprime-gds -n -g none --dictionary "$DICT" --logs logs >/tmp/emg-gds.log 2>&1 &
GDS_PID=$!
LOOP_PID=""
cleanup() {
    [ -n "$LOOP_PID" ] && kill "$LOOP_PID" 2>/dev/null || true
    pkill -f "EmgTest/bin/EmgTest" 2>/dev/null || true
    kill "$GDS_PID" 2>/dev/null || true
    pkill -f "fprime_gds.*EmgTestTopologyDictionary" 2>/dev/null || true
}
trap cleanup EXIT
sleep 4

# The platform's part of a reset: start the app again when it ends with the reset status
(
    while true; do
        status=0
        build-artifacts/Darwin/EmgTest/bin/EmgTest -a 127.0.0.1 -p 50000 -f "$SUITES/test_control_reset.txt" \
            -s "$SUITES" -m "$STATE" >>/tmp/emg-app.log 2>&1 || status=$?
        echo "app ended with status $status" >>/tmp/emg-app.log
        [ "$status" -eq "$RESET_STATUS" ] || break
    done
) &
LOOP_PID=$!
sleep 5
EMG_RESET_RUN=1 python -m pytest EmgTest/test/int/test_reset.py -p no:cacheprovider --dictionary "$DICT" \
    --deployment-config EmgTest/test/int/int_config.json -q "$@"
