# Physics, navigation and math

[API index](README.md) · [Architecture](../Architecture.md)

These building blocks are independent of SDL. Use seconds for time steps,
radians for rotations, and consistent game-defined world units. Bound dt and
catch-up iterations. Do not put game-specific movement or rules in the engine
when they can be expressed using its existing API.

## 2D physics (namespace thengine)

- [PhysicsBody2D.h](../../engine/include/thengine/physics/PhysicsBody2D.h):
  state (position, velocity, mass, rotation, friction, etc.), `setMass`,
  `integrate(dt)`, `applyImpulse` and submersion bookkeeping.
- [Collision2D.h](../../engine/include/thengine/physics/Collision2D.h):
  `checkCircleCircle`, `checkCircleAABB`, `checkCircleOBB`,
  `pointInPolygon`, `resolveCollision`. Normal conventions are documented
  per shape pair; penetration depth is positive. Detection and resolution
  are separate, allowing the game to decide which contacts to resolve.
- [SoftBody2D.h](../../engine/include/thengine/physics/SoftBody2D.h):
  nodes/springs, gravity/impulses, explosions, wall/circle interactions,
  center of mass and update.
- [ParticleFluid2D.h](../../engine/include/thengine/physics/ParticleFluid2D.h):
  Verlet prediction and PBD separation, `spawnBurst`, `update`, `render`,
  wall and circle/OBB obstacle snapshots. Default cap 4,000 particles.
  Optional `FluidObstacle::markBody` accumulates submersion contacts; the fluid
  collision routine itself does not apply impulses to that body. Call the body's applyFluidBuoyancy after contact accumulation if needed. Tune the
  solver iterations, damping, friction and buoyancy for your units.
- [WarpGrid.h](../../engine/include/thengine/physics/WarpGrid.h):
  interactive spring grid; gravitational wells, explosions/implosions, update,
  reset/pin/settle regions and vector rendering.

The 2D APIs are building blocks rather than an automatic scene-wide physics
world. Be aware that the legacy particle effect `graphics/Particle.h` and the
fluid header both define a `thengine::Particle`; do not combine those
incompatible definitions in one translation unit.

## 3D physics (namespace thengine::p3d)

`RigidBody3D` exposes position/orientation, velocities, mass and inertia,
local/world forces, torques, impulses, flight assist, integration and
`getModelMatrix`. `PhysicsWorld3D` owns its containers but borrows body
pointers; keep registered bodies alive and unregister before destruction.
Pre-reserve sufficient body, gravity-source and contact capacity.

```cpp
thengine::p3d::RigidBody3D ship;
ship.setMass(10.0f);
ship.setSolidSphereInertia(1.0f);
thengine::p3d::PhysicsWorld3D world(128, 16, 128);
world.addBody(&ship);
// On each fixed simulation step:
ship.addLocalForce({0, 0, -20});
world.step(1.0f / 60.0f);
// world.lastContacts() describes the latest step.
// Remove the body before its lifetime ends:
world.removeBody(&ship);
```

`PhysicsWorld3D::step` applies softened point-mass gravity from
`GravitySource3D`, integrates, detects and resolves sphere–sphere collisions
and records `ContactEvent3D`. `Collision3D.h` exposes contact manifolds and
lower-level collision helpers. This is not a general triangle-mesh rigid
body solver. Inspect the header for current shape support.

## Navigation and math

- `Pathfinder` takes an `INavigableMap` implementation, supports path finding
  by `PathfindingMethod`, Bresenham lines and line of sight. Returned paths are
  vectors; schedule searches away from a render hot path.
- `Vector2`, `Vector3`, `Rectangle`, `Color`: basic geometry and color.
- `Matrix4` (2D transform path) and `Matrix4x4` (3D matrices), `Quaternion`
  and `Math.h`: transforms, interpolation and math helpers. Use the
  matrix type expected by the renderer; do not assume camera-space and
  world-space matrices are interchangeable.

See [Linkotähti](../../linkotahti/README.md) and [VectorBox](../../vectorbox/)
for 2D examples; [Öttiäiset](../../ottiaiset/README.md) intentionally keeps
its ecosystem rules in a separate SDL-free simulation.
