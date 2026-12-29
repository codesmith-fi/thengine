# Graphics 2D & View (`namespace thengine`)

Back to: [API Index](README.md)

---

## Core GPU & Resources

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `Renderer` | `thengine/Renderer.h` | `Current` | GPU frame/batch renderer managing swapchain, 3-frame vertex ring buffer, render targets, and registries. |
| `BlendMode` | `thengine/graphics/BlendMode.h` | `Current` | Blend modes: `None`, `Alpha`, `Additive`, `Multiplicative`, `AdditivePremultiplied`, `SoftAdditive`. |
| `Vertex` | `thengine/graphics/Vertex.h` | `Current` | 2D textured/colored vertex (`x, y, u, v, r, g, b, a`). |
| `Shader` | `thengine/graphics/Shader.h` | `Current` | RAII compiled shader handle (`.spv`/`.dxil`/`.msl`, SDL-free). |
| `Texture` | `thengine/graphics/Texture.h` | `Current` | RAII GPU texture handle (file loading, render targets, procedural RGBA). |
| `TextureRegion` | `thengine/graphics/TextureRegion.h` | `Current` | Sub-rectangle atlas descriptor (`texturePath`, `x, y, width, height`, `shared_ptr<Texture>`). |
| `RenderTarget` | `thengine/graphics/RenderTarget.h` | `Current` | Offscreen color render target (`SAMPLE + COLOR_TARGET`). |
| `PointLight` | `thengine/graphics/LightTypes.h` | `Current` | 2D point light descriptor for `BasicEffect` (`position[2]`, `radius`, `intensity`, `color[4]`). |

### Essential Methods & Constraints

- **`Renderer`** (`NUM_FRAMES = 3`, `MAX_VERTICES_PER_FRAME = 600000`, owned by `Game`):
  - Frame: `beginFrame`, `endFrame`, `isGraphicsReady`, `clear`, `flush`, `remainingVertexCapacity`.
  - Drawing: `drawBatched`, `drawVectorBatched` (take frozen `Matrix4`).
  - Targets & display: `setRenderTarget(shared_ptr<Texture>)` (`nullptr` restores swapchain; the first draw clears the new target), `getRenderTarget` (`nullptr` = screen), `pushRenderTarget`/`popRenderTarget` (nested passes: pop returns to the previous target and keeps its contents and 3D depth), `getActiveTargetPixelSize`, `copyTextureToActiveColorTarget` (must be called outside an active render pass), `getWindowSizeInPixels`, `setVSync`/`isVSyncEnabled` (`setVSync` between frames), `invalidateSwapchainSize`, `notifySurfaceChanged`.
  - Registries: `registerTexture`, `getTexture`, `clearTextures`, `registerEffect`.
- **`Shader`**: `Shader::loadFromFile(renderer, path, numSamplers=-1, numUniformBuffers=-1)` (negative counts use stage defaults: `.vert` 0/1, `.frag` 1/1).
- **`Texture`**: `getWidth/Height/Path`, `setLinearFilter`/`isLinearFiltered`, `createRenderTarget(renderer, w, h)`, `createFromRGBA(renderer, pixels, w, h, path)` (upload once and cache — never recreate per frame), `createFromImage(renderer, bytes, size, options, name)` (PNG/JPEG in memory, with its own filtering, wrapping and mipmaps on 3D meshes).
- **`RenderTarget`**: `RenderTarget::create(renderer, w, h)`, `getWidth/Height`, `getTexture()`.

---

## 2D Batching, Effects, Text & Projection

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `SpriteEffect` | `thengine/graphics/SpriteEffect.h` | `Current` | Shader + `BlendMode` pipeline wrapper for `SpriteBatch`. |
| `BasicEffect` | `thengine/graphics/BasicEffect.h` | `Current` | Lit 2D `SpriteEffect` supporting ambient light and dynamic `PointLight`s. |
| `SpriteBatch` | `thengine/graphics/SpriteBatch.h` | `Current` | Depth-sorted 2D sprite and bitmap text batch renderer. |
| `Sprite` | `thengine/graphics/Sprite.h` | `Current` | `Entity` subclass for drawing 2D sprites via `SpriteBatch`. |
| `SpriteFont` | `thengine/graphics/SpriteFont.h` | `Current` | Bitmap/atlas font (`GlyphInfo`, `getGlyph`, `measureString`). |
| `VectorBatch` | `thengine/graphics/VectorBatch.h` | `Current` | Untextured 2D vector, polygon, and vector-text batch renderer (`Camera2D`). |
| `WireframeProjector3D` | `thengine/graphics/WireframeProjector3D.h` | `Current` | CPU 3D-to-2D wireframe and flat-polygon projector drawing into `VectorBatch`. |
| `FullscreenPass` | `thengine/graphics/FullscreenPass.h` | `Current` | Generic post-processing pass with a custom fragment shader, 1–4 input textures and a uniform block. |
| `PostProcessBloom` | `thengine/graphics/PostProcessBloom.h` | `Current` / `Frozen` | Full-res capture + 1/4-res bloom chain (core bloom `Current`, game-specific passes `Frozen`). |
| `Renderer3D` | `thengine/graphics/Renderer3D.h` | `[[deprecated]]` | Legacy CPU-projected 3D quad/billboard renderer. Replacement: `g3d::MeshRenderer3D`. |

### Essential Methods & Constraints

- **`BasicEffect`**: `setAmbientColor/Intensity`, `clearLights`, `addPointLight(PointLight)`, `getPointLights`.
- **`SpriteBatch`**: `begin(effect=nullptr, transform=Matrix4::identity())`, `draw(texture/region, pos, ...)`, `drawString(font, text, ...)`, `end()`.
- **`VectorBatch`**: `begin(Camera2D)`, `end()`; strokes/shapes: `drawLine`, `drawPolyline` (pointer & vector overloads), `drawCircle`, `drawPoint`, `drawParticle`, `drawArc`, `drawRect`, `fillPieSector`, `fillCircle`, `fillRect`, `drawTriangle`, `fillPolygon`; vector text: `drawVectorGlyph`, `drawVectorText`, `getTextWidth`.
- **`WireframeProjector3D`**: `setCamera(pos, quat)`, `setPerspective(fovY, nearZ, farZ, vpW, vpH)`, `worldToCamera`, `projectPoint`, `clipAndProjectSegment`, `drawLine3D`, `drawPolyline3D`, `drawFilledPolygon3D`, `drawShadedPolygon3D`, `drawWireBox3D`, `drawWireOctahedron3D`.
  - **Coordinate convention:** right-handed **`+Z` forward** (opposite to `g3d::Camera3D`'s `-Z` forward).
- **`FullscreenPass`**: `FullscreenPass::create(renderer, fragShader, {blendMode, linearFilter})` at load time (builds a pipeline), then `draw({tex0, ...}, &params, sizeof(params))` per frame.
  - Draws over the whole active render target; input and target sizes may differ.
  - Load the shader with its exact counts: `Shader::loadFromFile(renderer, path, numSamplers, numUniformBuffers)`. Inputs: `inUV` at location 0, samplers at `set = 2`, std140 uniform block at `set = 3, binding = 0` (max 4096 bytes).
  - `draw` returns `false` without drawing if an input is also the active render target.
  - Example: `sandbox/src/states/layers/PostProcessLayer.cpp`.
- **`PostProcessBloom`**:
  - Core (`Current`): `setIntensity`, `setBlurSpread`, `setThreshold`, `setEnabled`/`isEnabled`, `wantsSceneCapture()`, `begin()`, `end()`.
  - `Frozen` legacy game passes (do not add new game-specific passes): `setMatrixGlitch`, `setRadialImplosion`, `setScreenDeathFx`, `setGravityLensEnabled`/`setGravityWells`, `applyBlackHolePass`, `applyBinaryCelestialPass`, `applyNeutronStarPass`, `applyMagnetarPass` (and their `*VisualParams`/`GravityLens*` structs).

---

## 2D Particles

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `Particle` | `thengine/graphics/Particle.h` | `Current` (2D) | Single 2D particle state (`position`, `velocity`, `color`, `scale`, `lifetime`, `height`). |
| `ParticleEmitter` | `thengine/graphics/ParticleEmitter.h` | `Current` (2D) | Abstract emitter (`PointEmitter`, `CircleEmitter`, `LineEmitter`; continuous / one-shot / `clone()`). |
| `ParticleEffect` | `thengine/graphics/ParticleEffect.h` | `Current` (2D) | Copyable container of polymorphic 2D emitters (`update`, `addEmitter`, `setPosition`, `isFinished`). |
| `ParticleSystem` | `thengine/graphics/ParticleSystem.h` | `Current` (2D) / `[[deprecated]]` (`render3D`) | Pooled 2D particle simulator (`maxParticles = 10000`; `update`, `render(SpriteBatch&)`, `emit`, `clear`). |

---

## 2D Camera & Visibility (`thengine/view/`)

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `Camera2D` | `thengine/view/Camera2D.h` | `Current` | 2D camera (`Matrix4` view transform, `screenToWorld`/`worldToScreen`, `isVisible`, trauma screen shake). |
| `LightSource` | `thengine/view/LightSource.h` | `Current` | 2D light source with cached visibility polygon (`lightType`: `0` torch flicker, `1` steady). |
| `IObstacleProvider` | `thengine/view/IObstacleProvider.h` | `Current` | Interface providing 2D occluder segments (`LineSegment`) to `VisibilitySolver`. |
| `VisibilitySolver` | `thengine/view/VisibilitySolver.h` | `Current` | Static 2D radial visibility-polygon solver (`calculateVisibility`). |
| `LineSegment`, `VisibilityPolygon` | `thengine/view/VisibilityTypes.h` | `Current` | Input and output data types for 2D visibility computation. |
| `Camera3D` | `thengine/view/Camera3D.h` | `[[deprecated]]` | Legacy 3D camera for `Renderer3D`. Replacement: `g3d::Camera3D`. |
