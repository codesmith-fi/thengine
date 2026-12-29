# Graphics 3D (`namespace thengine::g3d`)

Back to: [API Index](README.md)

**Shared 3D Conventions:**
- Right-handed coordinate system: `+X` right, `+Y` up, **`-Z` forward**.
- **SDL3 GPU `[0, 1]` + Reversed-Z** (`D32_FLOAT`, `clear_depth = 0.0`, `near → 1.0`, `far/∞ → 0.0`, `DepthCompareOp3D::Greater`).
- **Camera-Relative Rendering (Floating Origin):** subtract `camera.position` on the CPU at large astronomical distances to eliminate `float32` vertex jitter.
- **Zero-Allocation Frame Loop:** draw queues, instance buffers, light lists, UBO staging, and terrain leaves are all pre-allocated.

---

## Camera, Frustum & Geometry

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `Camera3D` | `thengine/graphics3d/Camera3D.h` | `Current` | Quaternion-based 3D camera with Reversed-Z and Infinite Reversed-Z projections. |
| `Frustum3D` | `thengine/graphics3d/Frustum3D.h` | `Current` | 6-plane view frustum for CPU bounding-sphere culling. |
| `Vertex3D` | `thengine/graphics3d/Vertex3D.h` | `Current` | Tightly packed 52-byte 3D vertex (`position`, `normal`, `localPos`, linear RGBA). |
| `Mesh3D` | `thengine/graphics3d/Mesh3D.h` | `Current` | RAII GPU-backed indexed 3D mesh with local `boundingRadius`. |
| `MeshData3D`, `MeshBuilder3D`, `Primitives3D` | `thengine/graphics3d/Primitives3D.h` | `Current` | CPU mesh assembly and procedural primitives (`createCube`, `createIcosphere`, `createCylinder`, `createCone`). |

### Essential Methods & Constraints

- **`Camera3D`**: `position`, `orientation`; `setPerspective(fovY, aspect, nearZ, farZ)`, `setAspect`, `setInfiniteFarPlane(bool)`, `lookAt(target, worldUp)`, `right/up/forward()`, `getViewMatrix`, `getCameraRelativeViewMatrix`, `getProjectionMatrixZeroToOne`, `getProjectionMatrixReversedZ`, `getProjectionMatrixInfiniteReversedZ`, `getViewProjectionMatrix`, `getCameraRelativeViewProjectionReversedZ`, `projectWorldToNdc`, `projectRelativeToNdc`.
- **`Frustum3D`**: `Frustum3D::fromViewProjectionReversedZ(vp)`, `intersectsSphere(center, radius)` (handles infinite far planes cleanly).
- **`Mesh3D`**: `Mesh3D::create(renderer, vertices, indices)` (uploads to GPU once at creation), `isUploaded()`, `vertexCount()`, `indexCount()`, `boundingRadius()`.
- **`MeshBuilder3D`**: `clear()`, `append(part, transform/TRS, tint)`, `build(renderer)`.

---

## Rendering, Lighting & Instancing

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `MeshRenderer3D` | `thengine/graphics3d/MeshRenderer3D.h` | `Current` | Isolated GPU 3D renderer with sorted draw queue, instancing, and Reversed-Z depth. |
| `Pipeline3D`, `PipelineOptions3D` | `thengine/graphics3d/MeshRenderer3D.h` | `Current` | RAII 3D graphics pipeline and state options (`CullMode3D`, `PrimitiveTopology3D`, `DepthCompareOp3D`, `BlendMode`, `instanced`). |
| `StarLight3D`, `Material3D` | `thengine/graphics3d/MeshRenderer3D.h` | `Current` | Primary + optional binary companion stellar light + sky bounce (`StarLight3D`) and surface material (`Material3D`). |
| `SkinnedMesh3D`, `SkinnedPipelines3D` | `thengine/graphics3d/SkinnedMesh3D.h` | `Current` | Uploads and draws a `SkinnedModel` with its parts and base colour textures. See [RigidAnimation.md](../RigidAnimation.md). |
| `Light3D`, `LightFrame3D`, `LightType3D` | `thengine/graphics3d/Light3D.h` | `Current` | Dynamic POD lights (`Global`, `Point`, `Cone`, up to `kMaxLights3D = 8`). |
| `InstanceBatch3D`, `MeshInstance3D`, `MeshInstanceGPU` | `thengine/graphics3d/InstanceBatch3D.h` | `Current` | Zero-alloc instance packer (`kMaxMeshInstances3D = 1024`, 80 B/instance in GPU slot 1). |

### Essential Methods & Constraints

- **`MeshRenderer3D`**:
  - Setup: `createPipeline(vert, frag, options)`, `setStarLight`, `clearLights`/`addLight`, `setSceneTime`, `setFrustumCullingEnabled`, `frustum()`, `cameraPosition()`.
  - Frame: `begin(camera, clearColor=true, clearDepth=true)`, `drawMesh(...)`, `drawMeshCameraRelative(...)`, `drawMeshInstanced(...)`, `drawFullscreen(...)`, `end()`.
  - Stats: `lastDrawCount`, `lastCulledCount`, `lastPipelineSwitches`, `lastTextureBinds`, `lastUniformPushes`.
  - **Uniform slots & stages:** Scene UBO on slot `0`, Object/Material on slot `1` (extra frag UBO defaults to slot `2`). Stage sorting: `0=Opaque` (pipeline/mesh/front-to-back) → `1=Skybox` → `2=Alpha3D` → `3=Additive3D` → `4=FullscreenOverlay`. Caller must keep `mesh`, `pipeline`, and `texture` alive until `end()`.
- **`Light3D`**: helpers `makeGlobalLight`, `makePointLight`, `makeConeLight`, `lightDistanceAttenuation`, `lightVolumeVisible`, `tryAddVisibleLight`, `lightConeFactor`. `cameraRelative = true` avoids AU-scale `float32` precision loss.

---

## Terrain, 3D Particles & Starfield

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `CubeSphereQuadtree` | `thengine/graphics3d/CubeSphereQuadtree.h` | `Current` | Zero-alloc 6-face planetary terrain quadtree LOD (`kMaxLeaves = 2048`, `kMaxSupportedDepth = 16`). |
| `CubeSphereLODParams`, `CubeSpherePatch`, `TerrainPatchVertUBO` | `thengine/graphics3d/CubeSphereQuadtree.h` | `Current` | `double`-precision LOD parameters, leaf patch data, and 256-byte `std140` vertex UBO (`set=1, binding=1`). |
| `ParticleSystem3D` | `thengine/graphics3d/ParticleSystem3D.h` | `Current` | Zero-alloc GPU-instanced 3D particle engine (`kMaxEffects = 16`, default pool `2048`). |
| `ParticleEffect3D`, `ParticleEmitter3D`, `ParticleEmitterDesc3D`, `Particle3D` | `thengine/graphics3d/ParticleSystem3D.h` | `Current` | Effect group (up to 8 emitters), orient modes (`BillboardCamera`, `AlignVelocity`, `WorldFixed`), and particle POD. |
| `Starfield3D`, `StarfieldConfig3D` | `thengine/graphics3d/Starfield3D.h` | `Current` | GPU-driven 3D space dust/star streak volume rendered in a single `LINELIST` draw call. |

### Essential Methods & Constraints

- **`CubeSphereQuadtree`**: `createPatchGridMesh(renderer, gridResolution=32)` (upload once at init), `update(params)`, `refreshLeafCameraRelative(params)`, `enforceRestrictedNeighborBalance(params)` (2:1 neighbor balance), `fillPatchVertexUBO(...)`, `leafCount()`, `leaves()`.
- **`ParticleSystem3D`**: `acquireEffect`/`releaseEffect`, `shiftEffectParticles(effect, delta)` (for floating-origin shifts), `update(dt, forceAt, forceCtx)`, `draw(MeshRenderer3D&, cameraOrientation)` (must be called inside `begin`/`end`).
- **`Starfield3D`**: `Starfield3D(renderer, meshRenderer, config)`, `isReady()`, `draw(meshRenderer, cameraWorldPos, shipVelocity)` (zero per-frame CPU allocations; `depthWrite = false`, additive blend).
