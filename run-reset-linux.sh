#!/usr/bin/env bash
# Build EmgTest for Linux in Docker and check that a run resumes after a reset, as run-reset-native.sh does on macOS.
# The demo ends the process with status 75 when EMG asks for a reset; a loop inside the container starts it again, and
# EMG's state is in a file under run-logs/, which is memory that survives the restart.
#
# Usage: ./run-reset-linux.sh [pytest args]      DOCKER_PLATFORM=linux/amd64 IMAGE=emg-test:linux-amd64 for x86_64
set -euo pipefail

HERE="$(cd "$(dirname "$0")" && pwd)"
FPRIME="$(cd "$HERE/../fprime" && pwd)"
VENV="${VENV:-$HOME/.venv_fprime}"
DOCKER_PLATFORM="${DOCKER_PLATFORM:-}"
PLATFORM_ARGS=()
if [ -n "$DOCKER_PLATFORM" ]; then
    PLATFORM_ARGS=(--platform "$DOCKER_PLATFORM")
fi
IMAGE="${IMAGE:-emg-test:linux}"
CONTAINER=emg-reset-app
DICT=build-artifacts/Linux/EmgTest/dict/EmgTestTopologyDictionary.json
# The same as the exit status in EmgDemo.hpp
RESET_STATUS=75

export DOCKER_HOST="unix://$HOME/.docker/run/docker.sock"
DOCKER=/Applications/Docker.app/Contents/Resources/bin/docker
"$DOCKER" info >/dev/null 2>&1 || { echo "Docker Desktop is not running; start it first" >&2; exit 1; }

MOUNTS=(-v "$FPRIME:/work/fprime" -v "$HERE:/work/emg-test")
GDS_PID=""
cleanup() {
    "$DOCKER" container rm --force "$CONTAINER" >/dev/null 2>&1 || true
    if [ -n "$GDS_PID" ]; then
        kill "$GDS_PID" 2>/dev/null || true
        wait "$GDS_PID" 2>/dev/null || true
        pkill -f "fprime_gds.*$DICT" 2>/dev/null || true
    fi
}
trap cleanup EXIT

if ! "$DOCKER" image inspect "$IMAGE" >/dev/null 2>&1; then
    echo "== Image $IMAGE is missing; run ./run-linux.sh once to build it" >&2
    exit 1
fi

echo "== Building EmgTest for Linux (build-linux/)"
"$DOCKER" run --rm ${PLATFORM_ARGS[@]+"${PLATFORM_ARGS[@]}"} "${MOUNTS[@]}" "$IMAGE" bash -c '
    if [ ! -d build-linux ]; then fprime-util generate --build-cache build-linux >/tmp/gen.log 2>&1 || { tail -30 /tmp/gen.log; exit 1; }; fi
    fprime-util build --build-cache build-linux -j"$(nproc)" >/tmp/build.log 2>&1 || { grep -E " error:|FAILED" -A4 /tmp/build.log | head -40; exit 1; }
    BUILD=/work/emg-test/build-linux ./EmgTest/suites/build-suites.sh /work/emg-test/suite-build/Linux Linux
    cp EmgTest/test/int/test_control_reset.txt suite-build/Linux/test_control_reset.txt'

mkdir -p "$HERE/run-logs"
# A state file left by an earlier run would look like a reset; emptied, it is the wrong size and EMG starts afresh
: >"$HERE/run-logs/reset-state-linux.bin"

echo "== Starting GDS on the host"
# shellcheck disable=SC1091
source "$VENV/bin/activate"
cd "$HERE"
fprime-gds -n -g none --dictionary "$DICT" --logs logs >/tmp/emg-gds-reset-linux.log 2>&1 &
GDS_PID=$!
sleep 4

HOST_IP="$("$DOCKER" run --rm ${PLATFORM_ARGS[@]+"${PLATFORM_ARGS[@]}"} "$IMAGE" getent ahostsv4 host.docker.internal | awk 'NR==1{print $1}')"

echo "== Starting EmgTest on Linux with a restart loop, connecting to $HOST_IP:50000"
"$DOCKER" container rm --force "$CONTAINER" >/dev/null 2>&1 || true
"$DOCKER" run -d --name "$CONTAINER" ${PLATFORM_ARGS[@]+"${PLATFORM_ARGS[@]}"} "${MOUNTS[@]}" "$IMAGE" bash -c "
    while true; do
        status=0
        /work/emg-test/build-artifacts/Linux/EmgTest/bin/EmgTest -a $HOST_IP -p 50000 \
            -f /work/emg-test/suite-build/Linux/test_control_reset.txt -s /work/emg-test/suite-build/Linux \
            -m /work/emg-test/run-logs/reset-state-linux.bin || status=\$?
        echo \"app ended with status \$status\"
        [ \"\$status\" -eq $RESET_STATUS ] || break
    done" >/dev/null
sleep 6
"$DOCKER" logs "$CONTAINER" 2>&1 | grep -q "Connected to" || { echo "EmgTest did not connect:" >&2; "$DOCKER" logs "$CONTAINER" >&2; exit 1; }

echo "== Running the reset test"
EMG_RESET_RUN=1 python -m pytest EmgTest/test/int/test_reset.py -p no:cacheprovider --dictionary "$DICT" \
    --deployment-config EmgTest/test/int/int_config.json -q "$@"
echo "== Container log"
"$DOCKER" logs "$CONTAINER" 2>&1 | grep "app ended"
