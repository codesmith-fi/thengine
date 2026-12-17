#include "thengine/physics/ParticleFluid2D.h"

#include "thengine/graphics/VectorBatch.h"
#include "thengine/physics/Collision2D.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace thengine {
namespace {

constexpr float kEpsilon = 1.0e-5f;
constexpr float kMaxDt = 1.0f / 30.0f;
constexpr float kMinDt = 1.0e-6f;
constexpr float kMaxSpeed = 3000.0f;
constexpr float kOverlapNudge = 0.1f;
/** Absolute deep-penetration cap (also vs body.radius / OBB extent). */
constexpr float kDeepPenetrationAbs = 20.0f;
constexpr float kSpawnJitter = 2.0f;
constexpr int kSpawnAvoidRetries = 8;
constexpr int kCellCoordMin = -100000;
constexpr int kCellCoordMax = 100000;

/** Sleep when |v| stays below this for kTimeToSleep (px/s). */
constexpr float kSleepSpeedThreshold = 15.0f;
constexpr float kSleepSpeedThresholdSq =
    kSleepSpeedThreshold * kSleepSpeedThreshold;
constexpr float kTimeToSleep = 0.4f;
/** Particle–particle / body wake when mover |v| exceeds this (px/s). */
constexpr float kWakeSpeed = 30.0f;
constexpr float kWakeSpeedSq = kWakeSpeed * kWakeSpeed;
/** Sleeping particles drawn at this fraction of RGB brightness. */
constexpr float kSleepRenderBrightness = 0.8f;

float dot(const Vector2 &a, const Vector2 &b) noexcept {
  return a.x * b.x + a.y * b.y;
}

bool isFiniteVec(const Vector2 &v) noexcept {
  return std::isfinite(v.x) && std::isfinite(v.y);
}

int clampCellCoord(int c) noexcept {
  return std::clamp(c, kCellCoordMin, kCellCoordMax);
}

void putToSleep(Particle &p) noexcept {
  p.isSleeping = true;
  p.sleepTimer = 0.0f;
  p.velocity = Vector2(0.0f, 0.0f);
  p.oldPosition = p.position;
}

void wakeParticle(Particle &p) noexcept {
  p.isSleeping = false;
  p.sleepTimer = 0.0f;
}

float speedSq(const Vector2 &v) noexcept {
  return v.x * v.x + v.y * v.y;
}

} // namespace

ParticleFluid2D::CellKey ParticleFluid2D::cellKey(int cx, int cy) noexcept {
  // Unsigned cast keeps keys well-defined for negative cell coords.
  return (static_cast<CellKey>(static_cast<std::uint32_t>(cx)) << 32) |
         static_cast<CellKey>(static_cast<std::uint32_t>(cy));
}

float ParticleFluid2D::cellSize() const noexcept {
  return std::max(particleRadius * 2.0f, 1.0f);
}

void ParticleFluid2D::clear() { particles.clear(); }

bool ParticleFluid2D::overlapsObstacle(const Vector2 &pos, float radius,
                                       const FluidObstacle &obs) noexcept {
  Vector2 normal;
  float depth = 0.0f;
  if (obs.radius > 0.0f) {
    return Collision2D::checkCircleCircle(obs.position, obs.radius, pos, radius,
                                          normal, depth);
  }
  return Collision2D::checkCircleOBB(pos, radius, obs.position, obs.rotation,
                                     obs.halfWidth, obs.halfHeight, normal,
                                     depth);
}

void ParticleFluid2D::spawnBurst(Vector2 origin, int count, Color color,
                                 float spreadRadius,
                                 Vector2 initialVelocity,
                                 std::span<const FluidObstacle> avoidObstacles) {
  if (count <= 0 || particles.size() >= maxParticles) {
    return;
  }

  const int room = static_cast<int>(maxParticles - particles.size());
  const int n = std::min(count, room);
  particles.reserve(particles.size() + static_cast<std::size_t>(n));

  const float pr = std::max(particleRadius, 0.0f);
  int spawned = 0;
  // Extra attempts so free-space rejects still fill most of the burst.
  const int maxAttempts = n * kSpawnAvoidRetries;
  for (int attempt = 0; attempt < maxAttempts && spawned < n; ++attempt) {
    // Deterministic-ish polar jitter (no RNG dependency in engine).
    const float t = static_cast<float>(attempt) * 2.3999632f; // golden angle
    const float u =
        static_cast<float>((attempt * 1103515245u + 12345u) & 0x7fffffffu) /
        static_cast<float>(0x7fffffff);
    const float r = spreadRadius * std::sqrt(u);
    // ±2 px hash jitter so no two samples share exact coords.
    const float jx =
        (static_cast<float>((attempt * 1664525u + 1013904223u) % 4001u) *
         0.001f) -
        kSpawnJitter;
    const float jy =
        (static_cast<float>((attempt * 22695477u + 1u) % 4001u) * 0.001f) -
        kSpawnJitter;
    const Vector2 pos(origin.x + std::cos(t) * r + jx,
                      origin.y + std::sin(t) * r + jy);

    bool blocked = false;
    for (const FluidObstacle &obs : avoidObstacles) {
      if (overlapsObstacle(pos, pr, obs)) {
        blocked = true;
        break;
      }
    }
    if (blocked) {
      continue;
    }

    Particle p;
    p.position = pos;
    p.oldPosition = p.position - initialVelocity * (1.0f / 60.0f);
    p.velocity = initialVelocity;
    p.color = color;
    p.radius = particleRadius;
    particles.push_back(p);
    ++spawned;
  }
}

void ParticleFluid2D::updateArenaBounds(std::span<const Rectangle> walls) {
  m_hasBounds = false;
  if (walls.empty()) {
    return;
  }

  float oMinX = std::numeric_limits<float>::infinity();
  float oMinY = std::numeric_limits<float>::infinity();
  float oMaxX = -std::numeric_limits<float>::infinity();
  float oMaxY = -std::numeric_limits<float>::infinity();
  for (const Rectangle &w : walls) {
    oMinX = std::min(oMinX, w.x);
    oMinY = std::min(oMinY, w.y);
    oMaxX = std::max(oMaxX, w.x + w.width);
    oMaxY = std::max(oMaxY, w.y + w.height);
  }
  if (!(oMinX < oMaxX && oMinY < oMaxY)) {
    return;
  }

  const float midX = (oMinX + oMaxX) * 0.5f;
  const float midY = (oMinY + oMaxY) * 0.5f;

  float minX = oMinX;
  float maxX = oMaxX;
  float minY = oMinY;
  float maxY = oMaxY;

  for (const Rectangle &w : walls) {
    const float wx0 = w.x;
    const float wy0 = w.y;
    const float wx1 = w.x + w.width;
    const float wy1 = w.y + w.height;
    const float cx = (wx0 + wx1) * 0.5f;
    const float cy = (wy0 + wy1) * 0.5f;

    // Axis-aligned frame slabs: wide → top/bottom, tall → left/right.
    if (w.width >= w.height) {
      if (cy < midY) {
        minY = std::max(minY, wy1);
      } else {
        maxY = std::min(maxY, wy0);
      }
    } else {
      if (cx < midX) {
        minX = std::max(minX, wx1);
      } else {
        maxX = std::min(maxX, wx0);
      }
    }
  }

  if (!(minX < maxX && minY < maxY)) {
    return;
  }

  m_boundMinX = minX;
  m_boundMinY = minY;
  m_boundMaxX = maxX;
  m_boundMaxY = maxY;
  m_hasBounds = true;
}

void ParticleFluid2D::clampToArena() {
  if (!m_hasBounds) {
    return;
  }

  for (auto &p : particles) {
    const float r = std::max(p.radius, 0.0f);
    const float minX = m_boundMinX + r;
    const float maxX = m_boundMaxX - r;
    const float minY = m_boundMinY + r;
    const float maxY = m_boundMaxY - r;
    if (minX <= maxX) {
      p.position.x = std::clamp(p.position.x, minX, maxX);
    } else {
      p.position.x = (m_boundMinX + m_boundMaxX) * 0.5f;
    }
    if (minY <= maxY) {
      p.position.y = std::clamp(p.position.y, minY, maxY);
    } else {
      p.position.y = (m_boundMinY + m_boundMaxY) * 0.5f;
    }
    if (p.isSleeping) {
      p.oldPosition = p.position;
      p.velocity = Vector2(0.0f, 0.0f);
    }
  }
}

void ParticleFluid2D::sanitizeParticles() {
  const Vector2 fallback =
      m_hasBounds
          ? Vector2((m_boundMinX + m_boundMaxX) * 0.5f,
                    (m_boundMinY + m_boundMaxY) * 0.5f)
          : Vector2(0.0f, 0.0f);

  for (auto &p : particles) {
    if (!isFiniteVec(p.position)) {
      if (isFiniteVec(p.oldPosition)) {
        p.position = p.oldPosition;
      } else {
        p.position = fallback;
        p.oldPosition = fallback;
      }
      p.velocity = Vector2(0.0f, 0.0f);
    }
    if (!isFiniteVec(p.oldPosition)) {
      p.oldPosition = p.position;
    }
    if (!isFiniteVec(p.velocity)) {
      p.velocity = Vector2(0.0f, 0.0f);
    }
  }
}

void ParticleFluid2D::rebuildHash() {
  m_hash.clear();
  const float cs = cellSize();
  m_hash.reserve(particles.size() * 2);

  for (int i = 0; i < static_cast<int>(particles.size()); ++i) {
    const Vector2 &p = particles[static_cast<std::size_t>(i)].position;
    // Floor then clamp so cell indices stay in a safe int range; cellKey
    // also uses unsigned wrapping for any remaining negatives.
    const int cx = clampCellCoord(static_cast<int>(std::floor(p.x / cs)));
    const int cy = clampCellCoord(static_cast<int>(std::floor(p.y / cs)));
    m_hash[cellKey(cx, cy)].push_back(i);
  }
}

void ParticleFluid2D::collideParticles() {
  const float cs = cellSize();

  for (int i = 0; i < static_cast<int>(particles.size()); ++i) {
    Particle &a = particles[static_cast<std::size_t>(i)];
    const int cx = clampCellCoord(static_cast<int>(std::floor(a.position.x / cs)));
    const int cy = clampCellCoord(static_cast<int>(std::floor(a.position.y / cs)));

    for (int oy = -1; oy <= 1; ++oy) {
      for (int ox = -1; ox <= 1; ++ox) {
        const auto it = m_hash.find(cellKey(cx + ox, cy + oy));
        if (it == m_hash.end()) {
          continue;
        }
        for (int j : it->second) {
          if (j <= i) {
            continue;
          }
          Particle &b = particles[static_cast<std::size_t>(j)];

          // Settled pairs need no separation; skip entirely.
          if (a.isSleeping && b.isSleeping) {
            continue;
          }

          // Moving particle can wake a sleeper before normal separation.
          if (a.isSleeping != b.isSleeping) {
            Particle &mover = a.isSleeping ? b : a;
            Particle &sleeper = a.isSleeping ? a : b;
            if (speedSq(mover.velocity) > kWakeSpeedSq) {
              wakeParticle(sleeper);
            }
          }

          Vector2 delta = b.position - a.position;
          const float distSq = delta.x * delta.x + delta.y * delta.y;
          const float minDist = a.radius + b.radius;
          const float minDistSq = minDist * minDist;

          // Exact / near-exact overlap: avoid normalize(0); small fixed nudge.
          if (distSq <= kEpsilon) {
            if (a.isSleeping && !b.isSleeping) {
              b.position.x += kOverlapNudge * 2.0f;
            } else if (b.isSleeping && !a.isSleeping) {
              a.position.x -= kOverlapNudge * 2.0f;
            } else {
              a.position.x -= kOverlapNudge;
              b.position.x += kOverlapNudge;
            }
            continue;
          }

          // Only separate when overlapping but not coincident.
          if (distSq >= minDistSq) {
            continue;
          }

          const float dist = std::sqrt(distSq);
          const Vector2 n = delta / dist;
          const float overlap = minDist - dist;
          const float sep = std::max(separationScale, 0.0f);
          const float maxPush =
              std::min(a.radius, b.radius) * 0.5f * sep;

          if (a.isSleeping && !b.isSleeping) {
            // Sleeper acts as static support — push only the mover.
            const float push = std::min(overlap * sep, maxPush * 2.0f);
            b.position += n * push;
            if (friction > 0.0f) {
              const Vector2 vb = b.position - b.oldPosition;
              const Vector2 tan = vb - n * dot(vb, n);
              b.oldPosition += tan * friction;
            }
          } else if (b.isSleeping && !a.isSleeping) {
            const float push = std::min(overlap * sep, maxPush * 2.0f);
            a.position -= n * push;
            if (friction > 0.0f) {
              const Vector2 va = a.position - a.oldPosition;
              const Vector2 tan = va - n * dot(va, n);
              a.oldPosition += tan * friction;
            }
          } else {
            const float push = std::min(overlap * 0.5f * sep, maxPush);
            const Vector2 corr = n * push;
            a.position -= corr;
            b.position += corr;

            if (friction > 0.0f) {
              // Damp relative tangential Δpos (implicit Verlet velocity).
              const Vector2 va = a.position - a.oldPosition;
              const Vector2 vb = b.position - b.oldPosition;
              const Vector2 rel = va - vb;
              const Vector2 tan = rel - n * dot(rel, n);
              const Vector2 damp = tan * (friction * 0.5f);
              a.oldPosition += damp;
              b.oldPosition -= damp;
            }
          }
        }
      }
    }
  }
}

void ParticleFluid2D::collideObstacles(
    std::span<const FluidObstacle> obstacles, bool accumulateSubmersion) {
  // Fully one-way for position: project the particle out only. No
  // applyImpulse / torque on the body. Optional submersion counters feed
  // Archimedes buoyancy after the fluid step.
  for (auto &p : particles) {
    for (const FluidObstacle &obs : obstacles) {
      Vector2 normal;
      float depth = 0.0f;
      bool hit = false;

      if (obs.radius > 0.0f) {
        hit = Collision2D::checkCircleCircle(obs.position, obs.radius,
                                             p.position, p.radius, normal,
                                             depth);
        // normal is obs → particle; already push-out for the particle.
      } else {
        hit = Collision2D::checkCircleOBB(p.position, p.radius, obs.position,
                                          obs.rotation, obs.halfWidth,
                                          obs.halfHeight, normal, depth);
      }

      if (!hit || depth <= 0.0f) {
        continue;
      }

      // Count contact for hydrostatic buoyancy (once per final solver pass).
      // Static obstacles (funnel) leave markBody null and are skipped.
      if (accumulateSubmersion && obs.markBody != nullptr) {
        PhysicsBody2D &body = *obs.markBody;
        ++body.submergedParticleCount;
        body.submergedCenterSum += p.position;
      }

      // Moving body / marked PhysicsBody wakes sleeping contacts.
      if (p.isSleeping && obs.markBody != nullptr &&
          speedSq(obs.markBody->velocity) > kWakeSpeedSq) {
        wakeParticle(p);
      }

      // Deep penetration: snap back — full correction would explode Verlet vel.
      // Threshold: depth > body.radius (circle) / OBB max half-extent, or > ~20.
      // Squished particles are NOT destroyed; they keep oldPosition + zero vel.
      const float bodyExtent =
          obs.radius > 0.0f ? obs.radius
                            : std::max(obs.halfWidth, obs.halfHeight);
      if (depth > bodyExtent || depth > kDeepPenetrationAbs) {
        p.position = p.oldPosition;
        p.velocity = Vector2(0.0f, 0.0f);
        continue;
      }

      p.position += normal * depth;

      if (p.isSleeping) {
        // Absorb static projection without inventing Verlet velocity.
        p.oldPosition = p.position;
        p.velocity = Vector2(0.0f, 0.0f);
      } else if (friction > 0.0f) {
        const Vector2 v = p.position - p.oldPosition;
        const Vector2 tan = v - normal * dot(v, normal);
        p.oldPosition += tan * friction;
      }
    }
  }
}

void ParticleFluid2D::collideWalls(std::span<const Rectangle> walls) {
  for (auto &p : particles) {
    for (const Rectangle &wall : walls) {
      Vector2 normal;
      float depth = 0.0f;
      if (!Collision2D::checkCircleAABB(p.position, p.radius, wall, normal,
                                        depth)) {
        continue;
      }
      p.position += normal * depth;

      if (p.isSleeping) {
        p.oldPosition = p.position;
        p.velocity = Vector2(0.0f, 0.0f);
      } else if (friction > 0.0f) {
        const Vector2 v = p.position - p.oldPosition;
        const Vector2 tan = v - normal * dot(v, normal);
        p.oldPosition += tan * friction;
      }
    }
  }
}

void ParticleFluid2D::update(float dt, std::span<const FluidObstacle> obstacles,
                             std::span<const Rectangle> walls) {
  if (particles.empty() || !(dt > kMinDt)) {
    return;
  }

  dt = std::min(dt, kMaxDt);
  updateArenaBounds(walls);

  // 0. Sleep / settle before integration (skip already sleeping).
  for (auto &p : particles) {
    if (p.isSleeping) {
      continue;
    }
    if (speedSq(p.velocity) < kSleepSpeedThresholdSq) {
      p.sleepTimer += dt;
      if (p.sleepTimer >= kTimeToSleep) {
        putToSleep(p);
      }
    } else {
      p.sleepTimer = 0.0f;
    }
  }

  const Vector2 accel(0.0f, gravity);
  const float dt2 = dt * dt;

  // 1. Verlet predict with explicit velocity + gravity (awake only).
  for (auto &p : particles) {
    if (p.isSleeping) {
      continue;
    }
    p.oldPosition = p.position;
    p.position += p.velocity * dt + accel * dt2;
  }
  sanitizeParticles();

  // 2. Constraint iterations. Count submerged contacts on the first pass —
  // later passes have already projected particles out, so last-pass overlap
  // tests miss resting contacts (checkCircle* is strict: depth > 0 only).
  // Sleeping particles stay in the hash for wake / neighbor queries.
  const int iters = std::clamp(solverIterations, 1, 3);
  for (int iter = 0; iter < iters; ++iter) {
    // Arena clamp before hash rebuild keeps cell indices in range.
    clampToArena();
    sanitizeParticles();
    rebuildHash();
    collideParticles();
    collideObstacles(obstacles, /*accumulateSubmersion=*/iter == 0);
    collideWalls(walls);
  }

  clampToArena();
  sanitizeParticles();

  // 3. Velocity from displacement, with runaway clamp.
  const float invDt = 1.0f / dt;
  const float maxSpeedSq = kMaxSpeed * kMaxSpeed;
  for (auto &p : particles) {
    if (p.isSleeping) {
      p.velocity = Vector2(0.0f, 0.0f);
      p.oldPosition = p.position;
      continue;
    }
    p.velocity = (p.position - p.oldPosition) * invDt;
    if (!isFiniteVec(p.velocity)) {
      p.velocity = Vector2(0.0f, 0.0f);
      p.position = p.oldPosition;
      continue;
    }
    if (velocityDamping < 1.0f && velocityDamping > 0.0f) {
      p.velocity *= velocityDamping;
    }
    const float vSq = speedSq(p.velocity);
    if (vSq > maxSpeedSq) {
      const float scale = kMaxSpeed / std::sqrt(vSq);
      p.velocity *= scale;
    }
    // Keep Verlet history consistent with damped / clamped velocity.
    p.oldPosition = p.position - p.velocity * dt;
  }
}

void ParticleFluid2D::update(float dt, std::span<const PhysicsBody2D> bodies,
                             std::span<const float> radii,
                             std::span<const Rectangle> walls) {
  // Const convenience path: snapshots only, no submersion marking.
  m_scratchObstacles.clear();
  const std::size_t n = std::min(bodies.size(), radii.size());
  m_scratchObstacles.reserve(n);
  for (std::size_t i = 0; i < n; ++i) {
    FluidObstacle obs;
    obs.position = bodies[i].position;
    obs.rotation = bodies[i].rotation;
    obs.radius = radii[i];
    m_scratchObstacles.push_back(obs);
  }
  update(dt, std::span<const FluidObstacle>(m_scratchObstacles), walls);
}

void ParticleFluid2D::render(VectorBatch &batch) const {
  for (const auto &p : particles) {
    Color c = p.color;
    if (p.isSleeping) {
      c.r = static_cast<std::uint8_t>(c.r * kSleepRenderBrightness);
      c.g = static_cast<std::uint8_t>(c.g * kSleepRenderBrightness);
      c.b = static_cast<std::uint8_t>(c.b * kSleepRenderBrightness);
    }
    batch.drawParticle(p.position, p.radius * 2.0f, c);
  }
}

} // namespace thengine
