#include "thengine/physics/Collision2D.h"

#include <algorithm>
#include <cmath>

namespace thengine {
namespace {

constexpr float kEpsilon = 1.0e-6f;
constexpr float kTangentEpsilon = 1.0e-4f;
constexpr float kPositionalPercent = 0.6f;
constexpr float kPositionalSlop = 0.01f;

float dot(const Vector2 &a, const Vector2 &b) noexcept {
  return a.x * b.x + a.y * b.y;
}

} // namespace

bool Collision2D::checkCircleCircle(const Vector2 &p1, float r1,
                                    const Vector2 &p2, float r2,
                                    Vector2 &normal, float &depth) {
  const Vector2 delta = p2 - p1;
  const float distSq = delta.x * delta.x + delta.y * delta.y;
  const float radiusSum = r1 + r2;

  if (distSq >= radiusSum * radiusSum) {
    return false;
  }

  const float dist = std::sqrt(distSq);
  if (dist > kEpsilon) {
    normal.x = delta.x / dist;
    normal.y = delta.y / dist;
    depth = radiusSum - dist;
  } else {
    // Coincident centers — pick an arbitrary separation axis.
    normal.x = 1.0f;
    normal.y = 0.0f;
    depth = radiusSum;
  }
  return true;
}

bool Collision2D::checkCircleAABB(const Vector2 &circlePos, float radius,
                                  const Rectangle &box, Vector2 &normal,
                                  float &depth) {
  const float left = box.x;
  const float right = box.x + box.width;
  const float top = box.y;
  const float bottom = box.y + box.height;

  const float closestX = std::clamp(circlePos.x, left, right);
  const float closestY = std::clamp(circlePos.y, top, bottom);

  const bool inside =
      (circlePos.x >= left && circlePos.x <= right && circlePos.y >= top &&
       circlePos.y <= bottom);

  if (inside) {
    // Push toward the nearest edge.
    const float distLeft = circlePos.x - left;
    const float distRight = right - circlePos.x;
    const float distTop = circlePos.y - top;
    const float distBottom = bottom - circlePos.y;

    const float minDist =
        std::min({distLeft, distRight, distTop, distBottom});

    if (minDist == distLeft) {
      normal.x = -1.0f;
      normal.y = 0.0f;
      depth = distLeft + radius;
    } else if (minDist == distRight) {
      normal.x = 1.0f;
      normal.y = 0.0f;
      depth = distRight + radius;
    } else if (minDist == distTop) {
      normal.x = 0.0f;
      normal.y = -1.0f;
      depth = distTop + radius;
    } else {
      normal.x = 0.0f;
      normal.y = 1.0f;
      depth = distBottom + radius;
    }
    return true;
  }

  const Vector2 closest(closestX, closestY);
  const Vector2 delta = circlePos - closest;
  const float distSq = delta.x * delta.x + delta.y * delta.y;
  if (distSq >= radius * radius) {
    return false;
  }

  const float dist = std::sqrt(distSq);
  if (dist > kEpsilon) {
    normal.x = delta.x / dist;
    normal.y = delta.y / dist;
    depth = radius - dist;
  } else {
    normal.x = 1.0f;
    normal.y = 0.0f;
    depth = radius;
  }
  return true;
}

bool Collision2D::checkCircleOBB(const Vector2 &circlePos, float radius,
                                 const Vector2 &obbCenter, float rotation,
                                 float halfWidth, float halfHeight,
                                 Vector2 &normal, float &depth) {
  const float c = std::cos(rotation);
  const float s = std::sin(rotation);

  // World → OBB local.
  const Vector2 d = circlePos - obbCenter;
  const Vector2 local(d.x * c + d.y * s, -d.x * s + d.y * c);

  const float closestX = std::clamp(local.x, -halfWidth, halfWidth);
  const float closestY = std::clamp(local.y, -halfHeight, halfHeight);

  const bool inside = (local.x >= -halfWidth && local.x <= halfWidth &&
                       local.y >= -halfHeight && local.y <= halfHeight);

  Vector2 localNormal;
  if (inside) {
    const float distLeft = local.x + halfWidth;
    const float distRight = halfWidth - local.x;
    const float distBottom = local.y + halfHeight;
    const float distTop = halfHeight - local.y;
    const float minDist =
        std::min({distLeft, distRight, distBottom, distTop});

    if (minDist == distLeft) {
      localNormal.x = -1.0f;
      localNormal.y = 0.0f;
      depth = distLeft + radius;
    } else if (minDist == distRight) {
      localNormal.x = 1.0f;
      localNormal.y = 0.0f;
      depth = distRight + radius;
    } else if (minDist == distBottom) {
      localNormal.x = 0.0f;
      localNormal.y = -1.0f;
      depth = distBottom + radius;
    } else {
      localNormal.x = 0.0f;
      localNormal.y = 1.0f;
      depth = distTop + radius;
    }
  } else {
    const Vector2 delta(local.x - closestX, local.y - closestY);
    const float distSq = delta.x * delta.x + delta.y * delta.y;
    if (distSq >= radius * radius) {
      return false;
    }
    const float dist = std::sqrt(distSq);
    if (dist > kEpsilon) {
      localNormal.x = delta.x / dist;
      localNormal.y = delta.y / dist;
      depth = radius - dist;
    } else {
      localNormal.x = 1.0f;
      localNormal.y = 0.0f;
      depth = radius;
    }
  }

  // Local → world (rotate by +rotation).
  normal.x = localNormal.x * c - localNormal.y * s;
  normal.y = localNormal.x * s + localNormal.y * c;
  return true;
}

bool Collision2D::pointInPolygon(const Vector2 &point,
                                 const std::vector<Vector2> &polygon) {
  const std::size_t n = polygon.size();
  if (n < 3) {
    return false;
  }

  // Even-odd rule: count crossings of a ray cast to +X.
  bool inside = false;
  for (std::size_t i = 0, j = n - 1; i < n; j = i++) {
    const Vector2 &a = polygon[i];
    const Vector2 &b = polygon[j];
    const bool crossesY = ((a.y > point.y) != (b.y > point.y));
    if (!crossesY) {
      continue;
    }
    const float dy = b.y - a.y;
    if (std::fabs(dy) <= kEpsilon) {
      continue;
    }
    const float xIntersect = a.x + (point.y - a.y) * (b.x - a.x) / dy;
    if (point.x < xIntersect) {
      inside = !inside;
    }
  }
  return inside;
}

void Collision2D::resolveCollision(PhysicsBody2D &a, PhysicsBody2D &b,
                                   const Vector2 &normal, float depth) {
  const float invMassSum = a.inverseMass + b.inverseMass;
  if (invMassSum <= kEpsilon) {
    return;
  }

  // 1. Positional correction (prevent sinking / jitter).
  const float correctionMag =
      std::max(depth - kPositionalSlop, 0.0f) / invMassSum * kPositionalPercent;
  const Vector2 correction = normal * correctionMag;
  a.position -= correction * a.inverseMass;
  b.position += correction * b.inverseMass;

  // 2. Relative velocity along contact normal (a -> b). Early out if separating.
  Vector2 relVel = b.velocity - a.velocity;
  const float velAlongNormal = dot(relVel, normal);
  if (velAlongNormal > 0.0f) {
    return;
  }

  // 3. Restitution impulse along normal.
  const float e = std::min(a.restitution, b.restitution);
  const float jn = -(1.0f + e) * velAlongNormal / invMassSum;
  const Vector2 normalImpulse = normal * jn;
  a.velocity -= normalImpulse * a.inverseMass;
  b.velocity += normalImpulse * b.inverseMass;

  // 4. Coulomb friction impulse along tangent.
  relVel = b.velocity - a.velocity;
  Vector2 tangent = relVel - normal * dot(relVel, normal);
  if (tangent.length() > kTangentEpsilon) {
    tangent = tangent.normalized();
    const float jt = -dot(relVel, tangent) / invMassSum;
    const float muStatic =
        std::sqrt(a.staticFriction * b.staticFriction);
    const float muDynamic =
        std::sqrt(a.dynamicFriction * b.dynamicFriction);
    const float mu =
        (std::fabs(jt) < jn * muStatic) ? muStatic : muDynamic;
    const Vector2 frictionImpulse =
        tangent * std::clamp(jt, -jn * mu, jn * mu);
    a.velocity -= frictionImpulse * a.inverseMass;
    b.velocity += frictionImpulse * b.inverseMass;
  }
}

} // namespace thengine
