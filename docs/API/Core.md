# Core, application lifecycle and assets

[API index](README.md) · [Architecture rules](../Architecture.md)

All game-facing includes use `thengine/...`. Link the CMake target
`thengine::thengine` and compile as C++20. SDL and GPU backend details belong
inside the engine, not in games.

## A minimal application

```cpp
#include "thengine/Game.h"
#include "thengine/Input.h"
#include "thengine/Renderer.h"

class Example final : public thengine::Game {
public:
    Example() : Game("Example", 1280, 720) {}

protected:
    void onPreWindowCreate() override {
#ifdef __EMSCRIPTEN__
        setHighPixelDensity(false);
#endif
    }

    bool onUpdate(float dt) override {
        (void)dt; // seconds
        return !thengine::Input::isKeyJustPressed(thengine::Key::Escape);
    }

    void onRender(float dt) override {
        (void)dt;
        getRenderer().clear(8, 12, 24, 255);
    }
};

int main() {
    Example app;
    return app.run();
}
```

[Game.h](../../engine/include/thengine/Game.h) owns the window, renderer and
main loop. Mounts are prepared before the pre-window hook. The normal sequence is:

| Hook | Responsibility |
| --- | --- |
| `onPreWindowCreate()` | Configure window/display, touch emulation and required assets; no renderer yet. |
| `onInitialize()`, `onLoadContent()` | Initialize game state, load shaders/textures/fonts and allocate reusable resources. |
| `onUpdate(float dt)` | Poll engine input, advance simulation; return false to stop. |
| `onRender(float dt)` | Draw into the frame already acquired by Game. May be skipped when no drawable is available. |
| `onWindowFocusLost()`, `onWindowFocusGained()` | Pause, clear transient controls or restore interaction as appropriate. |
| `onReleaseContent()`, `onShutdown()` | Tear down owned resources and external systems. Release GPU resources before the renderer. |

Do not call `Renderer::beginFrame/endFrame` or `Input::beginFrame` yourself
inside Game callbacks. Use a fixed-step accumulator for physics, with bounded
catch-up work; rendering can run at a different rate.

## Window, timing and input services

- `setFramerateLimit(int)`, `getRealizedFPS()`, `getDeltaTime()`,
  `getTotalGameTime()`; time is in seconds.
- `setWindowSize(w,h)`, `setWindowIconPath(path)`, `setDisplayMode(mode)`,
  `setFullscreen(bool)`, `isFullscreen()`, `getDisplayMode()`,
  `getDisplayNativeSize(w,h)`. DisplayMode offers Windowed,
  BorderlessFullscreen and Fullscreen (exclusive where available).
- `setHighPixelDensity(bool)`: defaults to true; configure before creating the
  window. Standard-density rendering is useful for constrained WebGPU devices.
- `getWindowWidth/Height()` prefer drawable pixels. For an offscreen render
  target use `Renderer::getActiveTargetPixelSize(w,h)`.
- `setVSync(bool)`, `isVSyncEnabled()`: change between frames, not during a
  render pass. Fullscreen availability depends on the platform/browser.
- `hasWindowFocus()`, `setRelativeMouseMode(bool)`, `setTextInputEnabled(bool)`,
  clipboard getters/setters; see [Input](Input.md).
- `Game::getWritablePrefPath(org, app)` returns a per-user directory (or an
  empty string on failure). Do not use the read-only asset VFS for writes.
  Browser persistence is not equivalent to a native filesystem; follow the
  demo-specific browser storage implementation.

## Content and VFS

[ContentManager.h](../../engine/include/thengine/ContentManager.h) caches
assets for a renderer: `load<Texture>(path)`, `load<Shader>(path)`,
`load<Sound>(path)`, and `loadFont(path, fontSize, atlasWidth, atlasHeight)`.
Check returned pointers and handle missing assets explicitly. Use
`Shader::loadFromFile` when explicit sampler/UBO counts are needed.
Create GPU assets during loading, not within the draw loop.

[VirtualFileSystem.h](../../engine/include/thengine/vfs/VirtualFileSystem.h)
provides the global read-only VFS: mount loose directories and PAKs with
priorities, `exists`, `readBytes`, `readText`, `listFiles`, `openStream`,
`verifyPakFile`, and unmount operations. Streams allow read/seek/tell/size;
uncompressed PAK entries can be read directly, compressed entries are buffered.
Mount configuration precedes concurrent reads. See [Asset packing](../AssetPacking.md)
for build options, permissions, streaming and release layouts.

Use exact-case relative `assets/...` paths across platforms. The browser
examples preload loose assets into Emscripten's virtual filesystem.

## State and utility types

- `GameStateManager`: register states by integer ID, activate one, update/render
  and clear. `GameState` hosts `GameStateLayer` objects. These are optional
  orchestration tools, not a mandatory entity-component system.
- `ActiveObject`, `Entity`, `ActiveRenderObject` and `Sprite`: existing update
  and drawing building blocks (ActiveObject is deprecated). Game-specific simulation should remain owned by
  game code rather than adding a second parallel engine subsystem.
- `FpsCounter`, `DebugLogger`, `Event`, `DiceRoller`: timing, logging,
  event dispatch and random dice helpers. See their headers in the API index.
