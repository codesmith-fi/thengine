#pragma once

#include "thengine/physics/PhysicsBody2D.h"
#include "thengine/primitives/Rectangle.h"
#include "thengine/primitives/Vector2.h"

#include <vector>

namespace thengine {

/**
 * Static 2D collision helpers (SDL-free).
 * Normals point from the first shape toward the second (or from AABB toward
 * the circle). Depth is positive penetration distance.
 */
class Collision2D {
public:
  Collision2D() = delete;

  /** Returns true on overlap. normal: p1 -> p2; depth: r1+r2 - distance. */
  static bool checkCircleCircle(const Vector2 &p1, float r1, const Vector2 &p2,
                                float r2, Vector2 &normal, float &depth);

  /**
   * Circle vs solid AABB. normal points from the box toward the circle
   * (push direction to separate the circle out of the box).
   */
  static bool checkCircleAABB(const Vector2 &circlePos, float radius,
                              const Rectangle &box, Vector2 &normal,
                              float &depth);

  /**
   * Circle vs solid oriented box (center, rotation radians, half-extents).
   * Normal points from the OBB toward the circle (push-out direction).
   */
  static bool checkCircleOBB(const Vector2 &circlePos, float radius,
                             const Vector2 &obbCenter, float rotation,
                             float halfWidth, float halfHeight, Vector2 &normal,
                             float &depth);

  /**
   * Even-odd ray cast. `polygon` is a closed ring of vertices (not required
   * to repeat the first point). Returns false if fewer than 3 vertices.
   */
  static bool pointInPolygon(const Vector2 &point,
                             const std::vector<Vector2> &polygon);

  /**
   * Positional correction (slop 0.01, percent 0.6), restitution impulse, then
   * Coulomb friction (static/dynamic mu via geometric mean). Uses inverseMass;
   * both-static is a no-op. Assumes normal points from a toward b (or from
   * wall toward circle when a is a static proxy).
   */
  static void resolveCollision(PhysicsBody2D &a, PhysicsBody2D &b,
                               const Vector2 &normal, float depth);
};

} // namespace thengine
