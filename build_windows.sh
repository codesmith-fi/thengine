#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

BUILD_TYPE="Release"

usage() {
    cat <<EOF
Usage: $(basename "$0") [--DEBUG | --RELEASE | -DEBUG | -RELEASE]

Cross-compile thengine, sandbox, and vectorbox for Windows (x86_64 MinGW-w64).
Defaults to Release if no build type flag is provided.

Environment variables:
  MINGW_SDL_PREFIX   Path to MinGW SDL3 + SDL3_image prefix (containing lib/cmake/SDL3)
                     (falls back to CMAKE_PREFIX_PATH or standard MinGW paths)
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

if ! command -v x86_64-w64-mingw32-g++ >/dev/null 2>&1; then
    echo "Error: x86_64-w64-mingw32-g++ not found." >&2
    echo "Install MinGW-w64 (e.g. sudo apt install mingw-w64 g++-mingw-w64-x86-64)." >&2
    exit 1
fi

# Auto-detect MinGW SDL3 prefix if not explicitly provided
SDL_PREFIX="${MINGW_SDL_PREFIX:-}"
if [[ -z "$SDL_PREFIX" && -n "${CMAKE_PREFIX_PATH:-}" ]]; then
    SDL_PREFIX="$CMAKE_PREFIX_PATH"
fi
if [[ -z "$SDL_PREFIX" ]]; then
    for candidate in \
        "/usr/x86_64-w64-mingw32" \
        "/usr/local/x86_64-w64-mingw32" \
        "/opt/mingw-sdl3" \
        "${HOME}/.local/mingw-sdl3" \
        "${HOME}/mingw-sdl3"; do
        if [[ -f "${candidate}/lib/cmake/SDL3/SDL3Config.cmake" ]]; then
            SDL_PREFIX="$candidate"
            break
        fi
    done
fi

BUILD_DIR="build-windows-${BUILD_TYPE,,}"
GENERATOR_ARGS=()
if command -v ninja >/dev/null 2>&1; then
    GENERATOR_ARGS=(-G Ninja)
fi

PREFIX_ARGS=()
if [[ -n "$SDL_PREFIX" ]]; then
    PREFIX_ARGS=(-DMINGW_SDL_PREFIX="$SDL_PREFIX" -DCMAKE_PREFIX_PATH="$SDL_PREFIX")
fi

echo "==> Configuring Windows MinGW (${BUILD_TYPE}) in ${BUILD_DIR}"
if ! cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR" \
    "${GENERATOR_ARGS[@]}" \
    -DCMAKE_TOOLCHAIN_FILE="$SCRIPT_DIR/cmake/mingw-w64-x86_64.cmake" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DTHENGINE_PREFER_SDL_STATIC=ON \
    -DCMAKE_EXE_LINKER_FLAGS="-static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic" \
    "${PREFIX_ARGS[@]}"; then
    echo "" >&2
    echo "CMake configure failed. Make sure MinGW-w64 builds of SDL3 and SDL3_image are installed," >&2
    echo "and pass their prefix via MINGW_SDL_PREFIX, e.g.:" >&2
    echo "  MINGW_SDL_PREFIX=/path/to/mingw-sdl3 ./build_windows.sh" >&2
    exit 1
fi

echo "==> Building Windows MinGW (${BUILD_TYPE})"
cmake --build "$BUILD_DIR" --parallel "$(nproc)"

# Copy shared SDL3 DLLs next to executables if present in the prefix
if [[ -n "$SDL_PREFIX" && -d "${SDL_PREFIX}/bin" ]]; then
    for dll in SDL3.dll SDL3_image.dll; do
        if [[ -f "${SDL_PREFIX}/bin/${dll}" ]]; then
            cp -u "${SDL_PREFIX}/bin/${dll}" "${BUILD_DIR}/sandbox/" 2>/dev/null || true
            cp -u "${SDL_PREFIX}/bin/${dll}" "${BUILD_DIR}/vectorbox/" 2>/dev/null || true
        fi
    done
fi

echo ""
echo "Windows ${BUILD_TYPE} build complete:"
echo "  Engine:    ${BUILD_DIR}/engine/libthengine.a"
echo "  Sandbox:   ${BUILD_DIR}/sandbox/sandbox.exe"
echo "  Vectorbox: ${BUILD_DIR}/vectorbox/vectorbox.exe"
