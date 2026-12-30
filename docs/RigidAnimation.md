# Animation, skinned models and AnimBox

[API index](API/README.md) · [3D rendering API](API/Rendering3D.md)

Build the standalone demo from the repository root with CMake and a C++20 compiler.

```sh
cmake -S . -B build -DBUILD_ANIMBOX=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target animbox
./build/animbox/animbox
```

The landing gear opens on startup. Press G during motion to reverse from the current
pose, or at an endpoint to travel back. Space pauses the gear while the hull keeps
moving. Escape exits. BUILD_ANIMBOX defaults to off in embedded builds.

## Using the engine API

Include `thengine/animation/RigidAnimation.h`. Create a clip once and share it
between ships. Each player owns its own time and preallocated pose and matrix buffers.

```cpp
using namespace thengine;
using namespace thengine::animation;
Part door;
door.pivot = {-0.5f, 0, 0};
door.rotations = {{0, Quaternion::identity()},
                  {1, Quaternion::fromAxisAngle({0, 1, 0}, 1.57f)}};
auto clip = std::make_shared<RigidClip>(1, std::vector<Part>{door});
RigidPlayer player(clip);

// Each frame, before drawing
player.advance(dt);
auto world = player.resolve(shipWorld);
meshRenderer.drawMesh(doorMesh, world[0], material);
```

Times are seconds. Set speed to a signed multiplier, paused to freeze playback,
or call seek directly even when paused. Playback clamps at both ends by default.
With loop enabled, seek and advance wrap into [0, duration). Match the first
and last poses for a seamless loop.

A parent must precede its children. Use -1 for a root. Each matrix is
parent × T(position + pivot) × rotation × scale × T(-pivot).
Each channel uses rest values when empty and holds the nearest endpoint outside
its keyed interval. Position and scale interpolate linearly. Rotation uses
shortest-path quaternion interpolation. Invalid parent order, duration, key
order, values or buffer sizes raise std::invalid_argument.

For procedural motion, edit player.local() after advance and before resolve.
Sampling overwrites those edits. Alternatively call clip->resolve(local, world,
root) directly with one pose and one output matrix per part. Player spans borrow
the player's buffers and the next evaluation updates their contents.

## Inverse kinematics

Tab cycles through the original gear, slope contact (--legs) and a tracking
arm (--arm). Space freezes motion. G reverses the original gear only.

Include `thengine/animation/InverseKinematics.h`. After sampling the pose,
supply joint centers in a common coordinate frame, including the end effector.
Use separate, non-overlapping input and output buffers of the same size.
The first point stays fixed. Use finite inputs and links longer than 1e-6.
The return value is the remaining target distance in scene units.

- solveTwoBone uses three points. Set pole to a direction towards the desired elbow.
- solveFabrik uses repeated backward and forward passes. The pole starts the
  bend when the chain is collinear. Iterations cap the work even for unreachable
  goals. Tolerance applies before blending.
- Set weight between zero (unchanged input) and one (full solution).
  Optional maxBend contains one angle in radians per interior joint, from
  zero (straight) to pi (unrestricted). These are cone limits, not hinge axes.

The caller maps solved segments to mesh orientations and uses the terrain normal
for the contact pad. See animbox/src/IKDemo.h for both examples.

## Skinned glTF models (TASK-284)

Run `./build/animbox/animbox --fish` or press Tab three times. The upper
cyan fish plays Cruise (2 seconds), the orange fish plays Sprint (0.8 seconds).
Space pauses both. This scene requires skinned.vert. Its DXIL and WGSL variants are supplied. Backend-specific rendering still needs runtime verification; the original fish test did not verify D3D12. The other scenes work without it.

See animbox/src/FishDemo.h for setup and drawing. Load once with
`animation::loadSkinnedModel("assets/models/fish.gltf")`. This uses the global
VFS by default, or accepts an explicit VFS. Package the relative buffer beside
the model. Include both files and the shader binaries in the asset manifest.

* Indexed triangles in any number of meshes and primitives, and at most one
  skin. Up to 4096 TRS nodes, 64 joints, four influences per vertex. Node IDs are reordered
  parent first internally. The mesh placement comes from the joint hierarchy
  and inverse bind matrices. Apply the instance transform separately.
* glTF 2.0 JSON with one relative external binary buffer, or GLB 2.0 with
  JSON and BIN chunks. Use simple relative paths without percent escapes.
  No data URIs, sparse accessors or required extensions. Morph targets are
  ignored: the base shape is drawn.
* FLOAT POSITION and NORMAL, float or normalized integer WEIGHTS_0 and
  texture coordinates, unsigned byte/short JOINTS_0 and unsigned
  byte/short/int indices. Weights are normalized on import.
  baseColorFactor and baseColorTexture are read from the material. Other
  material properties are ignored. FishDemo overrides the tint per instance.
* LINEAR translation, rotation and scale channels. Use unique clip names.
  Unnamed clips receive generated names. @rest is reserved for the node rest pose.
  Use one RigidPlayer per instance, call advance and resolve, then compute
  the palette from the resolved nodes with SkinnedModel::palette.
* Upload the mesh once. The skinned vertex shader interprets localPos.x
  as a packed 24-bit integer and the color channels as weights. Use the
  skinned pipeline only. Vertex uniform slot 2 holds 64 column-major matrices
  (4096 bytes). The renderer snapshots each palette when drawing. Animated
  bounds can exceed rest bounds, so this example disables frustum culling.

### Textures and several meshes (TASK-310)

Run `./build/animbox/animbox --robot` or press Tab five times. Two textured
robots share one model, the second one tinted. Press G to hand the sword over.
The floor is a still model without a skin, with a repeating texture in its own
PNG file. See animbox/src/RobotDemo.h. tools/make_robot_glb.py and
tools/make_floor_gltf.py write the models.

```cpp
auto model = animation::loadSkinnedModel("assets/models/robot.glb");
auto pipelines = g3d::SkinnedPipelines3D::create(renderer, meshes); // Once for all models.
auto body = g3d::SkinnedMesh3D::create(renderer, model);            // Once per model.

// Each instance, between begin() and end()
model.palette(player.resolve(), palette);
body->draw(meshes, pipelines, world, palette);
```

* `SkinnedModel::parts` lists the primitives by node name, with their colour and
  texture. `vertices` and `indices` hold all of them together, so code that
  draws a model with one mesh and one colour works as before.
* SkinnedMesh3D joins the parts that share a colour and a texture into one draw.
  Each draw copies the 4096 byte palette into the renderer's uniform arena,
  which has 1024 bytes per unit of MeshRenderer3D's initialQueueCapacity (64
  skinned draws at the default 256). Raise the CPU arena capacity when needed, but also respect the GPU backend budget. On the current SDL WebGPU backend, the 1 MiB per-slot arena can hold at most 256 of these palettes even before reserving headroom; use LOD or instancing for crowds. See [WebGPU performance](Web.md#mobile-rendering-and-performance).
* `Options::include` picks parts by name. Character packs can carry every
  weapon in one model: upload the body and each item as separate meshes, share
  the textures with `Options::shareTextures`, and draw them with one palette.
* A mesh without a skin follows the nearest bone above it. If an animated node
  other than a bone lies between, that node takes one of the 64 joints. A model
  without any skin loads the same way.
* The texture is a PNG or JPEG inside the GLB, or a file beside the model with a
  simple relative path. List the file in the asset manifest. A texture that
  cannot be read is logged, and the part keeps its plain colour.
* The sampler's magFilter and wrapS choose nearest or linear filtering and
  repeat or clamp for both axes. Mipmaps are always made. Colours are used as
  stored, without sRGB conversion, like every other texture in the engine.
* Packs such as KayKit keep the animations in files of their own. After loading
  the character, call `loadClips(model, "assets/models/Rig_Medium_General.glb")`
  for each file. Tracks find their bones by name.
* To hang a separately loaded weapon from a bone, draw it with the character's
  world matrix times the resolved pose of `model.node("handslot.r")`. Pose
  indices follow `model.nodes`, not the joint order.
* Not supported: normal, metallic, roughness, occlusion and emissive maps, alpha
  modes, and KHR_texture_transform. Alpha is not tested or blended.
* mesh3d_textured.frag also works with mesh3d.vert, for a static Mesh3D that
  keeps its texture coordinates in Vertex3D::localPos.xy.

Run `ctest --test-dir build -R skin` for the CPU import and pose tests.
To validate a packaged AnimBox build, run
`build/engine/thengine_skin_tests animbox/assets build/animbox/paks/core.pak`.

## Mixing animation (TASK-285)

Run `./build/animbox/animbox --turret` or cycle with Tab. The blue carriage
moves along a rail. Press G to fade to the opposite travel clip over 0.7 seconds.
Press G again mid-transition to interrupt. The turret tracks the red sphere
while the barrel recoils automatically. Space pauses the whole scene.

Include `thengine/animation/PoseMixer.h`. Construct PoseMixer once from the
initial local pose. Supply poses in the same part order and hierarchy. Clip
players keep their own clocks. To switch, call startFade(seconds) once and
advance both players while fading. A zero duration switches on the next update.

```cpp
mixer.update(dt, current.local(), next.local());
mixer.apply(aim, {1, jointMask});
mixer.apply(recoil, {strength, barrelMask, reference});
rig.resolve(mixer.local(), world, shipWorld);
```

After the update that finishes a fade, promote the target player to current
for subsequent frames. Without a pending fade only the source is sampled by
the mixer. Both clips move during a normal smoothstep fade. Interrupting a
fade snapshots the last blended base before layers, then fades from that
snapshot towards the new target. Reapply layers every frame in call order.

Each part receives the layer weight times its mask value (both clamped to
0–1). An empty mask includes all parts. Override interpolates translation
and scale linearly and uses shortest-arc quaternion slerp. Supplying a
reference switches to additive mode. Translation and scale add the weighted
difference. For local rotations the operation is
`base * slerp(identity, inverse(reference) * layer, weight)`.

Use applyLayer directly for standalone poses. For IK, resolve the mixed local
pose to joint centers, solve in a common frame, then apply the solved joint
orientations before final world or skin palette evaluation. The caller owns
the conversion from joint positions to rig-specific rotations.

## Animation state machines (TASK-286)

Start AnimBox without arguments. The first scene uses the four states in
`animbox/src/GearGraph.h`. The initial deployment request takes Stowed to
Opening and then Extended. Press G to retract via Closing. Press G halfway
through either movement to reverse at the same clip time. Space pauses the
gear. G while paused changes the requested position for the next unpaused step.

Include `thengine/animation/AnimationMachine.h`. Share a const AnimationGraph
across instances. Each AnimationMachine owns its clock, pose buffers, Boolean
parameters and pending events. State indices follow declaration order. All
clips must use the same part order, pivots and hierarchy. Construction checks
part counts, state indices, input slots and timing values.

```cpp
// Construct once per ship. The game decides whether deployment is allowed.
thengine::animation::AnimationMachine gear(sharedGraph);
gear.setParameter(0, deploymentAllowed && requested);
if (!gear.advance(dt)) reportTransitionCycle();
auto transforms = gear.resolve(shipWorld);
```

- A positive speed starts at zero, a negative speed at clip end. Zero holds
  holdPhase in [0,1]. Looping and held states never signal Finished.
- ParameterOn and ParameterOff test persistent Boolean slots. fire(id) queues
  an Event bit. Repeated fires coalesce. A selected event is consumed once.
  Unused events expire after the next unpaused advance, including advance(0).
- Conditions are checked before moving and at clip boundaries. Higher priority
  wins, then earlier declaration. Unused seconds carry into the next state.
  After 64 transitions in one call a further transition returns false, keeping
  the last pose and discarding the remaining time. Check this return value.
- preservePhase copies normalized clip time. Use it with zero fade for exact
  reversal of a shared clip. A positive fade blends from a snapshot of the
  last base pose into the moving destination. Interruptions restart from the
  current blend. Apply additional layers or IK to local() after advance and
  before resolve. These edits are separate from the transition snapshot.
