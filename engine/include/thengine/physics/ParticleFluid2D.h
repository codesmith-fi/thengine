#pragma once

#include "thengine/physics/PhysicsBody2D.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Rectangle.h"
#include "thengine/primitives/Vector2.h"

#include <cstddef>
#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

namespace thengine {

class VectorBatch;

/** Verlet / PBD fluid particle. */
struct Particle {
  Vector2 position;
  Vector2 oldPosition;
  Vector2 velocity;
  Color color;
  float radius = 3.0f;
  /** Settled particle: skips Verlet/gravity until woken. */
  bool isSleeping = false;
  /** Accrues while |v|² below sleep threshold; sleep when ≥ timeToSleep. */
  float sleepTimer = 0.0f;
};

/**
 * Circle or oriented-box obstacle for particle contacts.
 * If `radius` > 0 the obstacle is a circle; otherwise an OBB using
 * halfWidth / halfHeight and rotation (radians).
 *
 * markBody: optional non-owning pointer into the live PhysicsBody2D that this
 * snapshot represents. When set, collideObstacles accumulates submerged
 * particle contacts on it (one-way; no impulses). Leave null for static
 * geometry (funnel slabs, walls).
 */
struct FluidObstacle {
  Vector2 position;
  float rotation = 0.0f;
  float radius = 0.0f;
  float halfWidth = 0.0f;
  float halfHeight = 0.0f;
  PhysicsBody2D *markBody = nullptr;
};

/**
 * Lightweight 2D particle fluid (Verlet predict + PBD separation).
 * SDL-free. Spatial hash cell size = 2 * particleRadius.
 *
 * gravity: +Y down magnitude (vectorbox may sync from arena gravity.y).
 * friction: ~0 fluid, ~0.3–0.5 sand stacking via tangent damping.
 */
class ParticleFluid2D {
public:
  std::vector<Particle> particles;

  float gravity = 980.0f;
  float particleRadius = 3.0f;
  float friction = 0.05f;
  int solverIterations = 2;
  /** Hard cap; spawnBurst clamps so FPS stays usable. */
  std::size_t maxParticles = 4000;
  /**
   * Archimedes force per contacting particle. ~8 at arena g≈220 keeps light
   * bodies floating/settling without launching; scale with gravity if needed.
   */
  float buoyancyPerParticle = 8.0f;
  /**
   * Scales PBD separation push (1 = default fluid). Sand packs want ~0.35–0.5
   * so grains can rest nearly touching without exploding apart.
   */
  float separationScale = 1.0f;
  /**
   * Multiplies velocity after each integration step (1 = no drag).
   * Sand: ~0.85–0.90 kills bounce energy into a dense pile.
   */
  float velocityDamping = 1.0f;

  void clear();

  /**
   * Spawn up to `count` particles in a disk around `origin` (respects
   * maxParticles). Default burst size for demos: 1000.
   * Candidates overlapping `avoidObstacles` are skipped (free-space only).
   * Each accepted sample gets an extra ±2 px jitter so coords never stack.
   */
  void spawnBurst(Vector2 origin, int count, Color color,
                  float spreadRadius = 40.0f,
                  Vector2 initialVelocity = Vector2(0.0f, 0.0f),
                  std::span<const FluidObstacle> avoidObstacles = {});

  /**
   * Predict → constraint iterations (particle / bodies / walls) →
   * vel = (pos - oldPos) / dt. Soft bodies skipped (v1).
   */
  void update(float dt, std::span<const FluidObstacle> obstacles,
              std::span<const Rectangle> walls);

  /**
   * Circle-body convenience: pairs `bodies[i]` with `radii[i]` (min length).
   */
  void update(float dt, std::span<const PhysicsBody2D> bodies,
              std::span<const float> radii, std::span<const Rectangle> walls);

  void render(VectorBatch &batch) const;

private:
  using CellKey = std::int64_t;

  std::unordered_map<CellKey, std::vector<int>> m_hash;
  std::vector<FluidObstacle> m_scratchObstacles;

  /** Playable AABB derived from wall frame (valid when m_hasBounds). */
  float m_boundMinX = 0.0f;
  float m_boundMinY = 0.0f;
  float m_boundMaxX = 0.0f;
  float m_boundMaxY = 0.0f;
  bool m_hasBounds = false;

  void rebuildHash();
  void collideParticles();
  /**
   * One-way particle projection only — never impulses or torques bodies.
   * When accumulateSubmersion is true and obstacle.markBody is set, increments
   * that body's submergedParticleCount / submergedCenterSum on contact.
   * update() enables this on the first solver iteration (before push-out).
   */
  void collideObstacles(std::span<const FluidObstacle> obstacles,
                        bool accumulateSubmersion = false);
  void collideWalls(std::span<const Rectangle> walls);
  void updateArenaBounds(std::span<const Rectangle> walls);
  void clampToArena();
  void sanitizeParticles();
  [[nodiscard]] static bool overlapsObstacle(const Vector2 &pos, float radius,
                                             const FluidObstacle &obs) noexcept;

  [[nodiscard]] static CellKey cellKey(int cx, int cy) noexcept;
  [[nodiscard]] float cellSize() const noexcept;
};

} // namespace thengine
