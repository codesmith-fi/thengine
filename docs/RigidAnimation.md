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
