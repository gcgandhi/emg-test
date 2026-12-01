#!/usr/bin/env bash
# Build the EMG test suites in this directory as shared objects, one per .cpp file, named after the file.
#
# Usage: build-suites.sh <output-dir> <platform>        platform is Darwin or Linux, as in build-artifacts/
#
# A suite is compiled against the same headers as the deployment, and is not linked: it finds Svc::Emg in the
# running deployment when it is loaded, which is why the deployment exports its symbols.
set -euo pipefail

OUT="$1"
PLATFORM="$2"
HERE="$(cd "$(dirname "$0")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
FPRIME="$(cd "$ROOT/../fprime" && pwd)"
if [ "$PLATFORM" = "Darwin" ]; then
    BUILD="$ROOT/build-fprime-automatic-native"
    EXT=dylib
    LINK=(-dynamiclib -undefined dynamic_lookup)
else
    BUILD="${BUILD:-$ROOT/build-linux}"
    EXT=so
    LINK=(-shared)
fi
CXX="${CXX:-c++}"
mkdir -p "$OUT"

# The include directories are the ones the deployment's own build uses, so a suite sees the same generated headers
INCLUDES=(
    -I"$ROOT" -I"$BUILD" -I"$FPRIME" -I"$BUILD/F-Prime"
    -I"$BUILD/F-Prime/cmake/platform/unix/Platform/.."
    -I"$BUILD/F-Prime/.."
    -I"$BUILD/F-Prime/default/config/.."
    -I"$BUILD/F-Prime/Svc/Subtopologies/CdhCore/CdhCoreConfig/.."
    -I"$BUILD/F-Prime/Fpp/.."
    -I"$BUILD/F-Prime/Svc/Subtopologies/ComCcsds/ComCcsdsConfig/.."
    -I"$BUILD/F-Prime/Svc/Ccsds/Types/config/SdlsKeyConfig/.."
)
PLATFORM_FLAGS=()
if [ "$PLATFORM" = "Darwin" ]; then
    PLATFORM_FLAGS=(-arch arm64 -mmacosx-version-min=11.0)
fi

for src in "$HERE"/*.cpp; do
    name="$(basename "$src" .cpp)"
    "$CXX" -std=c++14 -fPIC -fno-exceptions -fno-rtti -Wall -Wextra -Werror -Wno-unused-parameter \
        "${PLATFORM_FLAGS[@]}" -DTGT_OS_TYPE_$(echo "$PLATFORM" | tr a-z A-Z) \
        "${INCLUDES[@]}" "${LINK[@]}" -o "$OUT/$name.$EXT" "$src"
    echo "built $OUT/$name.$EXT"
done
