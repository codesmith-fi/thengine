#include "thengine/physics/WarpGrid.h"
#include "thengine/graphics/VectorBatch.h"

#include <algorithm>
#include <cmath>

namespace thengine {
namespace {

constexpr float kEpsilon = 1.0e-5f;
constexpr float kRefDt = 1.0f / 60.0f;
/** Hard cap on explosion force / well mass magnitude. */
constexpr float kMaxForceMag = 500.0f;

float dot(const Vector2 &a, const Vector2 &b) noexcept {
  return a.x * b.x + a.y * b.y;
}

bool isFiniteVec(const Vector2 &v) noexcept {
  return std::isfinite(v.x) && std::isfinite(v.y);
}

} // namespace

WarpGrid::WarpGrid(Vector2 origin, Vector2 size, int cols, int rows) {
  rebuild(origin, size, cols, rows);
}

void WarpGrid::rebuild(Vector2 origin, Vector2 size, int cols, int rows) {
  m_cols = std::max(cols, 2);
  m_rows = std::max(rows, 2);
  m_nodes.clear();
  m_nodes.resize(static_cast<std::size_t>(m_cols * m_rows));

  const float dx = size.x / static_cast<float>(m_cols - 1);
  const float dy = size.y / static_cast<float>(m_rows - 1);
  m_restDx = std::abs(dx);
  m_restDy = std::abs(dy);

  for (int r = 0; r < m_rows; ++r) {
    for (int c = 0; c < m_cols; ++c) {
      WarpGridNode &n = m_nodes[static_cast<std::size_t>(index(c, r))];
      n.basePos = Vector2(origin.x + static_cast<float>(c) * dx,
                          origin.y + static_cast<float>(r) * dy);
      n.position = n.basePos;
      n.velocity = Vector2(0.0f, 0.0f);
    }
  }
}

WarpGridNode &WarpGrid::at(int col, int row) {
  return m_nodes[static_cast<std::size_t>(index(col, row))];
}

const WarpGridNode &WarpGrid::at(int col, int row) const {
  return m_nodes[static_cast<std::size_t>(index(col, row))];
}

void WarpGrid::applyNeighborSprings(float frameScale) {
  // Process right and down edges once; apply equal-and-opposite forces via
  // velocity impulses (mass = 1) so deformation spreads as a wave.
  auto springImpulse = [this, frameScale](WarpGridNode &a, WarpGridNode &b,
                                          float restLen) {
    if (restLen < kEpsilon) {
      return;
    }
    Vector2 delta = b.position - a.position;
    const float currentLen = delta.length();
    if (currentLen < kEpsilon) {
      return;
    }
    const Vector2 dir = delta / currentLen;
    const float stretch = currentLen - restLen;
    const Vector2 relativeVel = b.velocity - a.velocity;
    const float closing = dot(relativeVel, dir);
    // Light structural damping along the spring (in addition to global damping).
    const float forceMag =
        (-neighborK * stretch - neighborK * 0.15f * closing) * frameScale;
    const Vector2 impulse = dir * forceMag;
    a.velocity -= impulse;
    b.velocity += impulse;
  };

  for (int r = 0; r < m_rows; ++r) {
    for (int c = 0; c < m_cols; ++c) {
      WarpGridNode &n = at(c, r);
      if (c + 1 < m_cols) {
        springImpulse(n, at(c + 1, r), m_restDx);
      }
      if (r + 1 < m_rows) {
        springImpulse(n, at(c, r + 1), m_restDy);
      }
    }
  }
}

void WarpGrid::update(float dt) {
  if (m_nodes.empty() || dt <= 0.0f) {
    return;
  }

  // Map variable dt onto the 60 Hz feel the springK / damping constants assume.
  const float frameScale = std::clamp(dt / kRefDt, 0.0f, 2.5f);
  // Stronger retention decay (≈0.80 / frame @ 60 Hz) kills spring overshoot buzz.
  const float dampFactor = std::pow(damping, frameScale);
  constexpr float kSleepVelSq = 0.0001f;

  // Restoring springs toward base (per-frame style: Δv += springK * (base - pos)).
  for (auto &n : m_nodes) {
    n.velocity += (n.basePos - n.position) * (springK * frameScale);
  }

  applyNeighborSprings(frameScale);

  for (auto &n : m_nodes) {
    n.velocity *= dampFactor;
    // Kill micro-vibration once the node has essentially settled.
    if (dot(n.velocity, n.velocity) < kSleepVelSq) {
      n.velocity = Vector2(0.0f, 0.0f);
    }
    n.position += n.velocity * frameScale;
  }
}

void WarpGrid::applyGravitationalWell(Vector2 center, float mass,
                                      float radius) {
  if (m_nodes.empty() || mass <= 0.0f || radius <= kEpsilon) {
    return;
  }
  if (!isFiniteVec(center) || !std::isfinite(mass) || !std::isfinite(radius)) {
    return;
  }
  mass = std::clamp(mass, -kMaxForceMag, kMaxForceMag);
  if (mass <= 0.0f) {
    return;
  }

  const float radiusSq = radius * radius;
  // Gentle dent for SoftBody2D wells (call sites already scale mass ~0.25×).
  constexpr float kWellGain = 2.8f;
  const float rMin = std::max(wellRMin, kEpsilon);
  const float rMinSq = rMin * rMin;
  const float softMax = std::sqrt(radiusSq + rMinSq);
  const float invSoftSpan = 1.0f / std::max(softMax - rMin, kEpsilon);

  for (auto &n : m_nodes) {
    Vector2 delta = center - n.position;
    const float distSq = delta.x * delta.x + delta.y * delta.y;
    if (distSq > radiusSq) {
      continue;
    }
    // Plummer softening: bounded pull near the center (single sqrt).
    const float softDist = std::sqrt(distSq + rMinSq);
    const float falloff = std::max(0.0f, 1.0f - (softDist - rMin) * invSoftSpan);
    const float strength = mass * kWellGain * falloff * falloff;
    n.velocity += (delta / softDist) * strength;
  }
}

void WarpGrid::applyExplosion(Vector2 center, float force, float radius) {
  if (m_nodes.empty() || force == 0.0f || radius <= kEpsilon) {
    return;
  }
  if (!isFiniteVec(center) || !std::isfinite(force) || !std::isfinite(radius)) {
    return;
  }
  force = std::clamp(force, -kMaxForceMag, kMaxForceMag);
  if (force == 0.0f) {
    return;
  }

  const float radiusSq = radius * radius;

  for (auto &n : m_nodes) {
    Vector2 delta = n.position - center;
    const float distSq = delta.x * delta.x + delta.y * delta.y;
    if (distSq > radiusSq) {
      continue;
    }
    float dist = std::sqrt(distSq);
    Vector2 dir;
    if (dist < kEpsilon) {
      dir = Vector2(1.0f, 0.0f);
      dist = kEpsilon;
    } else {
      dir = delta / dist;
    }
    const float falloff = 1.0f - dist / radius;
    n.velocity += dir * (force * falloff);
  }
}

void WarpGrid::applyImplosion(Vector2 center, float force, float radius) {
  if (m_nodes.empty() || force == 0.0f || radius <= kEpsilon) {
    return;
  }
  if (!isFiniteVec(center) || !std::isfinite(force) || !std::isfinite(radius)) {
    return;
  }
  force = std::clamp(force, -kMaxForceMag, kMaxForceMag);
  if (force == 0.0f) {
    return;
  }

  const float radiusSq = radius * radius;

  for (auto &n : m_nodes) {
    Vector2 delta = center - n.position;
    const float distSq = delta.x * delta.x + delta.y * delta.y;
    if (distSq > radiusSq) {
      continue;
    }
    float dist = std::sqrt(distSq);
    Vector2 dir;
    if (dist < kEpsilon) {
      dir = Vector2(-1.0f, 0.0f);
      dist = kEpsilon;
    } else {
      dir = delta / dist;
    }
    const float falloff = 1.0f - dist / radius;
    n.velocity += dir * (force * falloff);
  }
}

void WarpGrid::resetToRestPosition() {
  for (auto &n : m_nodes) {
    n.position = n.basePos;
    n.velocity = Vector2(0.0f, 0.0f);
  }
}

void WarpGrid::pinToRestNear(Vector2 center, float radius) {
  if (m_nodes.empty() || radius <= kEpsilon) {
    return;
  }
  if (!isFiniteVec(center) || !std::isfinite(radius)) {
    return;
  }
  const float radiusSq = radius * radius;
  for (auto &n : m_nodes) {
    const Vector2 delta = n.basePos - center;
    const float distSq = delta.x * delta.x + delta.y * delta.y;
    if (distSq > radiusSq) {
      continue;
    }
    n.position = n.basePos;
    n.velocity = Vector2(0.0f, 0.0f);
  }
}

void WarpGrid::settleWellNear(Vector2 center, float depth, float radius) {
  if (m_nodes.empty() || depth == 0.0f || radius <= kEpsilon) {
    return;
  }
  if (!isFiniteVec(center) || !std::isfinite(depth) || !std::isfinite(radius)) {
    return;
  }
  depth = std::clamp(depth, -kMaxForceMag, kMaxForceMag);
  if (depth == 0.0f) {
    return;
  }

  const float radiusSq = radius * radius;
  const float rMin = std::max(wellRMin, kEpsilon);
  const float rMinSq = rMin * rMin;
  const float softMax = std::sqrt(radiusSq + rMinSq);
  const float invSoftSpan = 1.0f / std::max(softMax - rMin, kEpsilon);

  for (auto &n : m_nodes) {
    // Distance from rest pose keeps the dent stable (no chase / oscillation).
    const Vector2 delta = center - n.basePos;
    const float distSq = delta.x * delta.x + delta.y * delta.y;
    if (distSq > radiusSq) {
      continue;
    }
    const float softDist = std::sqrt(distSq + rMinSq);
    const float falloff = std::max(0.0f, 1.0f - (softDist - rMin) * invSoftSpan);
    const float displace = depth * falloff * falloff;
    n.position = n.basePos + (delta / softDist) * displace;
    n.velocity = Vector2(0.0f, 0.0f);
  }
}

void WarpGrid::draw(VectorBatch &batch, Color color, float thickness,
                    float cameraZoom) const {
  if (m_cols < 2 || m_rows < 2 || m_gridAlpha <= 0.001f) {
    return;
  }

  Color majorColor = color;
  majorColor.a = static_cast<uint8_t>(
      std::clamp(static_cast<float>(color.a) * m_gridAlpha, 0.0f, 255.0f));

  // Draw-only LOD from camera zoom — keeps dense sims without moiré far out.
  int step = 1;
  float subGridAlpha = 1.0f;
  if (cameraZoom <= 0.4f) {
    step = (cameraZoom <= 0.25f) ? 8 : 4;
    subGridAlpha = 0.0f;
  } else if (cameraZoom <= 0.8f) {
    step = 2;
    subGridAlpha = (cameraZoom - 0.4f) / (0.8f - 0.4f);
  }

  const bool drawSubs = (step == 2) && (subGridAlpha > 0.05f);
  Color subColor = majorColor;
  if (drawSubs) {
    subColor.a = static_cast<uint8_t>(std::clamp(
        static_cast<float>(majorColor.a) * subGridAlpha, 0.0f, 255.0f));
  }

  // Horizontal edges: whole rows selected by stride / major-vs-sub.
  for (int r = 0; r < m_rows; ++r) {
    const bool major = (r % step) == 0;
    if (!major && !drawSubs) {
      continue;
    }
    const Color &lineColor = major ? majorColor : subColor;
    for (int c = 0; c < m_cols - 1; ++c) {
      const WarpGridNode &a = at(c, r);
      const WarpGridNode &b = at(c + 1, r);
      batch.drawLine(a.position, b.position, thickness, lineColor);
    }
  }

  // Vertical edges: whole columns selected by stride / major-vs-sub.
  for (int c = 0; c < m_cols; ++c) {
    const bool major = (c % step) == 0;
    if (!major && !drawSubs) {
      continue;
    }
    const Color &lineColor = major ? majorColor : subColor;
    for (int r = 0; r < m_rows - 1; ++r) {
      const WarpGridNode &a = at(c, r);
      const WarpGridNode &b = at(c, r + 1);
      batch.drawLine(a.position, b.position, thickness, lineColor);
    }
  }
}

} // namespace thengine
