#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"

BUILD_TYPE="Release"

usage() {
    cat <<EOF
Usage: $(basename "$0") [--DEBUG | --RELEASE | -DEBUG | -RELEASE]

Cross-compile thengine, animbox, sandbox, and vectorbox for Windows (x86_64 MinGW-w64).
Defaults to Release if no build type flag is provided.

Environment variables:
  THENGINE_FETCH_SDL  ON (default) to fetch and build SDL3 + SDL3_image via FetchContent,
                      or OFF to use a prebuilt MinGW SDL3 prefix.
  MINGW_SDL_PREFIX    Path to prebuilt MinGW SDL3 + SDL3_image prefix (used when THENGINE_FETCH_SDL=OFF)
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

FETCH_SDL="${THENGINE_FETCH_SDL:-ON}"

# Auto-detect MinGW SDL3 prefix when using prebuilt SDL (THENGINE_FETCH_SDL=OFF)
SDL_PREFIX="${MINGW_SDL_PREFIX:-}"
if [[ "${FETCH_SDL^^}" == "OFF" || "${FETCH_SDL}" == "0" ]]; then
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

# Release cross-builds need a host-native thengine_asset_packer to build *.pak files.
PACKER_ARGS=()
if [[ "${BUILD_TYPE}" != "Debug" ]]; then
    HOST_PACKER="${THENGINE_ASSET_PACKER_EXECUTABLE:-}"
    if [[ -z "$HOST_PACKER" ]]; then
        for candidate in \
            "${SCRIPT_DIR}/build-linux-release/tools/asset_packer/thengine_asset_packer" \
            "${SCRIPT_DIR}/build-linux-debug/tools/asset_packer/thengine_asset_packer"; do
            if [[ -x "$candidate" ]]; then
                HOST_PACKER="$candidate"
                break
            fi
        done
    fi
    if [[ -n "$HOST_PACKER" ]]; then
        PACKER_ARGS=(-DTHENGINE_ASSET_PACKER_EXECUTABLE="$HOST_PACKER")
    else
        echo "Note: host thengine_asset_packer not found; run ./build_linux.sh --release first or set THENGINE_ASSET_PACKER_EXECUTABLE." >&2
    fi
fi

echo "==> Configuring Windows MinGW (${BUILD_TYPE}, THENGINE_FETCH_SDL=${FETCH_SDL}) in ${BUILD_DIR}"
cmake -S "$SCRIPT_DIR" -B "$BUILD_DIR" \
    "${GENERATOR_ARGS[@]}" \
    -DCMAKE_TOOLCHAIN_FILE="$SCRIPT_DIR/cmake/mingw-w64-x86_64.cmake" \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DTHENGINE_FETCH_SDL="$FETCH_SDL" \
    -DTHENGINE_PREFER_SDL_STATIC=ON \
    -DCMAKE_EXE_LINKER_FLAGS="-static-libgcc -static-libstdc++ -Wl,-Bstatic -lwinpthread -Wl,-Bdynamic" \
    "${PREFIX_ARGS[@]}" \
    "${PACKER_ARGS[@]}"

echo "==> Building Windows MinGW (${BUILD_TYPE})"
cmake --build "$BUILD_DIR" --parallel "$(nproc)"

# Copy shared SDL3 DLLs next to executables if present in the prefix
if [[ -n "$SDL_PREFIX" && -d "${SDL_PREFIX}/bin" ]]; then
    for dll in SDL3.dll SDL3_image.dll; do
        if [[ -f "${SDL_PREFIX}/bin/${dll}" ]]; then
            cp -u "${SDL_PREFIX}/bin/${dll}" "${BUILD_DIR}/animbox/" 2>/dev/null || true
            cp -u "${SDL_PREFIX}/bin/${dll}" "${BUILD_DIR}/sandbox/" 2>/dev/null || true
            cp -u "${SDL_PREFIX}/bin/${dll}" "${BUILD_DIR}/vectorbox/" 2>/dev/null || true
            cp -u "${SDL_PREFIX}/bin/${dll}" "${BUILD_DIR}/linkotahti/" 2>/dev/null || true
            cp -u "${SDL_PREFIX}/bin/${dll}" "${BUILD_DIR}/ottiaiset/" 2>/dev/null || true
        fi
    done
fi

echo ""
echo "Windows ${BUILD_TYPE} build complete:"
echo "  Engine:    ${BUILD_DIR}/engine/libthengine.a"
echo "  AnimBox:   ${BUILD_DIR}/animbox/animbox.exe"
echo "  Sandbox:   ${BUILD_DIR}/sandbox/sandbox.exe"
echo "  Vectorbox: ${BUILD_DIR}/vectorbox/vectorbox.exe"
echo "  Linkotähti: ${BUILD_DIR}/linkotahti/linkotahti.exe"
echo "  Öttiäiset: ${BUILD_DIR}/ottiaiset/ottiaiset.exe"
