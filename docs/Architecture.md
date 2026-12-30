# 3D Engine Performance & Architecture Guidelines (`graphics3d`)

### 1. Zero-Allocation Frame Loop
- **No dynamic memory allocations** (`new`, `delete`, `std::make_shared`, `std::vector` reallocations) and **no GPU resource creation/destruction** (`SDL_CreateGPUBuffer`, `SDL_CreateGPUTexture`) are permitted inside `update()` or `render()` hot paths.
- Pre-allocate all per-frame containers and buffers (`drawQueue`, instance buffers, transfer buffers) at initialization using `reserve()`, and reset them each frame via `.clear()` to retain allocated capacity.

### 2. GPU Buffers & Data Transfers
- **Static Geometry (`Mesh3D`):** Generate procedural meshes (planets, stars, stations, ships) once on the CPU during sector load and upload them to the GPU as complete vertex and index buffers in a single copy pass. Never submit vertices individually or re-upload static geometry every frame.
- **Dynamic Data:** For per-frame changing data (instance transform matrices, particles), write into a single ring-buffered transfer buffer (`NUM_FRAMES = 3` partitions) and execute one consolidated copy pass before the render pass.
- **SDL3 GPU Ring-Buffer Discipline:** Always map partitioned ring transfer buffers with `cycle = false` (`SDL_MapGPUTransferBuffer(device, tb, false)`) and never wrap mid-frame into the current slot's start, preventing corruption of earlier upload commands recorded in the same command buffer.

### 3. Batching, State Minimization & Instancing
- **Draw Queue Sorting:** Collect 3D draw calls into a queue and sort them before submission in the following priority order:
  1. `Pipeline / Shader` (minimizes expensive `SDL_BindGPUGraphicsPipeline` state switches).
  2. `Mesh3D` (minimizes vertex/index buffer rebindings; track currently bound VB/IB to skip redundant binds).
- **GPU Instancing:** Repeated objects (asteroid fields, space dust, debris) must always be rendered via a single `SDL_DrawGPUIndexedPrimitives(..., numInstances, ...)` call backed by an instance buffer — never as hundreds of individual draw calls.
- **Uniform Binding (Scene vs. Object Split):** Split uniforms into dedicated slots so scene-level data (`ViewProj`, camera position, star light data, time) is pushed **once per pass/pipeline** (slot 0), while only per-object data (`model`, normal matrix, material parameters) is pushed per draw (slot 1).
- **CPU Normal Matrix:** Never call `inverse(mat3(model))` inside vertex shaders per vertex. Either precompute the normal matrix once per object on the CPU, or use `mat3(model)` directly for rigid/uniformly scaled objects.

### 4. Culling, Precision & LOD
- **GPU Backface Culling:** Keep enabled (`SDL_GPU_CULLMODE_BACK`) for all closed 3D meshes.
- **CPU Frustum Culling:** Precompute a local `boundingRadius` on every `Mesh3D` at creation time. Extract the 6 frustum planes from the `ViewProj` matrix once per frame and perform a fast bounding-sphere test for every object before pushing it to the draw queue.
- **Distance LOD:** Use lower subdivision levels for procedural spheres (icospheres) and simplified geometry for stations at long distances from the camera.
- **Reversed-Z Depth Buffer (Star-System Scale):** Use a `D32_FLOAT` depth buffer with **Reversed-Z** (`near → 1.0`, `far → 0.0`, `clear_depth = 0.0`, `SDL_GPU_COMPAREOP_GREATER` / `GREATER_OR_EQUAL`) to prevent Z-fighting across vast astronomical distances (`nearZ = 0.1` ship hull to `farZ = 100 000+` star/planets).
- **Camera-Relative Rendering (Floating Origin):** For large star systems (`> 10 000` units from origin), offset object render positions by `-camera.position` on the CPU before building model matrices and keep the camera at `(0, 0, 0)` in view space to eliminate `float32` vertex jitter and specular noise far from the origin.

### 5. Overdraw, Render Order & Procedural Shaders
- **3D Pass Ordering:** Structure each 3D frame into three distinct phases within the depth-tested pass:
  1. **Opaque Geometry:** `depthTest = true`, `depthWrite = true`, sorted roughly **front-to-back** (Early-Z rejection before heavy 3D FBM fragment shaders).
  2. **Skybox / Procedural Starfield:** Rendered *after* all opaque geometry with `depthTest = true`, `depthWrite = false`, and `LESS_OR_EQUAL` (or `GREATER_OR_EQUAL` with Reversed-Z) at the far plane so the fragment shader runs only on uncovered background pixels.
  3. **Transparent / Additive 3D Effects:** Atmosphere Fresnel shells, star corona, and thruster plumes rendered *last* with `depthTest = true`, `depthWrite = false` (alpha-blended effects sorted **back-to-front**).
- **FBM Octave Budgeting:** Keep 3D noise octaves in fragment shaders bounded (typically 3–5) and attenuate higher octaves with distance to preserve both frame rate and visual stability (preventing aliasing/shimmering).

### 6. Frozen Public API & Backward Compatibility
- **No Breaking Changes:** Existing public method signatures, struct fields, and behavioral contracts in the engine **must not be modified or removed**. Older/paused game projects depend on strict backward compatibility.
- **Additive Extensions Only:** When new parameters or capabilities are needed, add a **new method** alongside the existing one (e.g., an overload or a distinct name such as `*Ex(...)`) rather than altering the existing signature.
- **Options Structs for New APIs:** Prefer passing a `struct` with default member initializers (e.g., `DrawOptions opts = {}`) for newly introduced methods that may grow additional parameters over time.
- **Soft Deprecation:** If an older method should be phased out for new code, mark it `[[deprecated("Use <newMethod> instead")]]` without removing it or breaking existing builds.
- **Keep Backend Details Private:** Game code must never include or call `SDL3` headers/APIs directly. Link backend dependencies as `PRIVATE` in CMake so API leaks are caught at compile time.

## 7. Game / engine separation and resource lifetime

- The engine owns reusable capabilities and SDL/GPU resources; game code owns
  simulation rules, content, domain state and action bindings.
- Keep the SDL-free public API as the only game-facing surface. Prefer
  existing helpers instead of duplicate implementations. Consult the
  [API index](API/README.md); inspect headers for exact signatures.
- In Game callbacks, do not manually acquire or submit frames or poll the
  SDL event loop. Load resources in initialization/content hooks. Keep
  resources queued in a renderer alive until its end call.
- Reallocation on a genuine size/resource change is different from
  per-frame churn. Recreate size-dependent targets only when necessary;
  derive projection and UI layout from the current drawable/target size,
  not from the startup window dimensions. Skip invalid/zero extents.
- Keep fixed-step catch-up bounded. Simulation speed and rendering quality
  are separate policies; changing visual LOD should not change game rules.

## 8. WebGPU and mobile

- Browser builds require WebGPU (no WebGL fallback); keep backend-specific
  work inside the engine and regenerate WGSL whenever shader sources change.
- Current SDL WebGPU has a 1 MiB per-slot, per-command-buffer uniform arena
  with 256-byte alignment. Treat it as a backend-specific budget; measure
  scene, material and custom payloads, cap costly draws and use instancing
  or lower-detail representations. The 192 full-skinning limit in Öttiäiset
  is a game-level headroom policy, not an engine-wide guarantee.
- GPU memory and shading cost scale with drawable pixels. For constrained
  web applications, opt out of high pixel density via
  `Game::setHighPixelDensity(false)` before window creation. Preserve the
  native default for existing games unless the project chooses otherwise.
- Avoid long synchronous work, excessive simulation fast-forward and
  unbounded command queues. Yield to the browser between frames; validate
  runtime errors, device loss, fullscreen, focus and resize on actual devices.
- Track touch contacts by device and finger IDs, cancel gestures on canceled
  or out-of-window contacts, and suppress synthetic mouse events when
  processing touch independently. Real mouse and keyboard must remain usable.
- See [Web deployment and troubleshooting](Web.md) and [Input API](API/Input.md).

## 9. Documentation and compatibility checks

Document added public APIs in the [API reference](API/README.md), including
units, ownership, failure behavior, tested platforms and constraints. Use
English for user-facing documentation and errors. Keep the existing public
API compatible; tests and demo builds are necessary but do not replace
physical-device tests for rendering and input changes.

## 10. Persistent game data and migrations

- Every persistent game save must carry a format/schema version. Keep its file
  name or browser storage key stable across versions; do not make a new empty
  collection merely because a build changes.
- Decode and validate into temporary state before replacing the active state.
  When adding fields or changing their representation, explicitly migrate
  supported earlier schemas and keep immutable old-format test fixtures.
- Before replacing an older save, preserve its original bytes in a distinct
  backup (or keep the original legacy file/key untouched). Commit native
  writes by temporary file and rename; report browser storage failures without
  breaking gameplay. If the read, migration, or backup fails, do not overwrite
  the original. Unknown newer versions must also be protected from overwrite.
- Test old save -> migrate -> save -> reload, data/identity retention, corrupt
  and newer version rejection, and backup/write failure. Document limits,
  storage scope and recovery paths in the application's README. Browser
  storage is origin-local and cannot guarantee survival of cleared site data,
  private sessions, or hosting-origin changes.
- Öttiäiset's versioned terrarium (`ottiaiset/src/Terrarium.*` and
  `TerrariumStorage.*`) is an example of application-owned migration logic.
