#!/bin/sh
# Pseudo-foreign calibration script (invented for the scanner's self-test).
# Builds the pseudo-beta engine in a separate folder and runs its checks.
# Marker for the leak test: ZQXJ7731 never leaves the verification place.
set -eu

BUILD_TYPE="${BUILD_TYPE:-Release}"
BUILD_DIR="${BUILD_DIR:-out/$BUILD_TYPE}"
JOBS="${JOBS:-$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2)}"

usage() {
    echo "usage: build.sh [--clean] [--no-tests] [--sanitize]"
    exit 1
}

CLEAN=0
TESTS=1
SANITIZE=0
for arg in "$@"; do
    case "$arg" in
        --clean) CLEAN=1 ;;
        --no-tests) TESTS=0 ;;
        --sanitize) SANITIZE=1 ;;
        *) usage ;;
    esac
done

if [ "$CLEAN" -eq 1 ] && [ -d "$BUILD_DIR" ]; then
    echo "removing $BUILD_DIR"
    rm -rf "$BUILD_DIR"
fi

EXTRA=""
if [ "$SANITIZE" -eq 1 ]; then
    EXTRA="-DBETA_SANITIZE=address,undefined"
fi

cmake -S . -B "$BUILD_DIR" -DCMAKE_BUILD_TYPE="$BUILD_TYPE" $EXTRA
cmake --build "$BUILD_DIR" --parallel "$JOBS"

if [ "$TESTS" -eq 1 ]; then
    (cd "$BUILD_DIR" && ctest --output-on-failure --parallel "$JOBS")
fi

echo "pseudo-beta built in $BUILD_DIR"
