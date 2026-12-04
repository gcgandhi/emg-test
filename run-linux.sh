#!/usr/bin/env bash
# Build EmgTest and its suites for Linux in Docker, run the deployment there, and run the integration tests against
# it from the host. This is the check that the Linux .so loading path works.
#
# Usage: ./run-linux.sh [pytest args]
#        ./run-linux.sh --gui          start the GDS web interface instead of running the tests; Ctrl-C to stop
set -euo pipefail

GUI=0
if [ "${1:-}" = "--gui" ]; then
    GUI=1
    shift
fi
HERE="$(cd "$(dirname "$0")" && pwd)"
FPRIME="$(cd "$HERE/../fprime" && pwd)"
VENV="${VENV:-$HOME/.venv_fprime}"
# DOCKER_PLATFORM=linux/amd64 builds and runs the x86_64 image under emulation on an Apple Silicon Mac. Use a separate
# copy of the project for it (see README.md), since the build directories are named for the OS and not the CPU.
DOCKER_PLATFORM="${DOCKER_PLATFORM:-}"
PLATFORM_ARGS=()
if [ -n "$DOCKER_PLATFORM" ]; then
    PLATFORM_ARGS=(--platform "$DOCKER_PLATFORM")
fi
IMAGE="${IMAGE:-emg-test:linux}"
CONTAINER=emg-app
DICT=build-artifacts/Linux/EmgTest/dict/EmgTestTopologyDictionary.json

# Docker Desktop's CLI and socket: Rancher Desktop's docker comes first on PATH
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
        local ours="fprime_gds.*$DICT"
        pkill -f "$ours" 2>/dev/null || true
        for _ in 1 2 3; do
            pgrep -f "$ours" >/dev/null || break
            sleep 1
        done
        pkill -KILL -f "$ours" 2>/dev/null || true
    fi
}
trap cleanup EXIT

if ! "$DOCKER" image inspect "$IMAGE" >/dev/null 2>&1 || ! cmp -s "$FPRIME/requirements.txt" "$HERE/docker/requirements.txt"; then
    echo "== Building image $IMAGE"
    cp "$FPRIME/requirements.txt" "$HERE/docker/requirements.txt"
    "$DOCKER" build -q ${PLATFORM_ARGS[@]+"${PLATFORM_ARGS[@]}"} -t "$IMAGE" "$HERE/docker" >/dev/null
fi

echo "== Building EmgTest for Linux (build-linux/)"
"$DOCKER" run --rm ${PLATFORM_ARGS[@]+"${PLATFORM_ARGS[@]}"} "${MOUNTS[@]}" "$IMAGE" bash -c '
    if [ ! -d build-linux ]; then fprime-util generate --build-cache build-linux >/tmp/gen.log 2>&1 || { tail -30 /tmp/gen.log; exit 1; }; fi
    fprime-util build --build-cache build-linux -j"$(nproc)" >/tmp/build.log 2>&1 || { grep -E " error:|FAILED" -A4 /tmp/build.log | head -40; exit 1; }
    BUILD=/work/emg-test/build-linux ./EmgTest/suites/build-suites.sh /work/emg-test/suite-build/Linux Linux
    cp EmgTest/test/int/test_control_file.txt suite-build/Linux/test_control_file.txt'

echo "== Starting GDS on the host"
# shellcheck disable=SC1091
source "$VENV/bin/activate"
cd "$HERE"
if [ "$GUI" -eq 1 ]; then GDS_GUI=html; else GDS_GUI=none; fi
fprime-gds -n -g "$GDS_GUI" --dictionary "$DICT" --logs logs >/tmp/emg-gds-linux.log 2>&1 &
GDS_PID=$!
sleep 4

# F Prime's TcpClient takes a numeric address, not a hostname
HOST_IP="$("$DOCKER" run --rm ${PLATFORM_ARGS[@]+"${PLATFORM_ARGS[@]}"} "$IMAGE" getent ahostsv4 host.docker.internal | awk 'NR==1{print $1}')"

mkdir -p "$HERE/run-logs"
echo "== Starting EmgTest on Linux, connecting to $HOST_IP:50000"
"$DOCKER" container rm --force "$CONTAINER" >/dev/null 2>&1 || true
"$DOCKER" run -d --name "$CONTAINER" ${PLATFORM_ARGS[@]+"${PLATFORM_ARGS[@]}"} "${MOUNTS[@]}" "$IMAGE" \
    /work/emg-test/build-artifacts/Linux/EmgTest/bin/EmgTest -a "$HOST_IP" -p 50000 \
    -f /work/emg-test/suite-build/Linux/test_control_file.txt -s /work/emg-test/suite-build/Linux \
    -l /work/emg-test/run-logs/Linux >/dev/null
sleep 6
"$DOCKER" logs "$CONTAINER" 2>&1 | grep -q "Connected to" || { echo "EmgTest did not connect:" >&2; "$DOCKER" logs "$CONTAINER" >&2; exit 1; }
"$DOCKER" exec "$CONTAINER" bash -c 'file /work/emg-test/suite-build/Linux/demoSuite.so | cut -d: -f2; uname -m'

if [ "$GUI" -eq 1 ]; then
    echo "== GDS web interface: http://127.0.0.1:5000  (Ctrl-C to stop)"
    trap 'exit 0' INT TERM
    while "$DOCKER" ps -q --filter "name=^${CONTAINER}$" | grep -q .; do sleep 2; done
    echo "EmgTest exited:" >&2
    "$DOCKER" logs --tail 20 "$CONTAINER" >&2
    exit 1
fi

echo "== Running integration tests"
export EMG_LOG_DIR="$HERE/run-logs/Linux"
python -m pytest EmgTest/test/int -p no:cacheprovider --dictionary "$DICT" \
    --deployment-config EmgTest/test/int/int_config.json -q "$@"
