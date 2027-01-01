# 2D rendering, effects and visibility

[API index](README.md) · [Architecture](../Architecture.md)

The renderer uses SDL_GPU behind SDL-free headers. Create draw helpers after
the renderer exists; batch drawing inside `Game::onRender`. Always balance
begin/end calls, including when switching between 2D and 3D.

## Sprites, vector geometry and camera

- [SpriteBatch.h](../../engine/include/thengine/graphics/SpriteBatch.h):
  `begin(effect, transformMatrix)`, draw textures/regions and text,
  `end()`/ `flush()`. Keep a shared texture/effect alive while queued.
- [VectorBatch.h](../../engine/include/thengine/graphics/VectorBatch.h):
  `begin(camera)`, draw lines, circles, rectangles, triangles, fills,
  polygons, particles and vector text (ASCII-style glyphs, not arbitrary Unicode), then `end()`. Coordinates are world
  positions under the supplied Camera2D.
- [Camera2D.h](../../engine/include/thengine/view/Camera2D.h):
  position, rotation, zoom, trauma/shake, `getTransform`, `worldToScreen`,
  `screenToWorld`. A camera at half the drawable width/height with zoom 1
  maps world coordinates to screen pixels for HUDs.
- [SpriteFont.h](../../engine/include/thengine/graphics/SpriteFont.h):
  rasterized TrueType glyph atlas, measurement and glyph lookup.
- [Texture.h](../../engine/include/thengine/graphics/Texture.h):
  GPU textures, width/height, filtering, render-target and memory-image creation (createFromRGBA, createFromImage, createFromPixels).
  Load normal asset textures through ContentManager.
- `Sprite`, `TextureRegion`, `Vertex`, `BlendMode`, `SpriteEffect`,
  `BasicEffect` and `PointLight` describe sprite data, pipelines and
  2D lighting.

Example (inside a render callback, `vectors` is a pre-created VectorBatch):

```cpp
int w = 0, h = 0;
getRenderer().getActiveTargetPixelSize(w, h);
if (w > 0 && h > 0) {
    thengine::Camera2D screen;
    screen.setPosition({w * 0.5f, h * 0.5f});
    vectors.begin(screen);
    vectors.fillRect({20, 20}, {220, 100}, {12, 24, 40, 255});
    vectors.drawLine({20, 20}, {220, 100}, 2.0f, {90, 220, 255, 255});
    vectors.end();
}
```

Use `Renderer::remainingVertexCapacity()` for unusually large custom batches.
The renderer reserves three frame-ring partitions of 600,000 vertices each;
do not assume flush permits unlimited geometry in one frame.

## Shaders, render targets and post-processing

[Shader.h](../../engine/include/thengine/graphics/Shader.h):
`Shader::loadFromFile(renderer, "assets/shaders/example.frag", samplers, ubos)`
selects the compiled backend-specific shader. Supply exact stage resource
counts for custom shaders. Native formats are SPIR-V and DXIL; the WebGPU
build uses WGSL. See [Web](../Web.md#shaders-and-assets).

[RenderTarget.h](../../engine/include/thengine/graphics/RenderTarget.h):
`RenderTarget::create(renderer, width, height)` exposes its texture through
`getTexture()`. Query active target dimensions, not the initial window size.
Create or resize resources outside normal per-object draw loops.

- `Renderer::setRenderTarget(texture)` changes drawing destination (nullptr =
  screen); the new destination clears on its first draw.
- `pushRenderTarget(texture)` / `popRenderTarget()` preserve the previous
  target's drawn contents and depth as documented by Renderer.h.
- `copyTextureToActiveColorTarget(src)` is a GPU-to-GPU copy, not a shader
  effect. Check its result. `flush()` submits queued 2D work.

[FullscreenPass.h](../../engine/include/thengine/graphics/FullscreenPass.h)
runs a custom fragment shader over the active target; create once and reuse.
Supports 1–4 textures and at most one uniform block, up to 4096 bytes.
Example with a two-sampler, one-UBO shader:

```cpp
auto frag = thengine::Shader::loadFromFile(renderer,
    "assets/shaders/example.frag", 2, 1);
auto pass = thengine::FullscreenPass::create(renderer, frag);
// After drawing to scene and mask, with a different active target:
if (pass) pass->draw({sceneTexture, maskTexture}, &params, sizeof(params));
```

Uniforms use std140 layout; fragment samplers are set 2, bindings 0..3;
the UBO is set 3, binding 0. Never sample the texture currently being written.
This is illustrative: the named shader and data are supplied by the game.

[ScreenEffect.h](../../engine/include/thengine/graphics/ScreenEffect.h)
puts a CRT tube, black and white film or green terminal look on whatever is
drawn between `begin(look, strength)` and `end(seconds)`, with
`PostProcessBloom` usable inside. It needs `shaders/screen_effect.frag` in the
game's assets. The build recompiles that shader when its source changes
(`cmake/ThengineShaders.cmake`); a game that copies the engine's assets should
make its copy target depend on `thengine_shaders`.

[PostProcessBloom.h](../../engine/include/thengine/graphics/PostProcessBloom.h)
wraps a scene with begin/end, configurable threshold, spread, intensity and
enable flags. It also exposes screen blur/fade, gravitational lensing,
black hole, binary celestial, neutron star and magnetar effects.
Draw sharp HUD elements after bloom. Effects consuming render targets increase
GPU memory and pixel cost; provide a low-quality or disabled option.

## Particles and visibility

`ParticleSystem` pools 2D particles; `emit`, `update`, `render`, `clear`
and active/capacity getters. `ParticleEffect` combines emitter clones;
`ParticleEmitter` has point, circle and line variants, ranges and one-shot
bursts. The legacy projected 3D path remains for existing callers; new 3D
applications should use [Rendering3D](Rendering3D.md).

`VisibilitySolver`, `IObstacleProvider`, `VisibilityTypes` and
`LightSource` implement 2D obstacle/line-of-sight and light visibility
building blocks. `WireframeProjector3D` draws projected vector lines rather
than a depth-buffered 3D mesh scene.

Examples: [sandbox](../../sandbox/), [vectorbox](../../vectorbox/) and
[Linkotähti](../../linkotahti/README.md).
