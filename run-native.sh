#!/usr/bin/env bash
# Build EmgTest and its suites natively, start it with GDS, and run the integration tests. For a quick check on
# macOS; run-linux.sh is the one to trust for Linux.
set -euo pipefail
HERE="$(cd "$(dirname "$0")" && pwd)"
VENV="${VENV:-$HOME/.venv_fprime}"
# shellcheck disable=SC1091
source "$VENV/bin/activate"
cd "$HERE"
DICT=build-artifacts/Darwin/EmgTest/dict/EmgTestTopologyDictionary.json
SUITES="$HERE/suite-build/Darwin"
# The app writes EMG run logs here, and the log test reads them
export EMG_LOG_DIR="$HERE/run-logs/Darwin"
# EMG makes the last directory of its log path, not the ones above it
mkdir -p "$HERE/run-logs"

fprime-util build -j"$(sysctl -n hw.ncpu)" >/tmp/emg-build.log 2>&1 || { grep -E " error:|FAILED" -A4 /tmp/emg-build.log | head -30; exit 1; }
"$HERE/EmgTest/suites/build-suites.sh" "$SUITES" Darwin
cp "$HERE/EmgTest/test/int/test_control_file.txt" "$SUITES/test_control_file.txt"

fprime-gds -n -g none --dictionary "$DICT" --logs logs >/tmp/emg-gds.log 2>&1 &
GDS_PID=$!
cleanup() {
    [ -n "${APP_PID:-}" ] && kill "$APP_PID" 2>/dev/null || true
    kill "$GDS_PID" 2>/dev/null || true
    pkill -f "fprime_gds.*EmgTestTopologyDictionary" 2>/dev/null || true
}
trap cleanup EXIT
sleep 4
build-artifacts/Darwin/EmgTest/bin/EmgTest -a 127.0.0.1 -p 50000 -f "$SUITES/test_control_file.txt" -s "$SUITES" -l "$EMG_LOG_DIR" >/tmp/emg-app.log 2>&1 &
APP_PID=$!
sleep 5
python -m pytest EmgTest/test/int -p no:cacheprovider --dictionary "$DICT" \
    --deployment-config EmgTest/test/int/int_config.json -q "$@"
