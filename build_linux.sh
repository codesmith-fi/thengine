#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

BUILD_TYPE="Release"

usage() {
    cat <<EOF
Usage: $(basename "$0") [--DEBUG | --RELEASE | -DEBUG | -RELEASE]

Build thengine, animbox, sandbox, vectorbox, and tests for Linux.
Defaults to Release if no build type flag is provided.
EOF
}

while [[ $# -gt 0 ]]; do
    case "${1,,}" in
        --debug|-debug)
            BUILD_TYPE="Debug"
            shift
            ;;
        --release|-release)
            BUILD_TYPE="Release"
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            usage >&2
            exit 1
            ;;
    esac
done

BUILD_DIR="build-linux-${BUILD_TYPE,,}"
FETCH_SDL="${THENGINE_FETCH_SDL:-ON}"
GENERATOR_ARGS=()
if command -v ninja >/dev/null 2>&1; then
    GENERATOR_ARGS=(-G Ninja)
fi

echo "==> Configuring Linux (${BUILD_TYPE}, THENGINE_FETCH_SDL=${FETCH_SDL}) in ${BUILD_DIR}"
cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR" \
    "${GENERATOR_ARGS[@]}" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DTHENGINE_FETCH_SDL="$FETCH_SDL"

echo "==> Building Linux (${BUILD_TYPE})"
cmake --build "$BUILD_DIR" --parallel "$(nproc)"

echo ""
echo "Linux ${BUILD_TYPE} build complete:"
echo "  Engine:    ${BUILD_DIR}/engine/libthengine.a"
echo "  AnimBox:   ${BUILD_DIR}/animbox/animbox"
echo "  Sandbox:   ${BUILD_DIR}/sandbox/sandbox"
echo "  Vectorbox: ${BUILD_DIR}/vectorbox/vectorbox"
echo "  Linkotähti: ${BUILD_DIR}/linkotahti/linkotahti"
echo "  Öttiäiset: ${BUILD_DIR}/ottiaiset/ottiaiset"
