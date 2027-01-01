# thengine

<p align="center">
  <img src="assets/thengine_logo_slogan.png" width="460" alt="thengine — Accidentally I just engine! It started with landing gear.">
</p>

A modern, cross-platform **C++20** 2D/3D game engine built on top of **SDL3** (`SDL_GPU`), designed for high-frame-rate rendering, clean architecture, and minimal external dependencies.

Core external dependencies are **SDL3** and **SDL3_image**. Audio decoding (`stb_vorbis`), font rasterization (`stb_truetype`), and JSON (`nlohmann/json`) are bundled. Zstd is used for optional compressed PAK assets and native packing tools.

## Try it in your browser

**From a one-line prompt to a playable game prototype.** An AI agent (Claude Sonnet)
designed and built Linkotähti on thengine in roughly half an hour, independently,
after the maintainer's only direction was essentially: “Make a test game if you want.”
The original prototype was built without game-design guidance; subsequent testing and polish were separate.
The engine is designed to make rapid prototyping approachable for human developers
and AI coding agents alike.

| Project | Try it | Input |
| --- | --- | --- |
| **Linkotähti** — rope-swing arcade and physics puzzles | [Play on itch.io](https://signalsanctum.itch.io/linkothti) · [Source guide](linkotahti/README.md) | Keyboard/mouse, gamepad, touch |
| **Öttiäiset** — observe a living evolution sandbox in 2D and 3D | [Explore on itch.io](https://signalsanctum.itch.io/ttiiset) · [Source guide](ottiaiset/README.md) | Keyboard/mouse, touch |
| **Space Drifter: The Outlaw Tide** — a separate, more demanding 3D space sim powered by thengine | [Play on itch.io](https://signalsanctum.itch.io/space-drifter-the-outlaw-tide) | Desktop controls; mobile touch controls not yet implemented |

<p align="center">
  <a href="https://signalsanctum.itch.io/ttiiset"><img src="assets/ötökät_mobile1.jpg" width="950" alt="An early mobile build of Öttiäiset running on a real Android phone"></a>
</p>

*Öttiäiset on an Android phone (early mobile build; the toolbar is now at the top).*

Linkotähti and Öttiäiset have been tested with Chrome on Linux and a physical
Android phone. WebGPU availability and performance depend on the browser and
device; a web build does not automatically make a game's controls touch-friendly.

## Documentation

- [Public API reference](docs/API/README.md) — all engine headers, usage guides, namespaces and examples.
- [Getting started with a new game](docs/API/Core.md) — lifecycle, window, content and VFS.
- [WebGPU, mobile input and publishing](docs/Web.md) — builds, shader conversion, itch.io packaging, testing and rendering budgets.
- [Architecture and performance rules](docs/Architecture.md) — required reading for contributors and agents.
- [Asset packing](docs/AssetPacking.md) and [animation](docs/RigidAnimation.md) — detailed integration guides.
- [Agent instructions](CLAUDE.md) — start here when using a coding agent.

---

## Features

### 2D Graphics & Effects
- **SDL3 GPU Backend** — hardware-accelerated rendering with compiled SPIR-V (`.spv`) and DXIL (`.dxil`) shaders for native Vulkan / D3D12, plus WGSL (`.wgsl`) for WebGPU.
- **Batched Rendering** — `SpriteBatch` for textured quads and `VectorBatch` for crisp neon/vector primitives.
- **Post-Processing** — offscreen `RenderTarget` support, custom-shader `FullscreenPass` and multi-pass `PostProcessBloom`.
- **Fonts & Particles** — TrueType font rendering (`SpriteFont`), 2D `ParticleSystem` with emitters and effects.
- **2D Visibility & Lighting** — `Camera2D`, 2D light sources, and `VisibilitySolver` for line-of-sight / shadow casting.

### 3D Graphics (`graphics3d`)
- **Mesh Renderer** — `MeshRenderer3D` with draw-queue sorting (pipeline → mesh), GPU instancing (`InstanceBatch3D`), and CPU frustum culling (`Frustum3D`).
- **Large-Scale Precision** — Reversed-Z depth buffer and camera-relative floating origin support for astronomical distances.
- **Procedural Geometry & LOD** — `Primitives3D`, planetary `CubeSphereQuadtree` LOD, `Starfield3D`, `ParticleSystem3D`, and `WireframeProjector3D`.
- See [docs/Architecture.md](docs/Architecture.md) for the 3D performance and zero-allocation frame-loop guidelines.

### Animation & 3D Models (`animation`)
- **glTF 2.0 Models** — `loadSkinnedModel` reads `.gltf` and `.glb` files with several meshes, base colour textures (embedded or separate PNG/JPEG) and meshes attached to bones, from loose files or PAK archives. `SkinnedMesh3D` uploads and draws them.
- **Skeletal Animation** — GPU skinning with up to 64 bones and four influences per vertex. `loadClips` adds animations from separate files by bone name, and items such as weapons can follow a bone.
- **Rigid Animation** — keyframed part hierarchies (`RigidClip`, `RigidPlayer`) for machinery such as landing gear, with looping, seeking and reverse playback.
- **Blending & State Machines** — `PoseMixer` with interruptible cross-fades and masked override/additive layers, and `AnimationMachine` with parameters, events and prioritized transitions.
- **Inverse Kinematics** — two-bone (`solveTwoBone`) and FABRIK (`solveFabrik`) solvers.
- See [docs/RigidAnimation.md](docs/RigidAnimation.md) for usage and the supported glTF subset.

### Physics (2D & 3D)
- **2D Physics** — rigid bodies (`PhysicsBody2D`), collision detection (`Collision2D`), soft bodies (`SoftBody2D`), fluid particles (`ParticleFluid2D`), and interactive spring-grid distortion (`WarpGrid`).
- **3D Physics** — `PhysicsWorld3D`, `RigidBody3D`, and `Collision3D`.

### Audio, Input, UI & Networking
- **Audio** — `AudioManager` / `AudioSystem` with Ogg Vorbis and WAV support.
- **Procedural audio** — SDL-free synthesis primitives (`thengine/audio/Synth.h`: oscillators, noise, filters, envelopes), per-play gain and pitch, and four loop channels with their own ambient volume.
- **Music synthesis** — Additive or dual-oscillator patches with sine, triangle, saw, pulse and seeded noise. Amplitude and filter DADSR envelopes shape everything from short percussion to slow swells. Pitched sources support vibrato, legato portamento and pitch steps with one-shot, loop and ping-pong modes. [Instrument guide](docs/API/AudioNetworking.md#music-instruments)
- **Music sequencing and playback** — Meter-aware multitrack scores use the same voice synthesis for offline 48 kHz stereo loop rendering and real-time playback. Offline rendering supports track delay and master reverb. Real-time playback supports 16 instrument slots, configurable voice budgets, ramped gain and pan, mute and track crossfades. Both device playback modes use the dedicated music volume. [Playback guide](docs/API/AudioNetworking.md#synthesized-music)
- **Input** — unified keyboard, mouse (including relative mouse mode), multi-touch (including cancellation and canvas edges), gamepad, raw joystick, clipboard, and IME text input. See [Input API](docs/API/Input.md).
- **Core & Navigation** — `Game` lifecycle and configurable high pixel density, layered `GameStateManager` / `GameState`, `ContentManager`, `FpsCounter`, `DebugLogger`, and A* `Pathfinder`.
- **UI Toolkit** — modern `ui::UIComponent`-based controls, progress bars, `NavigableMenu`, vector frames (`UIVectorFrame`), word-wrap text layout, floating/anchored callouts, and HUD notifications (alerts, toasts, rolling feeds, status banners, dialogs). Legacy `UIManager`, windows and buttons remain for compatibility.
- **Networking** — lightweight cross-platform UDP layer (`UdpSocket`, `NetPacket`, `NetStream`, `SessionManager`) for POSIX and Windows (Winsock2).

---

## Included Applications

- **`sandbox`** — 2D engine testbed demonstrating sprites, custom shaders, camera controls, and HUD layers, plus a post-processing example (`TAB`): a 3D scene rendered offscreen and drawn through a vignette `FullscreenPass`.
- **`animbox`** — 3D animation and model examples, switched with `TAB`: a landing gear state machine, inverse kinematics for legs and a tracking arm, skinned fish, a turret with blended layers, and textured glTF characters (`--robot`).
- **`thengine_minidaw`** — Optional desktop editor for thengine scores, patterns, instruments and mix automation. [MiniDAW guide](minidaw/README.md)
- **`linkotahti`** — a small arcade and puzzle game: the demo and test project for PAK assets, streamed music, vector graphics and 2D physics. Also runs in the browser, see [Web build](#web-build-linkotähti-and-öttiäiset) ([README](linkotahti/README.md)).
- **`ottiaiset`** — a sandbox of critters in water and on land that evolve by natural selection, with touch navigation and a WebGPU browser build ([README](ottiaiset/README.md)).
- **`vectorbox`** — interactive vector-graphics & physics playground featuring multiple switchable modes (`F1` Aquarium with warp grid & physics shapes, `F2` DreamBlast, `F3` SpaceRogue).

---

## Repository Layout

```text
thengine/
├── engine/         # Core static library (libthengine.a), shaders, and unit tests
├── animbox/        # 3D animation and glTF model examples
├── sandbox/        # 2D sandbox test application
├── linkotahti/     # Demo game (PAK assets, audio, input, vectors, physics)
├── ottiaiset/      # Evolution sandbox
├── vectorbox/      # Vector graphics & physics playground
├── cmake/          # Cross-compilation toolchain files (MinGW-w64)
├── docs/           # API guides, architecture, WebGPU, assets and animation
├── build_linux.sh  # Linux build helper script
├── build_web.sh    # Emscripten / WebGPU demo build helper
└── build_windows.sh # Windows (MinGW-w64) cross-compile helper script
```

---

## Prerequisites

- **C++20** compiler (GCC, Clang, or MSVC)
- **CMake** >= 3.24
- **Ninja** (optional, used automatically by the build scripts when available)
- **SDL3** and **SDL3_image** — fetched and built automatically via CMake `FetchContent` by default (`THENGINE_FETCH_SDL=ON`, pinned to `SDL3 preview-3.5.2`, the 3.6 beta, and `SDL3_image release-3.4.10`; requires internet on first configure). Set `-DTHENGINE_FETCH_SDL=OFF` to use a system/prefix install instead.
- **Windows cross-compile from Linux:** `x86_64-w64-mingw32-g++` (`mingw-w64`) — no prebuilt MinGW SDL3 package needed when `THENGINE_FETCH_SDL=ON`

---

## Building

### Using the Build Scripts (Recommended)

The native build scripts default to **Release** and accept `--DEBUG`, `-DEBUG`, `--RELEASE`, or `-RELEASE`:

```bash
# Linux
./build_linux.sh             # Release -> build-linux-release/
./build_linux.sh --DEBUG     # Debug   -> build-linux-debug/

# Windows (x86_64 MinGW-w64 cross-compile from Linux)
./build_windows.sh           # Release -> build-windows-release/
./build_windows.sh --DEBUG   # Debug   -> build-windows-debug/
```

To use a pre-installed system/prefix SDL3 instead of `FetchContent`:

```bash
THENGINE_FETCH_SDL=OFF ./build_linux.sh
THENGINE_FETCH_SDL=OFF MINGW_SDL_PREFIX=/path/to/mingw-sdl3 ./build_windows.sh
```

### Using CMake Directly

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

#### CMake Options

| Option | Default | Description |
| --- | --- | --- |
| `BUILD_ENGINE` | `ON` | Build the `thengine` static library |
| `BUILD_MINIDAW` | `OFF` | Build the MiniDAW editor and the optional Dear ImGui backend |
| `BUILD_SANDBOX` | `ON` | Build the `sandbox` executable |
| `BUILD_VECTORBOX` | `ON` | Build the `vectorbox` executable |
| `BUILD_ANIMBOX` | `ON` in this repository, `OFF` in a game | Build the AnimBox animation examples |
| `BUILD_LINKOTAHTI` | `ON` in this repository, `OFF` in a game | Build the Linkotähti demo game |
| `BUILD_OTTIAISET` | `ON` in this repository, `OFF` in a game | Build the Öttiäiset evolution sandbox |
| `THENGINE_BUILD_TESTS` | `ON` | Build CTest unit test suites |
| `THENGINE_BUILD_TOOLS` | `ON` | Build host tools where applicable |
| `THENGINE_USE_PAK_ASSETS` | `OFF` | OFF / ON / AUTO (PAK for release-like builds, loose otherwise) |
| `THENGINE_ASSET_PROFILE` | `full` | Asset manifest profile when PAK mode is enabled |
| `THENGINE_ENABLE_ZSTD` | `ON` | Enable compressed PAK assets when packing support is active |
| `THENGINE_FETCH_ZSTD` | `ON` | Fetch Zstd when enabled and needed |
| `THENGINE_FETCH_SDL` | `ON` | Fetch and build SDL3 + SDL3_image via `FetchContent` |
| `THENGINE_PREFER_SDL_STATIC` | `OFF` | Link `SDL3::SDL3-static` and `SDL3_image::SDL3_image-static` when available |

### Using thengine in your own game

For a project with a local thengine checkout in a subdirectory called
`thengine` and an application source at `src/main.cpp`:

```cmake
cmake_minimum_required(VERSION 3.24)
project(my_game LANGUAGES CXX C)
set(BUILD_SANDBOX OFF CACHE BOOL "" FORCE)
set(BUILD_VECTORBOX OFF CACHE BOOL "" FORCE)
set(BUILD_ANIMBOX OFF CACHE BOOL "" FORCE)
set(BUILD_LINKOTAHTI OFF CACHE BOOL "" FORCE)
set(BUILD_OTTIAISET OFF CACHE BOOL "" FORCE)
set(THENGINE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(THENGINE_USE_PAK_ASSETS OFF CACHE STRING "" FORCE)
add_subdirectory(thengine)
add_executable(my_game src/main.cpp)
target_link_libraries(my_game PRIVATE thengine::thengine)
target_compile_features(my_game PRIVATE cxx_std_20)
add_custom_target(my_game_assets
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/thengine/engine/assets"
        "$<TARGET_FILE_DIR:my_game>/assets"
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/assets"
        "$<TARGET_FILE_DIR:my_game>/assets"
    VERBATIM)
add_dependencies(my_game my_game_assets)
```

Your project needs an `assets/` directory (even if initially empty).
For a Git-based FetchContent integration and optional PAK distribution, see
[Asset packing](docs/AssetPacking.md). A minimal C++ example is in the
[Core API guide](docs/API/Core.md).

### Web Build (Linkotähti and Öttiäiset)

Linkotähti and Öttiäiset build for the browser with Emscripten and WebGPU. Both support touch as well as desktop input.

**Requirements:** [Emscripten SDK](https://emscripten.org/docs/getting_started/downloads.html) (tested with 7.0.5), CMake, Ninja and a browser with WebGPU.

```bash
# Once: install the Emscripten SDK
git clone https://github.com/emscripten-core/emsdk.git ~/emsdk
~/emsdk/emsdk install latest
~/emsdk/emsdk activate latest

# In each new shell
source ~/emsdk/emsdk_env.sh

./build_web.sh   # -> build-web/linkotahti/
python3 -m http.server -d build-web/linkotahti 8000
```

For Öttiäiset, use `./build_web.sh ottiaiset`, serve `build-web/ottiaiset/`, and open `ottiaiset.html`.

Then open <http://localhost:8000/linkotahti.html>. The page has to come from a web server; opening the file directly does not work. WebGPU availability depends on the browser, OS, GPU and driver (see the [WebGPU implementation status](https://github.com/gpuweb/gpuweb/wiki/Implementation-Status)). On Linux it may not be enabled by default. The page checks for WebGPU and a usable adapter before loading the game. Keep browser security settings at their defaults for release testing; use the native build if WebGPU is unavailable. To publish, serve the generated HTML, JS, WASM and data files over HTTPS; for itch.io package them with the HTML named `index.html`. See [the web deployment guide](docs/Web.md) for a reproducible ZIP command, testing and mobile performance.

The WGSL shaders are checked in. After changing a GLSL shader, regenerate them with `python3 tools/build_wgsl.py` (needs `glslangValidator` and [naga-cli](https://crates.io/crates/naga-cli): `cargo install naga-cli`).

---

## Running & Testing

Assets (shaders, fonts, textures) are copied next to the executable by the demo CMake targets in loose mode, or packed when native PAK mode is enabled. Web builds preload loose assets.

```bash
# Run applications (e.g. from build-linux-release/)
./build-linux-release/sandbox/sandbox
./build-linux-release/vectorbox/vectorbox
./build-linux-release/animbox/animbox
./build-linux-release/linkotahti/linkotahti
./build-linux-release/ottiaiset/ottiaiset

# Run unit tests
ctest --test-dir build-linux-release --output-on-failure

# Web shell tests (Node.js)
node --test linkotahti/tests/WebShellTests.cjs
node --test ottiaiset/tests/WebShellTests.cjs
```

---

## License

MIT License — see [LICENSE.md](LICENSE.md).
