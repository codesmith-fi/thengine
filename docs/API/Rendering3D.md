# 3D rendering and animation

[API index](README.md) · [Architecture](../Architecture.md) · [Animation guide](../RigidAnimation.md)

Use the modern `thengine::g3d` namespace. The older
`thengine::Renderer3D` and `thengine::Camera3D` are deprecated compatibility
APIs, not the recommended renderer for new 3D applications.

## Meshes and scene submission

- `Mesh3D::create(renderer, vertices, indices)` uploads a static indexed
  mesh. Check pointer and `isUploaded()`. Retain the mesh across frames.
- `Primitives3D::createCube/createIcosphere/createCylinder/createCone` produce
  CPU `MeshData3D`. `MeshBuilder3D::append/build` composes primitives.
- `g3d::Camera3D` has position/orientation, perspective/aspect, `lookAt`,
  view/projection matrices (including Reversed-Z/infinite variants) and
  projection to NDC. Right-handed world (+X right, +Y up, -Z forward),
  zero-to-one depth; opt into infinite Reversed-Z with setInfiniteFarPlane.
  Use finite inputs and positive aspect/near plane.
- `MeshRenderer3D::begin(camera, clearColor, clearDepth)` starts a queued
  scene, `drawMesh` queues a draw, `end` submits it. Check begin's bool result.
  Call inside the renderer's acquired frame.
- `PipelineOptions3D`, `Pipeline3D`, `Material3D`, `StarLight3D`,
  `Light3D`/ `LightFrame3D` configure pipelines, blending, depth/culling,
  lighting and per-object appearance. The dynamic light limit is kMaxLights3D = 8;
  use `createPipeline` during loading.

```cpp
// Load once:
auto data = thengine::g3d::Primitives3D::createCube();
auto mesh = thengine::g3d::Mesh3D::create(renderer,
    std::move(data.vertices), std::move(data.indices));
thengine::g3d::MeshRenderer3D meshes(renderer, 256);
thengine::g3d::Camera3D camera;
camera.setPerspective(0.9f, 16.0f / 9.0f, 0.1f, 1000.0f);
camera.position = {0, 0, 5};
camera.lookAt({0, 0, 0});

// Each render, update camera aspect to match the active target:
if (mesh && meshes.begin(camera)) {
    meshes.drawMesh(*mesh, thengine::Matrix4x4::identity());
    meshes.end();
}
```

The complete draw queue contract is in
[MeshRenderer3D.h](../../engine/include/thengine/graphics3d/MeshRenderer3D.h).
Meshes, custom pipelines and texture pointers must survive until end().
Custom uniform payloads are copied immediately into a bounded preallocated
arena, so stack-local uniform structs are safe. Do not retain references to
stack data in deferred game code.

`drawMeshCameraRelative` takes an already camera-relative model transform;
use it when subtracting double-precision world/camera positions before
converting to float. Avoid subtracting the camera twice.
`drawFullscreen` queues vertexless sky/overlay geometry in the 3D pass.
`setSceneTime`, `setStarLight`, `clearLights`, `addLight`, culling controls
and last-draw statistics help tune the scene and diagnose excessive batches.

## Throughput and LOD

`Frustum3D` provides sphere culling. `InstanceBatch3D` buffers
`MeshInstance3D` records (model + tint); call `tryPush` and flush chunks using
`drawMeshInstanced`, with an instanced pipeline. The per-call limit is
`kMaxMeshInstances3D = 1024`. Pre-cull instances; staging has finite capacity
even if calls are divided into chunks.

`CubeSphereQuadtree` selects planet surface patches using
`CubeSphereLODParams`, supports neighbor balancing and camera-relative leaf
refresh. `Starfield3D` supplies configurable background/star/dust rendering.
`ParticleSystem3D` uses pooled particle effects, emitter descriptions,
orientation modes and optional force callbacks; update and draw using the
renderer, then release effects to the pool.

Reversed-Z, camera-relative rendering, batching and render stages are built
into the modern renderer. See [Architecture](../Architecture.md) for precise
performance rules and [Web](../Web.md) for the current browser uniform budget.

## Animation: rigid, skeletal and IK

All animation types are under `thengine::animation`, except the GPU rendering
wrapper under `thengine::g3d`.

| API | Use |
| --- | --- |
| `Part`, `RigidClip`, `RigidPlayer` | Parent-before-child hierarchies, keyframed translation/rotation/scale, shared clips, per-instance positions and resolved matrices. |
| `PoseMixer` | Cross-fades, override/additive layers, masks; own playback state per animated instance. |
| `AnimationMachine` | State transitions, events, parameters, priorities and phase-preserving reversals. |
| `solveTwoBone`, `solveFabrik` | IK over separate input/output point spans; bounded iteration and optional bend limits. |
| `loadSkinnedModel`, `loadClips`, `SkinnedModel` | CPU glTF/GLB import via VFS; textures, parts, named nodes, clips, bind data. |
| `BonePalette`, `MaxBones = 64` | Per-instance skinning matrices (four weights per vertex). |
| `SkinnedPipelines3D::create`, `SkinnedMesh3D::create/draw` | Shared GPU pipelines and mesh resources; draw with per-instance palette and placement between begin/end. |

Model loading may throw on malformed/unsupported data; handle at load time.
`SkinnedModel::node(name)` identifies a resolved node for an attachment,
and `palette(pose, output)` builds the skin matrices. Upload once; share
models and pipelines, not mutable per-instance playback/palette data.
`SkinnedMesh3D::Options` supports part filtering and texture sharing.
Animated bounds can exceed rest-pose bounds: the skinned wrapper skips its
rest-pose frustum culling, so provide conservative scene-level visibility
and detail policies for large populations.

[The full animation guide](../RigidAnimation.md) covers exact supported glTF
features, clip evaluation, state machines, blending and IK examples.
Working demos: [AnimBox](../../animbox/) and [Öttiäiset](../../ottiaiset/README.md).
