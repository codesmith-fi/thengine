#!/usr/bin/env bash
# Builds Linkotähti for the browser (WebGPU) into build-web/linkotahti/.
# Needs an activated Emscripten SDK (source <emsdk>/emsdk_env.sh).
# SDL_GPU's WebGPU backend is new in SDL 3.6, so this build alone uses the beta;
# native builds keep the engine's default SDL.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")"
command -v emcmake >/dev/null || { echo "emcmake not found: source emsdk_env.sh first" >&2; exit 1; }

emcmake cmake -S . -B build-web -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DTHENGINE_SDL3_TAG="${THENGINE_SDL3_TAG:-preview-3.5.2}" \
    -DTHENGINE_BUILD_TESTS=OFF -DTHENGINE_BUILD_TOOLS=OFF \
    -DBUILD_SANDBOX=OFF -DBUILD_VECTORBOX=OFF -DBUILD_ANIMBOX=OFF -DBUILD_OTTIAISET=OFF
cmake --build build-web --target linkotahti

echo
echo "Done. Try it:  python3 -m http.server -d build-web/linkotahti 8000"
echo "then open http://localhost:8000/linkotahti.html"
