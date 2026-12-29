# Rigid animation and AnimBox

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
Space pauses both. This scene requires Vulkan and skinned.vert.spv. A DXIL
variant is not supplied yet. The other three scenes remain available without it.

See animbox/src/FishDemo.h for setup and drawing. Load once with
`animation::loadSkinnedModel("assets/models/fish.gltf")`. This uses the global
VFS by default, or accepts an explicit VFS. Package the relative buffer beside
the model. Include both files and the shader binaries in the asset manifest.

* One indexed triangle primitive, one mesh instance and one skin. Up to 4096
  TRS nodes, 64 joints, four influences per vertex. Node IDs are reordered
  parent first internally. The mesh placement comes from the joint hierarchy
  and inverse bind matrices. Apply the instance transform separately.
* glTF 2.0 JSON with one relative external binary buffer, or GLB 2.0 with
  JSON and BIN chunks. Use simple relative paths without percent escapes.
  No data URIs, sparse accessors, required extensions or morph targets.
* FLOAT POSITION, NORMAL, WEIGHTS_0, unsigned byte/short JOINTS_0 and
  unsigned byte/short/int indices. Weights are normalized on import.
  Only baseColorFactor is read from the material. Textures and other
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

Run `ctest --test-dir build -R skin` for the CPU import and pose tests.
To validate a packaged AnimBox build, run
`build/engine/thengine_skin_tests animbox/assets build/animbox/paks/core.pak`.
