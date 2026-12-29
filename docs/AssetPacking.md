# PAK Assets & Virtual File System (`thengine::vfs`)

`thengine` ships a deterministic binary archive format (`THPK v1`), a standalone host CLI packer (`thengine_asset_packer`), and a read-only Virtual File System (`thengine::vfs::VirtualFileSystem`) so release builds do not distribute a browsable `assets/` directory.

Games keep using their existing `"assets/..."` paths unchanged across loose-file and PAK builds.

**PAK mode is opt-in.** A game that leaves it off does not fetch or link zstd and does not build the packer. `THENGINE_USE_PAK_ASSETS` is `OFF` by default. A game that packs its assets turns it on: `ON`, or `AUTO` for `PakOnly` in Release builds and loose files in Debug.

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

Games that need custom mount order or patch packs can configure `thengine::vfs::VirtualFileSystem::global()` inside `onPreWindowCreate()`.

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

Create a manifest file (see [sandbox/assets_manifest.json](file:///home/erno/Projects/code/thengine/sandbox/assets_manifest.json) for a full example) defining:
- `sources`: ordered asset roots (e.g. `engine/assets` first, game `assets` second with `"allow_override": true`).
- `global_exclude`: editor sources and uncompiled shaders (`**/*.xcf`, `**/*.psd`, `**/*.vert`, `**/*.frag`).
- `profiles`: `full` and `demo` (e.g. `"demo": { "exclude": ["assets/full_only/**"] }`).
- `packs`: split by update frequency/type, e.g. `core.pak`, `graphics.pak`, `audio.pak`.
- `licenses`: license files copied uncompressed and readable to `licenses/`.

In your game's `CMakeLists.txt`:
```cmake
# Before FetchContent_MakeAvailable(thengine) / add_subdirectory(thengine):
set(THENGINE_USE_PAK_ASSETS "AUTO" CACHE STRING "")

if(THENGINE_USE_PAK_ASSETS_EFFECTIVE)
    thengine_add_asset_packs(
        TARGET my_game
        MANIFEST "${CMAKE_CURRENT_SOURCE_DIR}/assets_manifest.json"
        PROFILE "${THENGINE_ASSET_PROFILE}"   # "full" or "demo"
        OUTPUT_DIR "$<TARGET_FILE_DIR:my_game>/paks"
        LICENSES_DIR "$<TARGET_FILE_DIR:my_game>/licenses"
        CLEAN_LOOSE_ASSETS
    )
else()
    # Debug: copy loose assets for fast iteration
    add_custom_command(TARGET my_game POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/assets
            $<TARGET_FILE_DIR:my_game>/assets
    )
endif()
```

Packing runs on every build of the game target, so an edited asset is repacked without a relink. The packer fails when a file from `sources` is in no pack; leave a file out on purpose with `global_exclude` or the profile's `exclude`. It also removes packs that an earlier run of the same manifest wrote and the current one does not (recorded in `paks/.<manifest>.packs`, which need not be shipped).

Build full vs. demo release:
```bash
cmake -S . -B build-release -DCMAKE_BUILD_TYPE=Release -DTHENGINE_ASSET_PROFILE=full
cmake -S . -B build-demo    -DCMAKE_BUILD_TYPE=Release -DTHENGINE_ASSET_PROFILE=demo
```

### `thengine_asset_packer` CLI
```bash
thengine_asset_packer --manifest assets_manifest.json --profile full --output-dir dist/paks --licenses-dir dist/licenses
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
1. Build the host-native packer first (`./build_linux.sh --release`), or pass `-DTHENGINE_ASSET_PACKER_EXECUTABLE=/path/to/thengine_asset_packer`.
2. Run `./build_windows.sh --release` (automatically detects `build-linux-release/tools/asset_packer/thengine_asset_packer`).
3. Ship `my_game.exe`, `paks/*.pak`, and `licenses/` (plus SDL DLLs if dynamically linked). Do not ship `assets/`.

### Flatpak
- Flatpak builds run offline inside the sandbox: pre-stage or use the runtime's `libzstd` and configure with:
  ```bash
  -DTHENGINE_FETCH_SDL=OFF -DTHENGINE_FETCH_ZSTD=OFF -DCMAKE_BUILD_TYPE=Release
  ```
- Install the binary to `/app/bin/my_game`, PAKs to `/app/bin/paks/*.pak` (read-only), and licenses to `/app/share/licenses/my_game/`.
- Saves and settings automatically go to `$XDG_DATA_HOME` via `Game::getWritablePrefPath()`.

---

## 5. Security Note: Encryption vs. Integrity & Signing

- **Integrity (`CRC32`, built-in):** Every `THPK v1` archive validates its index CRC32 on mount and each entry's CRC32 on read, catching truncation, corruption, and invalid offsets safely without crashing.
- **Why symmetric encryption is not enabled by default:** Because the client executable must decrypt assets locally at runtime, any decryption key must reside in or be derivable by the client binary. Symmetric encryption therefore acts only as obfuscation, complicates `O(1)` streaming/seeking (requiring chunked cipher modes), and cannot prevent extraction from process memory.
- **Publisher authenticity (optional future extension):** If verifying that a `.pak` was officially published and unmodified is required (e.g. anti-tamper or signed DLC), prefer **asymmetric digital signatures (Ed25519)** over the index SHA-256 digest (public key in binary, private key offline in release CI). The `flags` field in the `THPK v1` header is reserved for this extension without breaking format compatibility.
