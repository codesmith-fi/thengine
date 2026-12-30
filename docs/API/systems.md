# Systems: Audio, Physics (2D & 3D), Networking & Navigation

Back to: [API Index](README.md)

---

## Audio

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `thengine::AudioSystem` | `thengine/AudioSystem.h` | `Current` | File/WAV-based audio mixer (SFX + music + time dilation, PIMPL). |
| `thengine::Sound` | `thengine/Sound.h` | `Current` | Loaded audio sample asset for `AudioSystem` (`load(path)`, `isValid()`). |
| `thengine::audio::AudioManager` | `thengine/audio/AudioManager.h` | `Current` (PCM core) / `Frozen` (sci-fi synthesizers) | Procedural SFX synthesizer and raw 16-bit mono PCM playback (48 kHz stereo, PIMPL). |
| `audio::synth` (oscillators, noise, filters, envelopes, PCM helpers) | `thengine/audio/Synth.h` | `Current` | Header-only, SDL-free DSP primitives for game-side sound recipes. |
| `LaserType`, `EngineSoundClass` | `thengine/audio/AudioManager.h` | `Frozen` | Game-specific weapon and engine audio enums for `AudioManager`. |

### Essential Methods & Constraints

- **`AudioSystem`**: `initialize`, `update(dt)`, `shutdown`, `playSound(shared_ptr<Sound>, vol=1.0f)`, `playMusic(shared_ptr<Sound>, loop=true, vol=0.5f)`, `stopMusic`, `isMusicPlaying`, `setMusicVolume/SfxVolume`, `setTimeDilation` (`[0.25, 1.0]`).
  - **Note:** volume is a `float` in **`[0.0f, 1.0f]`**; opens its own SDL audio device alongside `AudioManager`.
- **`audio::AudioManager`**:
  - Core (`Current`): `initialize`, `shutdown`, `isInitialized`, `stopAll`, `update(dt)`, `playBuffer(int16_t*, count, pan, clearStreams)`, `playBuffer(int16_t*, count, pan, gain, pitchRatio=1.0f, clearStreams=false)`, `worldToPan(...)`, `setSfxVolume`/`setMasterVolume`, `setTimeDilation` (`[0.25, 1.0]`).
  - Loop slots (`Current`, `kCustomLoopCount = 4`): `queueLoopSegment(slot, data, count, gain, pan)` each frame (returns `false` while enough is queued), `getLoopQueuedBytes`, `setLoopGain`, `stopLoop`, `stopAllLoops`, `setAmbientVolume`/`getAmbientVolume` (`0–100`, separate from SFX volume). `stopAll()` also stops them.
  - `Frozen` legacy synthesizers (do not add new game-specific synthesizers to the engine): `playLaser`, `playExplosion`, `playCollision`, `playShieldHit`/`Break`, `playTransfer*`, `playHudAlert*`, `playMiningDrillLoopSegment`, `playWarpDriveLoopSegment`, `playEngineHumLoopSegment`, `playNpcEngineLoopSegment` (`kNpcEngineSlotCount = 2`), `playStationHumLoopSegment`, `playWormholeHumLoopSegment`.
  - **Note:** volume is an integer **`0–100`** (different scale from `AudioSystem`); pan is `[-1, 1]`.
- **`audio::synth`**: `sine`, `triangle`, `saw`, `pulse` (phase in radians), `LfsrNoise`, `OnePoleLPF`/`HPF`/`Bandpass`, `expDecay`, `attackDecay`, `Adsr::level(t, gate)`, `fastTanh`, `constantPowerGains`, `floatToS16`, `mixInto`, `crossfadeLoop` (returns the shortened loop length).

---

## Physics 2D (`namespace thengine`, SDL-free)

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `PhysicsBody2D` | `thengine/physics/PhysicsBody2D.h` | `Current` (`health`/`tier` `Frozen`) | 2D rigid body with Euler integration, impulse response, and one-way buoyancy accumulators. |
| `Collision2D` | `thengine/physics/Collision2D.h` | `Current` | Static 2D overlap queries (Circle/AABB/OBB/Polygon) and impulse/friction collision resolver. |
| `ParticleFluid2D`, `Particle`, `FluidObstacle` | `thengine/physics/ParticleFluid2D.h` | `Current` | 2D Verlet + PBD particle fluid / granular sand simulator with spatial hashing (`maxParticles = 4000`). |
| `SoftBody2D`, `SoftNode`, `SoftSpring` | `thengine/physics/SoftBody2D.h` | `Current` | Mass-spring soft polygon (`createBox`, `createRegularPolygon`). |
| `WarpGrid`, `WarpGridNode` | `thengine/physics/WarpGrid.h` | `Current` | Reactive 2D mass-spring deformation lattice for gravity wells and explosions. |

### Essential Methods & Constraints

- **`PhysicsBody2D`**: `integrate(dt)`, `applyImpulse`, `setMass` (`<= 0` → static, `inverseMass = 0`), `clearSubmerged`, `applyFluidBuoyancy`. `+Y` down gravity; clamps `|ω| <= 30 rad/s`, `|v| <= 1500 px/s`. Legacy fields `health`, `maxHealth`, `tier`, `maxTier` are `Frozen` — keep new game state in game code.
- **`Collision2D`**: `checkCircleCircle`, `checkCircleAABB`, `checkCircleOBB`, `pointInPolygon`, `resolveCollision(a, b, normal, depth)`. Normals point from first shape to second (or AABB/OBB → circle).
- **`ParticleFluid2D`**: `clear`, `spawnBurst`, `update(dt, obstacles/bodies, walls)`, `render(VectorBatch&)`. One-way obstacle projection (accumulates submersion on `markBody`).
- **`SoftBody2D`**: `applyGravity`, `applyImpulseAll`, `explodeFrom`, `update(dt)`, `collideWalls`, `collideCircle`.
- **`WarpGrid`**: `rebuild`, `update(dt)`, `applyGravitationalWell`, `applyExplosion`, `applyImplosion`, `resetToRestPosition`, `pinToRestNear`, `settleWellNear`, `setGridAlpha`, `draw(VectorBatch&, color, thickness, cameraZoom)`.

---

## Physics 3D (`namespace thengine::p3d`)

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `RigidBody3D` | `thengine/physics3d/RigidBody3D.h` | `Current` | 6-DOF Newtonian 3D rigid body with quaternion orientation and flight-assist damping. |
| `ContactManifold3D`, `testSphereSphere`, `resolveCollision` | `thengine/physics3d/Collision3D.h` | `Current` | Sphere-sphere collision detection and impulse resolution (`noexcept`). |
| `PhysicsWorld3D`, `GravitySource3D`, `ContactEvent3D` | `thengine/physics3d/PhysicsWorld3D.h` | `Current` | Zero-alloc 3D physics world with point-mass gravity and sphere collisions. |

### Essential Methods & Constraints

- **Coordinate convention:** right-handed (`+X` right, `+Y` up, `-Z` forward — matches `thengine::g3d`).
- **`RigidBody3D`**: `setMass` (`<= 0` → static), `setInertia`/`setSolidSphereInertia`, `addForce`/`addLocalForce`, `addTorque`/`addLocalTorque`, `addImpulse`/`addLocalImpulse`, `applyFlightAssist`, `integrate(dt)`, `getModelMatrix`, `getCameraRelativeModelMatrix`.
- **`PhysicsWorld3D`**: `addBody`/`removeBody`/`clearBodies`, `addGravitySource`/`clearGravitySources`, `computeGravityAcceleration`, `step(dt)` (`noexcept`, zero heap allocations), `lastContacts()`.

---

## Networking (`namespace thengine::net`, umbrella: `thengine/net/Net.h`)

**Shared constraints:** zero-alloc hot path (fixed-size buffers), big-endian wire format, `noexcept`, `UdpEndpoint` uses host-order IPv4 address and port.

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `NetResult`, `NetMessageType`, `SessionState` | `thengine/net/NetTypes.h` | `Current` | Constants (`kMaxPacketSize=1200`, `kMaxSessions=16`, `kPacketMagic`, `kProtocolVersion=1`) and status enums. |
| `toNetwork16/32`, `fromNetwork16/32`, `floatToNetworkBits` | `thengine/net/NetEndian.h` | `Current` | Big-endian byte-order conversions (IEEE 754 `float`). |
| `NetStreamWriter`, `NetStreamReader` | `thengine/net/NetStream.h` | `Current` | Fixed-buffer binary serializers (`<<`/`>>`, `writeBytes`/`readBytes`, `writeFixedString`/`readFixedString`). |
| `NetPacketHeader`, `NetPacketBuffer` | `thengine/net/NetPacket.h` | `Current` | 20-byte wire header (`validate`, `type`), packet buffer, `beginPacket`/`finishPacket`/`readPacketHeader`, `sequenceIsNewer`. |
| `UdpEndpoint` | `thengine/net/UdpEndpoint.h` | `Current` | IPv4 endpoint (`loopback(port)`, `any(port)`). |
| `UdpSocket` | `thengine/net/UdpSocket.h` | `Current` | Non-blocking IPv4 UDP socket using caller-owned buffers (`open`, `bind`, `sendTo`, `recvFrom`, `close`). |
| `NetSession` | `thengine/net/NetSession.h` | `Current` | Peer session slot (`acceptIncoming(seq, tick)` drops duplicates and out-of-order older packets). |
| `SessionManager`, `SessionRole` | `thengine/net/SessionManager.h` | `Current` (`takeLastData` `[[deprecated]]`) | Multi-session UDP handshake, heartbeat, timeout, and 64-slot RX ring manager (one `update()` reads at most 64 datagrams). |

### Essential Methods (`SessionManager`)
- `setRole(Host|Client)`, `host(port)`, `connect(server, nowSec)`, `disconnect()`, `close()`, `update(nowSec)`, `sendData(...)`, `broadcastData(...)`, `sendHeartbeats(nowSec)`, `takeNextData(outSid, outReader)`, `handleDatagram(...)`, `activeSessionCount()`, `findSession(sid)`, `isConnected()`.

---

## Navigation (`namespace thengine`)

| Type | Header | Status | Purpose |
| --- | --- | --- | --- |
| `INavigableMap` | `thengine/navigation/Pathfinder.h` | `Current` | Abstract 2D grid map interface (`isWalkable(x, y)`, `getWidth()`, `getHeight()`). |
| `Pathfinder`, `PathfindingMethod` | `thengine/navigation/Pathfinder.h` | `Current` | 2D grid pathfinding (`AStar`, `DirectPriority`, `FleePriority`), Bresenham line, and line-of-sight (`findPath`, `getBresenhamLine`, `hasLineOfSight`). |
