# WebGPU, mobile input and browser deployment

[API index](API/README.md) · [Input](API/Input.md) · [Architecture](Architecture.md)

The Emscripten target uses SDL_GPU's WebGPU backend. It is not a WebGL
fallback. The in-repository browser applications are Linkotähti and Öttiäiset.
The native engine and applications retain their existing desktop controls.

## Build and serve

Install and activate the Emscripten SDK (tested with 7.0.5). CMake, Ninja,
Python 3 and the fetched SDL preview that includes WebGPU are required.
If reusing an old CMake build cache, check the SDL tag in
[cmake/FetchSDL.cmake](../cmake/FetchSDL.cmake). Use separate native and
Emscripten build directories.

```bash
source ~/emsdk/emsdk_env.sh
./build_web.sh linkotahti
python3 -m http.server -d build-web/linkotahti 8000
# Open http://localhost:8000/linkotahti.html
```

For the aquarium, substitute `ottiaiset` in the build command, directory and URL.
Öttiäiset can start in 2D with `?2d` or use a reproducible world with
`?seed=123`. Serve via localhost for development or HTTPS in production.
Do not test by opening a file:// URL.

### Integrating a new application

Use the [Linkotähti CMake target](../linkotahti/CMakeLists.txt) and
[Öttiäiset CMake target](../ottiaiset/CMakeLists.txt) as working templates.

- Link `thengine::thengine`; keep game C++ SDL-free. Configure using
  `emcmake cmake` and enable just the desired executable.
- The demo targets use `.html` suffix, `-sASYNCIFY`,
  `-sASYNCIFY_STACK_SIZE=65536`, `-sALLOW_MEMORY_GROWTH`, `-sSTACK_SIZE=1MB`,
  `--shell-file` and `--preload-file ...@/assets`. Asyncify lets the engine's
  loop yield to the browser every frame.
- Use loose preloaded assets (`THENGINE_USE_PAK_ASSETS=OFF` for the web
  build); PAK packaging is the native distribution path used here.
  The .data file contains preloaded assets; do not omit it.
- Reuse the demo shell pattern ([Linkotähti](../linkotahti/web/shell.html),
  [Öttiäiset](../ottiaiset/web/shell.html)). Check secure context, WebGPU API
  and adapter availability before loading WASM; report startup/runtime
  failures in English rather than displaying only a black canvas.
- A genuine user interaction may be required for audio, fullscreen, clipboard
  or pointer lock. Base interaction on the application rather than assuming
  browser behavior identical to native windows. The Linkotähti shell and
  application demonstrate its own browser high-score persistence; this
  does not automatically make arbitrary VFS writes persistent.

## Shaders and assets

The shader source names are `*.vert` and `*.frag`. Native assets include
compiled `*.spv` and `*.dxil`; WebGPU assets use `*.wgsl` in
corresponding `assets_web/shaders/` directories, checked into source control.
`Shader::loadFromFile` accepts the same virtual shader path across backends.

```bash
# From the repository root; requires glslangValidator and naga-cli:
python3 tools/build_wgsl.py
# Or regenerate one application's shaders:
python3 tools/build_wgsl.py ottiaiset/assets/shaders
```

The converter splits combined samplers into separate texture and sampler
bindings for SDL WebGPU, then converts SPIR-V to WGSL. The web CMake asset
steps overlay `engine/assets_web` and application `assets_web` into the
preloaded `assets` tree. Regenerate native binaries too when editing GLSL.
For native DXIL, see the shader build commands in
[Linkotähti's README](../linkotahti/README.md).

## Mobile rendering and performance

Use physical-device tests, not just desktop browser emulation.

- `Game::setHighPixelDensity(false)` requests standard pixel density when
  called before window creation. This is opt-in (default remains true);
  Öttiäiset uses it on the web to reduce swapchain/depth texture size at
  high DPR. Recompute target dimensions and camera aspect after resize or
  fullscreen; never divide by zero.
- Current SDL WebGPU implementation has a fixed 1 MiB uniform arena per
  slot per command buffer, with 256-byte alignment. This is a backend
  implementation limit, not a universal WebGPU API guarantee. Budget
  custom per-draw uniforms and avoid relying on native capacity.
- A 64-matrix skin palette consumes 4 KiB. Öttiäiset uses at most 192
  fully skinned visible creatures per frame on the web (768 KiB per skinning
  slot), prioritizing the selected and nearest. Additional visible creatures
  use lightweight instanced color proxies. Its population and evolution are
  unchanged. This is an application-specific policy, not an engine-wide cap.
- Limit simulation catch-up and expensive GPU work. Öttiäiset checks an
  approximately 8 ms CPU time budget between simulation steps in the web
  build; one step may exceed the budget. Provide lighter modes, shorter
  shaders, lower geometry detail and less post-processing as appropriate.
- Allocate textures/meshes/pipelines at load time and reuse buffers. Avoid
  repeated render target creation except on actual size changes. Do not retain
  stale targets or issue draws when acquisition fails. Device loss and
  compatibility messages should guide users to reload or native fallback;
  automatic device-loss recovery is not guaranteed.

## Touch and fullscreen

See [Input](API/Input.md) for the actual contact API and coordinate mapping.
Disable synthetic mouse events when implementing independent touch controls.
Use two-finger-safe gestures, track contact ownership, cancel on interruption,
and use UI positions that avoid browser fullscreen exit prompts
(Öttiäiset places its toolbar along the top). The two demos retain genuine
mouse/keyboard controls. A running WebGPU build is not by itself proof that
its game-specific controls support touch.

## Publish to itch.io

After a successful build, place the generated HTML at the root of the ZIP
as `index.html`. Keep the original .js, .wasm and .data filenames adjacent;
include the licenses for the shipped assets and dependencies. For example
with Python's standard library from the repository root:

```bash
python3 - ottiaiset <<'PY'
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import sys
name = sys.argv[1]
base = Path("build-web") / name
out = base.parent / f"{name}-itch.zip"
with ZipFile(out, "w", ZIP_DEFLATED) as z:
    z.write(base / f"{name}.html", "index.html")
    for ext in ("js", "wasm", "data"):
        z.write(base / f"{name}.{ext}", f"{name}.{ext}")
    z.write("LICENSE.md", "licenses/thengine-LICENSE.md")
    for path in Path("licenses").glob("*.txt"):
        z.write(path, f"licenses/{path.name}")
    for path in (Path(name) / "licenses").glob("*"):
        if path.is_file() and f"licenses/{path.name}" not in z.namelist():
            z.write(path, f"licenses/{path.name}")
with ZipFile(out) as z:
    assert z.testzip() is None
print(out)
PY
```

Substitute `linkotahti` for the other demo. Review the asset-specific license
requirements for your own game; this example packages available license texts.
Upload as an HTML game and mark the ZIP as playable in the browser in itch.io.
The build script itself produces the four web files, not the ZIP.

## Validation checklist

- Check native CTest and the HTML shell tests:
  `node --test linkotahti/tests/WebShellTests.cjs`,
  `node --test ottiaiset/tests/WebShellTests.cjs`.
- Test secure standalone and published iframe versions on fresh browser
  profiles, default browser settings. Unsupported GPU/browser combinations
  should show a meaningful message. Browser support varies; consult the
  [WebGPU implementation status](https://github.com/gpuweb/gpuweb/wiki/Implementation-Status).
- Test fullscreen enter/exit, orientation, resize, app/tab switching, two
  simultaneous contacts, drag outside/re-enter, mouse and keyboard after
  touch, input after focus loss, and audio after a user gesture.
- For simulations, leave them running for several minutes, accelerate time,
  zoom out to a large population and switch modes. Record device/browser
  version, GPU, OS/driver, render mode, embedded or standalone, and console
  messages for any black frame or crash.
- Maintainer testing in December 2026 confirmed Linkotähti desktop Linux
  Chrome and OnePlus Nord CE 3 Lite Android Chrome touch operation, and
  Öttiäiset mobile operation after the rendering-budget and DPR fixes.
  These are tested configurations, not a claim about all browsers/tablets.
