#!/usr/bin/env bash
# Builds Linkotähti (default) or Öttiäiset for the browser (WebGPU).
# Needs an activated Emscripten SDK (source <emsdk>/emsdk_env.sh).
# SDL_GPU's WebGPU backend is new in SDL 3.6.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
command -v emcmake >/dev/null || { echo "emcmake not found: source emsdk_env.sh first" >&2; exit 1; }

target="${1:-linkotahti}"
case "$target" in
    linkotahti) linkotahti=ON; ottiaiset=OFF ;;
    ottiaiset) linkotahti=OFF; ottiaiset=ON ;;
    *) echo "Usage: $0 [linkotahti|ottiaiset]" >&2; exit 1 ;;
esac

emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DTHENGINE_BUILD_TESTS=OFF -DTHENGINE_BUILD_TOOLS=OFF \
    -DBUILD_SANDBOX=OFF -DBUILD_VECTORBOX=OFF -DBUILD_ANIMBOX=OFF \
    -DBUILD_OTTIAISET="$ottiaiset" -DBUILD_LINKOTAHTI="$linkotahti"
cmake --build build-web --target "$target"

echo
echo "Done. Try it:  python3 -m http.server -d build-web/$target 8000"
echo "then open http://localhost:8000/$target.html"
