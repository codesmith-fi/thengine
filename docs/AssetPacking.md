# PAK Assets & Virtual File System (`thengine::vfs`)

`thengine` ships a deterministic binary archive format (`THPK v1`), a standalone host CLI packer (`thengine_asset_packer`), and a read-only Virtual File System (`thengine::vfs::VirtualFileSystem`) so release builds do not distribute a browsable `assets/` directory.

Games keep using their existing `"assets/..."` paths unchanged across loose-file and PAK builds.

**PAK mode is opt-in.** Browser demo builds use preloaded loose assets; see [Web deployment](Web.md). A game that leaves it off does not fetch or link zstd and does not build the packer. `THENGINE_USE_PAK_ASSETS` is `OFF` by default. A game that packs its assets turns it on: `ON`, or `AUTO` for `PakOnly` in Release, RelWithDebInfo and MinSizeRel builds and loose files in Debug (or unspecified build type).

---

[API index](API/README.md) · [Core and VFS](API/Core.md)

## Quick start: a new game

Four files give a game loose assets in Debug and PAK archives in Release. Needs CMake 3.24+, a C++20 compiler and network access on the first configure.

```
my_game/
  CMakeLists.txt
  assets_manifest.json
  src/main.cpp
  assets/              your files: assets/data/, assets/images/, assets/fonts/, assets/audio/
```

`CMakeLists.txt`:
<!-- file: CMakeLists.txt -->
```cmake
cmake_minimum_required(VERSION 3.24)
project(my_game LANGUAGES CXX C)

# Turn PAK mode on. Must come before thengine is added. AUTO = PAK in Release, loose in Debug.
set(THENGINE_USE_PAK_ASSETS "AUTO" CACHE STRING "OFF, ON or AUTO")
set(BUILD_SANDBOX OFF CACHE BOOL "" FORCE)
set(BUILD_VECTORBOX OFF CACHE BOOL "" FORCE)
set(THENGINE_BUILD_TESTS OFF CACHE BOOL "" FORCE)

include(FetchContent)
FetchContent_Declare(thengine
    GIT_REPOSITORY https://github.com/codesmith-fi/thengine.git
    GIT_TAG master)  # pin a commit for releases
FetchContent_MakeAvailable(thengine)

add_executable(my_game src/main.cpp)
target_link_libraries(my_game PRIVATE thengine::thengine)
target_compile_features(my_game PRIVATE cxx_std_20)

if(THENGINE_USE_PAK_ASSETS_EFFECTIVE)
    thengine_add_asset_packs(
        TARGET my_game
        MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/assets_manifest.json"
        PROFILE "${THENGINE_ASSET_PROFILE}"
        OUTPUT_DIR "$<TARGET_FILE_DIR:my_game>/paks"
        LICENSES_DIR "$<TARGET_FILE_DIR:my_game>/licenses"
        CLEAN_LOOSE_ASSETS)
else()
    # Loose files next to the executable. Engine shaders first, so the game can override them.
    add_custom_target(my_game_assets
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${thengine_SOURCE_DIR}/engine/assets" "$<TARGET_FILE_DIR:my_game>/assets"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/assets" "$<TARGET_FILE_DIR:my_game>/assets"
        VERBATIM)
    add_dependencies(my_game my_game_assets)
endif()
```

`assets_manifest.json`. `@thengine` is the engine's source tree; the engine's shaders must be packed with the game. Each file goes into the first pack that includes it, so the catch-all `core.pak` is last:
<!-- file: assets_manifest.json -->
```json
{
  "version": 1,
  "sources": [
    { "root": "@thengine/engine/assets", "prefix": "assets" },
    { "root": "assets", "prefix": "assets", "allow_override": true }
  ],
  "global_exclude": ["**/*.vert", "**/*.frag", "**/*.xcf", "**/*.psd", "**/*.blend", "**/.DS_Store"],
  "licenses": [
    { "src": "@thengine/LICENSE.md", "dst": "thengine-LICENSE.md" }
  ],
  "profiles": {
    "full": { "exclude": [] },
    "demo": { "exclude": ["assets/full_only/**"] }
  },
  "packs": [
    { "name": "audio.pak", "compression": "none", "include": ["assets/audio/**"] },
    { "name": "graphics.pak", "include": ["assets/images/**"] },
    { "name": "core.pak", "include": ["assets/**"] }
  ]
}
```

`licenses` copies only what you list. Reusable engine & third-party license texts live under `@thengine/licenses/` (`DejaVu-font.txt`, `SDL3-LICENSE.txt`, `SDL3_image-LICENSE.txt`, `zstd-LICENSE.txt`) — include them alongside your own font/art licenses.

`src/main.cpp`:
<!-- file: src/main.cpp -->
```cpp
#include "thengine/Game.h"
#include "thengine/vfs/VirtualFileSystem.h"

#include <iostream>
#include <string>

class MyGame : public thengine::Game {
public:
    MyGame() : Game("My Game", 1280, 720) {}

protected:
    void onLoadContent() override {
        std::string text;
        std::string error;
        auto& vfs = thengine::vfs::VirtualFileSystem::global();
        if (vfs.readText("assets/data/hello.txt", text, &error)) {
            std::cout << text << std::endl;
        } else {
            std::cerr << error << std::endl;
        }
    }
};

int main() {
    MyGame game;
    return game.run();
}
```

Create `assets/data/hello.txt`, then:

```bash
cmake -S . -B build-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build-debug
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release
cmake --build build-release
```

The release build has `paks/` and `licenses/` next to the executable and no `assets/`. Ship those three.

### Rules for game code

- Use relative `assets/...` paths. PAK mode rejects absolute paths and `..`.
- Match the file name's case exactly. PAK lookups are case sensitive, loose files on Windows are not.
- Read your own data with `VirtualFileSystem` (`readText`, `readBytes`, `listFiles`, `openStream`), not `std::ifstream` or `std::filesystem`.
- Write saves, settings and logs under `Game::getWritablePrefPath(org, app)` and read them with normal file functions.
- Set `CMAKE_BUILD_TYPE`: with `AUTO`, a build without it uses loose files.

---

For a complete game in this repository, see [`linkotahti/`](../linkotahti/README.md).

---

## 1. Archive Format (`THPK v1`)

- **Fixed 36-byte little-endian header**: magic `"THPK"`, version `1`, flags (`0`, reserved for optional future signing), `entryCount`, `indexOffset`, `indexSize`, and `indexCrc32`.
- **8-byte aligned payload region** with zeroed padding.
- **Sorted index table + UTF-8 string table** at the end of the file. Each 40-byte entry stores normalized path offset/length, compression method (`0 = None`, `1 = Zstd`), flags (e.g. `Streamable`), `dataOffset`, `storedSize`, `uncompressedSize`, and IEEE `CRC32` of the uncompressed data.
- **Deterministic builds**: entries are sorted lexicographically by normalized virtual path, timestamps and host paths are omitted, and Zstd runs at a fixed single-threaded level. Identical inputs always produce byte-for-byte identical `.pak` archives.
- **Per-file Zstd compression (`auto` policy)**:
  - Compressible formats (`.spv`, `.dxil`, `.msl`, `.ttf`, `.json`, `.txt`, `.xml`, `.csv`, `.bmp`, `.tga`) are compressed with Zstd (automatically stored uncompressed if compression does not shrink the file).
  - Already-compressed or streaming formats (`.ogg`, `.wav`, `.mp3`, `.flac`, `.png`, `.jpg`, `.jpeg`, `.webp`) are stored uncompressed (`None`), preserving `O(1)` random-access streaming without loading or decompressing the whole file.

---

## 2. Runtime Behavior & Public API

### Automatic Mounts in `Game::run()`
Before `onPreWindowCreate()`, window icon loading, and `Renderer` initialization:
- **PAK mode (`THENGINE_USE_PAK_ASSETS=ON`, or `AUTO` in a Release build):**
  - `VirtualFileSystem::global()` is set to `MountMode::PakOnly` (never reads loose `assets/` from disk, never extracts `.pak` files to disk).
  - All `*.pak` files in `<exe_dir>/paks/` (falling back to `<exe_dir>/`) are mounted in deterministic lexicographical order.
- **Loose mode (`OFF`, the default, or `AUTO` in a Debug build):**
  - `VirtualFileSystem::global()` is set to `MountMode::LooseFirst`.
  - `<exe_dir>/assets` is mounted at priority `10` and any `<exe_dir>/paks/*.pak` at priority `0`, so loose files override PAKs during development.

Games that need an explicit list of required archives or custom mount order can call `VirtualFileSystem::global().mountRequiredPaks("paks", {"core.pak", "graphics.pak", "audio.pak"}, 0, &errors)` inside `onPreWindowCreate()`. In `PakOnly` mode, `Game::run()` fails fast with a clear error dialog if no valid `.pak` archives are mounted after `onPreWindowCreate()`.

### Engine Loaders & Game Data API
All engine loaders (`Texture`, `Shader`, `Renderer`, `PostProcessBloom`, `ContentManager::loadFont`, `Sound`, `Game::setWindowIconPath`, `AudioSystem::playMusicStream`) automatically read through `VirtualFileSystem::global()`.

For game-specific data (JSON, level definitions, directory listings):
```cpp
#include "thengine/vfs/VirtualFileSystem.h"

auto& vfs = thengine::vfs::VirtualFileSystem::global();
std::string jsonText;
if (vfs.readText("assets/data/sectors.json", jsonText)) {
    // parse jsonText...
}

// Virtual directory listing (deduplicated, sorted)
auto missions = vfs.listFiles("assets/data/missions", /*recursive=*/true);
```

### Streaming Music & Seeking
```cpp
audioSystem.playMusicStream("assets/audio/theme.ogg", /*loop=*/true, /*volume=*/0.6f);
audioSystem.seekMusic(30.0); // O(1) seek directly inside uncompressed PAK slice
```

### Separation of Writable User Data
`VirtualFileSystem` is strictly **read-only**. Always store save games, settings, logs, and screenshots outside VFS using:
```cpp
std::string saveDir = thengine::Game::getWritablePrefPath("YourOrg", "YourGame");
```

---

## 3. Game Integration with CMake (`assets_manifest.json`)

The [quick start](#quick-start-a-new-game) has a complete `CMakeLists.txt` and manifest. The manifest fields:
- `sources`: ordered asset roots: the engine's (`@thengine/engine/assets`) first, then the game's with `"allow_override": true`.
- `global_exclude`: editor sources and uncompiled shaders.
- `profiles`: `full` and `demo`; each may `exclude` more files. Choose with `-DTHENGINE_ASSET_PROFILE=demo`.
- `packs`: each has `name`, `include`, and optionally `exclude` and `compression`. A file goes into the first pack that includes it.
- `licenses`: files copied readable to `licenses/`.

Packing runs on every build of the game target, so an edited asset is repacked without a relink. The packer fails when a file from `sources` is in no pack; leave a file out on purpose with `global_exclude` or the profile's `exclude`. It also removes packs that an earlier run of the same manifest wrote and the current one does not (recorded in `paks/.<manifest>.packs`, which need not be shipped).

Build full vs. demo release:
```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DTHENGINE_ASSET_PROFILE=full
cmake -S . -B build-demo    -DCMAKE_BUILD_TYPE=Release -DTHENGINE_ASSET_PROFILE=demo
```

### `thengine_asset_packer` CLI
```bash
thengine_asset_packer --manifest assets_manifest.json --profile full --output-dir dist/paks --licenses-dir dist/licenses --thengine-dir path/to/thengine
thengine_asset_packer --list dist/paks/core.pak
thengine_asset_packer --verify dist/paks/core.pak
```

---

## 4. Distribution Layouts

### Linux (Tarball / AppImage / Steam)
```
my_game/
  my_game
  paks/
    core.pak
    graphics.pak
    audio.pak
  licenses/
    thengine-LICENSE.md
    ...
```
`Game::run()` resolves `paks/` relative to `SDL_GetBasePath()`, so launching from any working directory works.

### Windows (MinGW Cross-Build)
1. The packer runs on the build machine, so make a native Linux release build first.
2. Configure the Windows build with `-DTHENGINE_ASSET_PACKER_EXECUTABLE=<linux build>/_deps/thengine-build/tools/asset_packer/thengine_asset_packer`. (In the thengine repository itself, `./build_windows.sh --release` finds the packer in `build-linux-release/`.)
3. Ship `my_game.exe`, `paks/*.pak`, and `licenses/` (plus SDL DLLs if dynamically linked). Do not ship `assets/`.

### Flatpak
- Flatpak builds run offline inside the sandbox: pre-stage the thengine source (`-DFETCHCONTENT_SOURCE_DIR_THENGINE=...`), provide SDL3, SDL3_image and `libzstd` from the runtime or manifest, and configure with:
  ```bash
  -DTHENGINE_FETCH_SDL=OFF -DTHENGINE_FETCH_ZSTD=OFF -DCMAKE_BUILD_TYPE=Release
  ```
- Install the binary to `/app/bin/my_game`, PAKs to `/app/bin/paks/*.pak` (read-only), and licenses to `/app/share/licenses/my_game/`.
- Saves and settings automatically go to `$XDG_DATA_HOME` via `Game::getWritablePrefPath()`.

---

## 5. Security Note: Encryption vs. Integrity & Signing

- **Integrity (`CRC32`, built-in):** Every `THPK v1` archive validates its index CRC32 on mount, and every full-file read (`readBytes`, `readText`, `verifyPakFile`) validates the entry's CRC32, catching truncation, corruption, and invalid offsets safely without crashing. Direct `O(1)` streaming over uncompressed entries (`openStream` / `playMusicStream`) validates the header/index CRC32 on mount and byte-range bounds on every read/seek without scanning the whole stream upfront; call `VirtualFileSystem::verifyPakFile()` if full-payload CRC verification is needed ahead of playback.
- **Why symmetric encryption is not enabled by default:** Because the client executable must decrypt assets locally at runtime, any decryption key must reside in or be derivable by the client binary. Symmetric encryption therefore acts only as obfuscation, complicates `O(1)` streaming/seeking (requiring chunked cipher modes), and cannot prevent extraction from process memory.
- **Publisher authenticity (optional future extension):** If verifying that a `.pak` was officially published and unmodified is required (e.g. anti-tamper or signed DLC), prefer **asymmetric digital signatures (Ed25519)** over the index SHA-256 digest (public key in binary, private key offline in release CI). The `flags` field in the `THPK v1` header is reserved for this extension without breaking format compatibility.
