#pragma once

#include "thengine/physics/PhysicsBody2D.h"
#include "thengine/primitives/Rectangle.h"
#include "thengine/primitives/Vector2.h"

#include <cstddef>
#include <vector>

namespace thengine {

/** Point mass used by SoftBody2D. */
struct SoftNode {
  Vector2 position;
  Vector2 velocity;
  Vector2 force;
  float mass = 1.0f;
  float inverseMass = 1.0f;

  SoftNode() = default;
  SoftNode(Vector2 pos, float mass_);

  void setMass(float mass_);
  void integrate(float dt);
  void applyImpulse(const Vector2 &impulse);
};

/** Hookean spring between two SoftNode indices. */
struct SoftSpring {
  int i = 0;
  int j = 0;
  float restLength = 0.0f;
  float stiffness = 400.0f;
  float damping = 8.0f;
  bool edge = true; ///< Perimeter edge (vs internal brace / hub spoke).
};

/**
 * Soft polygon of point masses + Hookean springs (Glenz-style).
 * SDL-free. Perimeter edge springs plus internal structural springs
 * (box diagonals, or hub spokes for regular polygons).
 */
class SoftBody2D {
public:
  SoftBody2D() = default;

  std::vector<SoftNode> &nodes() { return m_nodes; }
  const std::vector<SoftNode> &nodes() const { return m_nodes; }

  std::vector<SoftSpring> &springs() { return m_springs; }
  const std::vector<SoftSpring> &springs() const { return m_springs; }

  /** Number of perimeter nodes (hub, if any, is stored after these). */
  [[nodiscard]] std::size_t perimeterCount() const { return m_perimeterCount; }
  [[nodiscard]] bool hasHub() const { return m_hasHub; }

  float restitution = 0.55f;
  /** Collision radius for each node vs walls / rigid circles. */
  float nodeRadius = 5.0f;
  float defaultStiffness = 520.0f;
  float defaultDamping = 12.0f;
  float hubStiffness = 380.0f;
  float hubDamping = 10.0f;

  /** Whole-body hit points (not per-node); shatter when health <= 0. */
  float health = 100.0f;
  float maxHealth = 100.0f;
  /** Fragment generation: 0 = large … maxTier then particle death. */
  int tier = 0;
  static constexpr int maxTier = 2;

  [[nodiscard]] Vector2 centerOfMass() const;

  /** Sum of node masses (0 if empty). */
  [[nodiscard]] float totalMass() const;

  /** Accumulate F += g * mass on every node. */
  void applyGravity(const Vector2 &gravity);

  /** Instantaneous Δv on every node (impulse is velocity-space, not force). */
  void applyImpulseAll(const Vector2 &impulse);

  /**
   * Impulse on each node directed away from `origin`, scaled by
   * strength * node.mass (matches rigid explode feel).
   */
  void explodeFrom(const Vector2 &origin, float strength);

  /**
   * Apply Hooke springs with damping, then Euler-integrate nodes.
   * Clears node forces after integration.
   */
  void update(float dt);

  /**
   * Bounce every node against solid AABB walls using Collision2D
   * (circle–AABB + resolve). Soft edges squash; springs restore shape.
   */
  void collideWalls(const std::vector<Rectangle> &walls);

  /**
   * Push nodes out of a rigid circle and apply equal-and-opposite impulse
   * to `body` (nice-to-have soft–rigid contact).
   */
  void collideCircle(PhysicsBody2D &body, float circleRadius);

  /**
   * Axis-aligned soft box: 4 corner nodes, 4 edge springs, 2 diagonals.
   * halfExtent is half-width / half-height.
   */
  static SoftBody2D createBox(Vector2 center, float halfExtent,
                              float nodeMass = 1.0f,
                              float stiffness = 520.0f,
                              float damping = 12.0f);

  /**
   * Regular n-gon perimeter + center hub with spoke springs.
   * n must be >= 3. radius is distance from center to each vertex.
   */
  static SoftBody2D createRegularPolygon(int n, Vector2 center, float radius,
                                         float nodeMass = 1.0f,
                                         float stiffness = 520.0f,
                                         float damping = 12.0f);

private:
  std::vector<SoftNode> m_nodes;
  std::vector<SoftSpring> m_springs;
  std::size_t m_perimeterCount = 0;
  bool m_hasHub = false;

  void addSpring(int i, int j, float stiffness, float damping, bool edge);
  void applySpringForces();
  void collideNodeWall(SoftNode &node, const Rectangle &wall);
};

} // namespace thengine
