#include "VectorLayer.h"
#include "VectorboxGame.h"
#include "thengine/DebugLogger.h"
#include "thengine/Input.h"
#include "thengine/audio/AudioManager.h"
#include "thengine/graphics/VectorBatch.h"
#include "thengine/math/Math.h"
#include "thengine/physics/Collision2D.h"
#include "thengine/physics/ParticleFluid2D.h"
#include "thengine/physics/SoftBody2D.h"
#include "thengine/physics/WarpGrid.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iterator>
#include <random>
#include <vector>

namespace {

constexpr float kFrameInset = 28.0f;
constexpr float kWallThickness = 48.0f;
constexpr float kLineThickness = 3.0f;
constexpr float kSoftEdgeThickness = 3.5f;
constexpr float kSoftInternalThickness = 1.25f;
constexpr float kGravityStep = 80.0f;
constexpr float kMaxGravity = 600.0f;
constexpr float kExplosionStrength = 520.0f;
constexpr int kInitialBodyCount = 18;
constexpr uint8_t kGlenzFillAlpha = 76; // ~0.30
constexpr float kBulletRadius = 3.0f;
constexpr float kBulletSoftHitRadius = 10.0f;
// Fixed impulse (not * mass): light bodies get large Δv, heavy Glenz a local jiggle.
constexpr float kBulletImpulse = 110.0f;
constexpr float kSoftNodeImpulse = 36.0f;
constexpr float kBulletParticleSize = 5.5f;
constexpr float kBulletDamageMin = 15.0f;
constexpr float kBulletDamageMax = 25.0f;
constexpr float kShatterImpulse = 200.0f;
constexpr float kShatterVelocityInherit = 0.65f;
constexpr float kDeathWarpForce = 36.0f;
constexpr float kDeathWarpRadius = 160.0f;
constexpr int kWarpGridCols = 40;
constexpr int kWarpGridRows = 25;
// SoftBody2D (Glenz) wells only — ~0.25× prior continuous well strength.
constexpr float kWarpSoftWellMassScale = 0.25f;
constexpr float kWarpSoftWellRadius = 110.0f;
constexpr float kWarpExplosionForce = 28.0f;
constexpr float kWarpExplosionRadius = 220.0f;
constexpr float kWarpBulletForce = 14.0f;
constexpr float kWarpBulletRadius = 70.0f;
constexpr int kFluidBurstCount = 1000; // default; hard-capped by maxParticles
constexpr float kFluidFriction = 0.05f;
constexpr float kSandFriction = 0.40f;
/**
 * Archimedes force per contacting fluid particle. Tuned so light bodies
 * (mass≈0.5–1) float/settle in a packed pour without launching; heavier
 * squares still sink unless deeply surrounded. Cap inside applyFluidBuoyancy
 * is mass*|g|*1.5.
 */
constexpr float kBuoyancyPerParticle = 8.0f;
const thengine::Color kWarpGridColor(55, 70, 95, 255);
const thengine::Color kFluidColor(80, 200, 255, 230);

/** πr² for circles; width×height for boxes / triangle span. */
float areaCircle(float size) {
  const float s = std::max(size, 1.0f);
  return thengine::math::PI * s * s;
}
float areaBox(float size) {
  const float s = std::max(size, 1.0f);
  return (2.0f * s) * (2.0f * s);
}
float areaTriangle(float size) {
  const float s = std::max(size, 1.0f);
  // Visual span ≈ 1.732s × 1.5s; width×height approx for capacity.
  return (1.7320508f * s) * (1.5f * s);
}

/** Small rigid shapes ~20–30 HP; larger sizes interpolate toward ~30. */
float healthForRigidSize(float size) {
  const float t = std::clamp((size - 14.0f) / (34.0f - 14.0f), 0.0f, 1.0f);
  return 20.0f + t * 10.0f;
}

/** Large Glenz softs ~80–100 HP; half-size fragments scale down toward ~35–80. */
float healthForSoftSize(float size) {
  if (size >= 28.0f) {
    const float t =
        std::clamp((size - 28.0f) / (52.0f - 28.0f), 0.0f, 1.0f);
    return 80.0f + t * 20.0f;
  }
  const float t = std::clamp(size / 28.0f, 0.0f, 1.0f);
  return 35.0f + t * 45.0f;
}

void assignHealth(thengine::PhysicsBody2D &physics, float hp) {
  physics.maxHealth = hp;
  physics.health = hp;
}

void assignHealth(thengine::SoftBody2D &body, float hp) {
  body.maxHealth = hp;
  body.health = hp;
}

std::mt19937 &rng() {
  static std::mt19937 gen{std::random_device{}()};
  return gen;
}

float randFloat(float lo, float hi) {
  std::uniform_real_distribution<float> dist(lo, hi);
  return dist(rng());
}

int randInt(int lo, int hiInclusive) {
  std::uniform_int_distribution<int> dist(lo, hiInclusive);
  return dist(rng());
}

thengine::Color neonColor(int index) {
  static const thengine::Color kPalette[] = {
      thengine::Color(255, 80, 120, 255),  thengine::Color(80, 220, 255, 255),
      thengine::Color(120, 255, 140, 255), thengine::Color(255, 200, 60, 255),
      thengine::Color(200, 120, 255, 255), thengine::Color(255, 140, 60, 255),
      thengine::Color(60, 255, 200, 255),  thengine::Color(255, 100, 200, 255),
  };
  return kPalette[static_cast<size_t>(index) %
                  (sizeof(kPalette) / sizeof(kPalette[0]))];
}

std::vector<thengine::Vector2> rotatedPolygon(thengine::Vector2 center,
                                              const std::vector<thengine::Vector2> &local,
                                              float angle) {
  const float c = std::cos(angle);
  const float s = std::sin(angle);
  std::vector<thengine::Vector2> out;
  out.reserve(local.size());
  for (const auto &p : local) {
    out.emplace_back(center.x + p.x * c - p.y * s,
                     center.y + p.x * s + p.y * c);
  }
  return out;
}

thengine::Rectangle playArea() {
  return thengine::Rectangle(kFrameInset, kFrameInset,
                             static_cast<float>(WINDOW_WIDTH) - 2.0f * kFrameInset,
                             static_cast<float>(WINDOW_HEIGHT) - 2.0f * kFrameInset);
}

float panAtX(float worldX) {
  const thengine::Rectangle area = playArea();
  return thengine::audio::AudioManager::worldToPan(worldX, area.x,
                                                   area.x + area.width);
}

} // namespace

VectorLayer::VectorLayer(VectorboxGame *game) : m_game(game) {
  m_camera.setPosition(
      thengine::Vector2(static_cast<float>(WINDOW_WIDTH) * 0.5f,
                        static_cast<float>(WINDOW_HEIGHT) * 0.5f));

  const char *benchEnv = std::getenv("VECTORBOX_BLOOM_BENCH");
  m_bloomBench = benchEnv && benchEnv[0] == '1';

  if (m_game) {
    m_bloom = std::make_unique<thengine::PostProcessBloom>(m_game->getRenderer());
    if (m_bloomBench) {
      LOG_INFO() << "Bloom FPS bench enabled (VECTORBOX_BLOOM_BENCH=1)";
      applyBloomPreset(0);
      m_benchPreset = 0;
      m_benchPhaseTime = 0.0f;
      m_benchLogged = false;
    } else {
      applyBloomPreset(2); // default retro vector glow
    }
  }

  // Solid wall slabs just outside the play area (circle–AABB bounce inward).
  const float w = static_cast<float>(WINDOW_WIDTH);
  const float h = static_cast<float>(WINDOW_HEIGHT);
  m_walls = {
      thengine::Rectangle(0.0f, -kWallThickness, w, kWallThickness + kFrameInset),
      thengine::Rectangle(0.0f, h - kFrameInset, w, kWallThickness + kFrameInset),
      thengine::Rectangle(-kWallThickness, 0.0f, kWallThickness + kFrameInset, h),
      thengine::Rectangle(w - kFrameInset, 0.0f, kWallThickness + kFrameInset, h),
  };

  // Warp grid covers the playfield with a modest margin past the neon frame.
  constexpr float kGridPad = 48.0f;
  m_warpGrid.rebuild(thengine::Vector2(-kGridPad, -kGridPad),
                     thengine::Vector2(w + 2.0f * kGridPad, h + 2.0f * kGridPad),
                     kWarpGridCols, kWarpGridRows);

  resetAquarium();
}

void VectorLayer::applyBloomPreset(int preset) {
  if (!m_bloom) {
    return;
  }
  switch (preset) {
  case 0: // Off
    m_bloom->setEnabled(false);
    LOG_INFO() << "Bloom: OFF";
    break;
  case 1: // Subtle
    m_bloom->setEnabled(true);
    m_bloom->setThreshold(0.15f);
    m_bloom->setBlurSpread(1.0f);
    m_bloom->setIntensity(0.7f);
    LOG_INFO() << "Bloom: subtle (intensity=0.7 spread=1.0 threshold=0.15)";
    break;
  case 2: // Retro vector (default)
    m_bloom->setEnabled(true);
    m_bloom->setThreshold(0.08f);
    m_bloom->setBlurSpread(1.6f);
    m_bloom->setIntensity(1.25f);
    LOG_INFO() << "Bloom: retro vector (intensity=1.25 spread=1.6 threshold=0.08)";
    break;
  case 3: // Strong neon
    m_bloom->setEnabled(true);
    m_bloom->setThreshold(0.04f);
    m_bloom->setBlurSpread(2.2f);
    m_bloom->setIntensity(1.8f);
    LOG_INFO() << "Bloom: strong neon (intensity=1.8 spread=2.2 threshold=0.04)";
    break;
  case 4: // Soft haze
    m_bloom->setEnabled(true);
    m_bloom->setThreshold(0.02f);
    m_bloom->setBlurSpread(2.8f);
    m_bloom->setIntensity(1.1f);
    LOG_INFO() << "Bloom: soft haze (intensity=1.1 spread=2.8 threshold=0.02)";
    break;
  default:
    break;
  }
}

void VectorLayer::updateBloomBench(float deltaTime) {
  if (!m_game || !m_bloomBench) {
    return;
  }

  // Warm up ~1.2s so realized FPS / FpsCounter settle, then log, then advance.
  constexpr float kWarmupSeconds = 1.2f;
  constexpr float kSampleSeconds = 1.0f;
  constexpr float kPhaseSeconds = kWarmupSeconds + kSampleSeconds;

  m_benchPhaseTime += deltaTime;
  if (!m_benchLogged && m_benchPhaseTime >= kPhaseSeconds) {
    LOG_INFO() << "BloomBench preset=" << m_benchPreset
               << " realizedFPS=" << m_game->getRealizedFPS()
               << " fpsCounter=" << m_game->m_fpsCounter.getFps();
    m_benchLogged = true;
  }

  if (m_benchPhaseTime < kPhaseSeconds) {
    return;
  }

  ++m_benchPreset;
  if (m_benchPreset > 4) {
    LOG_INFO() << "BloomBench complete — exiting";
    m_game->m_requestExit = true;
    m_bloomBench = false;
    return;
  }

  applyBloomPreset(m_benchPreset);
  m_benchPhaseTime = 0.0f;
  m_benchLogged = false;
}

void VectorLayer::spawnBody(thengine::Vector2 position, thengine::Vector2 velocity) {
  AquariumBody body;
  const int kindRoll = randInt(0, 2);
  body.kind = kindRoll == 0   ? ShapeKind::Circle
              : kindRoll == 1 ? ShapeKind::Square
                              : ShapeKind::Triangle;

  body.size = randFloat(14.0f, 34.0f);
  // Bounding circle: square half-diagonal; triangle circumradius ≈ size.
  switch (body.kind) {
  case ShapeKind::Circle:
    body.radius = body.size;
    break;
  case ShapeKind::Square:
    body.radius = body.size * 1.41421356f;
    break;
  case ShapeKind::Triangle:
    body.radius = body.size;
    break;
  }

  // Mass by kind/size: light triangles/balls 0.5–1.0; medium squares 2–4.
  const float sizeT =
      std::clamp((body.size - 14.0f) / (34.0f - 14.0f), 0.0f, 1.0f);
  float mass = 1.0f;
  switch (body.kind) {
  case ShapeKind::Circle:
  case ShapeKind::Triangle:
    mass = 0.5f + sizeT * 0.5f;
    break;
  case ShapeKind::Square:
    mass = 2.0f + sizeT * 2.0f;
    break;
  }
  body.physics = thengine::PhysicsBody2D(position, mass);
  body.physics.velocity = velocity;
  body.physics.angularVelocity = randFloat(-2.5f, 2.5f);
  body.physics.restitution = 0.85f;
  body.physics.tier = 0;
  switch (body.kind) {
  case ShapeKind::Circle:
    body.physics.area = areaCircle(body.size);
    break;
  case ShapeKind::Square:
    body.physics.area = areaBox(body.size);
    break;
  case ShapeKind::Triangle:
    body.physics.area = areaTriangle(body.size);
    break;
  }
  assignHealth(body.physics, healthForRigidSize(body.size));
  body.color = neonColor(randInt(0, 7));
  body.alive = true;
  m_bodies.push_back(body);
}

void VectorLayer::spawnSoftBody(thengine::Vector2 position) {
  AquariumSoft soft;
  soft.color = neonColor(randInt(0, 7));
  soft.alive = true;

  const int kind = randInt(0, 2);
  // Node mass 1–2 → whole jelly roughly 8–16 depending on node count.
  soft.nodeMass = randFloat(1.0f, 2.0f);
  if (kind == 0) {
    soft.shape = SoftShape::Box;
    soft.size = randFloat(28.0f, 48.0f);
    soft.body = thengine::SoftBody2D::createBox(position, soft.size,
                                                soft.nodeMass, 560.0f, 14.0f);
  } else if (kind == 1) {
    soft.shape = SoftShape::Hex;
    soft.size = randFloat(32.0f, 52.0f);
    soft.body = thengine::SoftBody2D::createRegularPolygon(
        6, position, soft.size, soft.nodeMass, 500.0f, 12.0f);
  } else {
    soft.shape = SoftShape::Oct;
    soft.size = randFloat(30.0f, 50.0f);
    soft.body = thengine::SoftBody2D::createRegularPolygon(
        8, position, soft.size, soft.nodeMass, 480.0f, 12.0f);
  }
  soft.body.nodeRadius = 5.0f;
  soft.body.restitution = 0.5f;
  soft.body.tier = 0;
  assignHealth(soft.body, healthForSoftSize(soft.size));

  // Small random kick so newly spawned softs don't just hang.
  soft.body.applyImpulseAll(thengine::Vector2(randFloat(-40.0f, 40.0f),
                                              randFloat(-60.0f, 20.0f)));
  m_softBodies.push_back(std::move(soft));
}

void VectorLayer::seedSoftBodies() {
  m_softBodies.clear();

  const thengine::Rectangle area = playArea();
  const float cx = area.x + area.width * 0.5f;
  const float cy = area.y + area.height * 0.5f;

  {
    AquariumSoft soft;
    soft.color = neonColor(1); // cyan — box 4×2.0 = 8
    soft.shape = SoftShape::Box;
    soft.size = 42.0f;
    soft.nodeMass = 2.0f;
    soft.body = thengine::SoftBody2D::createBox(
        thengine::Vector2(cx - 160.0f, cy - 40.0f), soft.size, soft.nodeMass,
        580.0f, 14.0f);
    soft.body.nodeRadius = 5.0f;
    soft.body.restitution = 0.5f;
    soft.body.tier = 0;
    assignHealth(soft.body, healthForSoftSize(soft.size));
    soft.alive = true;
    m_softBodies.push_back(std::move(soft));
  }
  {
    AquariumSoft soft;
    soft.color = neonColor(4); // purple — hex+hub 7×1.5 ≈ 10.5
    soft.shape = SoftShape::Hex;
    soft.size = 48.0f;
    soft.nodeMass = 1.5f;
    soft.body = thengine::SoftBody2D::createRegularPolygon(
        6, thengine::Vector2(cx + 140.0f, cy - 60.0f), soft.size, soft.nodeMass,
        500.0f, 12.0f);
    soft.body.nodeRadius = 5.0f;
    soft.body.restitution = 0.5f;
    soft.body.tier = 0;
    assignHealth(soft.body, healthForSoftSize(soft.size));
    soft.alive = true;
    m_softBodies.push_back(std::move(soft));
  }
  {
    AquariumSoft soft;
    soft.color = neonColor(2); // green — oct+hub 9×1.4 ≈ 12.6
    soft.shape = SoftShape::Oct;
    soft.size = 38.0f;
    soft.nodeMass = 1.4f;
    soft.body = thengine::SoftBody2D::createRegularPolygon(
        8, thengine::Vector2(cx - 40.0f, cy + 90.0f), soft.size, soft.nodeMass,
        460.0f, 11.0f);
    soft.body.nodeRadius = 5.0f;
    soft.body.restitution = 0.5f;
    soft.body.tier = 0;
    assignHealth(soft.body, healthForSoftSize(soft.size));
    soft.alive = true;
    m_softBodies.push_back(std::move(soft));
  }
  {
    AquariumSoft soft;
    soft.color = neonColor(3); // amber — box 4×2.0 = 8
    soft.shape = SoftShape::Box;
    soft.size = 30.0f;
    soft.nodeMass = 2.0f;
    soft.body = thengine::SoftBody2D::createBox(
        thengine::Vector2(cx + 180.0f, cy + 70.0f), soft.size, soft.nodeMass,
        620.0f, 15.0f);
    soft.body.nodeRadius = 4.5f;
    soft.body.restitution = 0.55f;
    soft.body.tier = 0;
    assignHealth(soft.body, healthForSoftSize(soft.size));
    soft.alive = true;
    m_softBodies.push_back(std::move(soft));
  }
}

void VectorLayer::seedFunnel() {
  m_funnel.clear();

  const thengine::Rectangle area = playArea();
  const float cx = area.x + area.width * 0.5f;
  const float top = area.y + 70.0f;
  // Thin tilted slabs form a V; throat gap ~100px so fluid can drain.
  constexpr float kHalfW = 145.0f;
  constexpr float kHalfH = 9.0f;
  constexpr float kAngle = 0.90f; // ~52°
  constexpr float kOffsetX = 155.0f;
  constexpr float kOffsetY = 48.0f;

  FunnelSlab left;
  left.position = thengine::Vector2(cx - kOffsetX, top + kOffsetY);
  left.rotation = kAngle;
  left.halfWidth = kHalfW;
  left.halfHeight = kHalfH;
  left.color = thengine::Color(120, 220, 255, 255);

  FunnelSlab right;
  right.position = thengine::Vector2(cx + kOffsetX, top + kOffsetY);
  right.rotation = -kAngle;
  right.halfWidth = kHalfW;
  right.halfHeight = kHalfH;
  right.color = thengine::Color(120, 220, 255, 255);

  m_funnel.push_back(left);
  m_funnel.push_back(right);
}

void VectorLayer::spawnFluidBurst() {
  const thengine::Rectangle area = playArea();
  const float cx = area.x + area.width * 0.5f;
  const float spawnY = area.y + 55.0f; // above funnel throat
  // Spread over a small AABB — never dump the whole burst at one point.
  constexpr float kSpawnHalfW = 40.0f;
  constexpr float kSpawnH = 60.0f;
  constexpr float kSpawnJitter = 2.0f;
  constexpr int kSpawnAvoidRetries = 8;
  const thengine::Vector2 initialVel(0.0f, 40.0f);

  // Free-space map: skip funnel slabs + alive rigid bodies (same as fluid step).
  std::vector<thengine::FluidObstacle> avoid;
  avoid.reserve(m_funnel.size() + m_bodies.size());
  for (const auto &slab : m_funnel) {
    thengine::FluidObstacle obs;
    obs.position = slab.position;
    obs.rotation = slab.rotation;
    obs.halfWidth = slab.halfWidth;
    obs.halfHeight = slab.halfHeight;
    avoid.push_back(obs);
  }
  for (const auto &body : m_bodies) {
    if (!body.alive) {
      continue;
    }
    thengine::FluidObstacle obs;
    obs.position = body.physics.position;
    obs.rotation = body.physics.rotation;
    obs.radius = body.radius;
    avoid.push_back(obs);
  }

  const std::size_t before = m_fluid.particles.size();
  if (before >= m_fluid.maxParticles || kFluidBurstCount <= 0) {
    return;
  }

  const float pr = std::max(m_fluid.particleRadius, 0.0f);
  const int room = static_cast<int>(m_fluid.maxParticles - before);
  const int n = std::min(kFluidBurstCount, room);
  m_fluid.particles.reserve(before + static_cast<std::size_t>(n));

  auto overlapsAvoid = [&](const thengine::Vector2 &pos) {
    for (const auto &obs : avoid) {
      thengine::Vector2 normal;
      float depth = 0.0f;
      bool hit = false;
      if (obs.radius > 0.0f) {
        hit = thengine::Collision2D::checkCircleCircle(
            obs.position, obs.radius, pos, pr, normal, depth);
      } else {
        hit = thengine::Collision2D::checkCircleOBB(
            pos, pr, obs.position, obs.rotation, obs.halfWidth, obs.halfHeight,
            normal, depth);
      }
      if (hit) {
        return true;
      }
    }
    return false;
  };

  int spawned = 0;
  const int maxAttempts = n * kSpawnAvoidRetries;
  for (int attempt = 0; attempt < maxAttempts && spawned < n; ++attempt) {
    // Uniform sample in [cx-40, cx+40] × [spawnY, spawnY+60], plus ±2 jitter.
    thengine::Vector2 pos(
        randFloat(cx - kSpawnHalfW, cx + kSpawnHalfW) +
            randFloat(-kSpawnJitter, kSpawnJitter),
        randFloat(spawnY, spawnY + kSpawnH) +
            randFloat(-kSpawnJitter, kSpawnJitter));
    if (overlapsAvoid(pos)) {
      continue;
    }

    thengine::Particle p;
    p.position = pos;
    p.oldPosition = p.position - initialVel * (1.0f / 60.0f);
    p.velocity = initialVel;
    p.color = kFluidColor;
    p.radius = m_fluid.particleRadius;
    m_fluid.particles.push_back(p);
    ++spawned;
  }

  LOG_INFO() << "Fluid burst +" << (m_fluid.particles.size() - before)
             << " (total " << m_fluid.particles.size() << "/"
             << m_fluid.maxParticles << ", friction=" << m_fluid.friction
             << ", rect=[" << (cx - kSpawnHalfW) << ".." << (cx + kSpawnHalfW)
             << "]x[" << spawnY << ".." << (spawnY + kSpawnH) << "])";
}

void VectorLayer::resetAquarium() {
  m_bodies.clear();
  m_pendingBodies.clear();
  m_pendingSoftBodies.clear();
  m_bullets.clear();
  m_sparks.clear();
  m_fluid.clear();
  m_gravity = thengine::Vector2(0.0f, 220.0f);
  m_fluid.friction = m_fluidSandMode ? kSandFriction : kFluidFriction;
  m_fluid.particleRadius = 3.0f;
  m_fluid.solverIterations = 2;
  m_fluid.maxParticles = 4000;

  const thengine::Rectangle area = playArea();
  const float pad = 50.0f;

  for (int i = 0; i < kInitialBodyCount; ++i) {
    const thengine::Vector2 pos(
        randFloat(area.x + pad, area.x + area.width - pad),
        randFloat(area.y + pad, area.y + area.height - pad));
    const thengine::Vector2 vel(randFloat(-180.0f, 180.0f),
                                randFloat(-180.0f, 180.0f));
    spawnBody(pos, vel);
  }

  seedSoftBodies();
  seedFunnel();
  m_ship.reset(area);

  LOG_INFO() << "Aquarium reset (" << m_bodies.size() << " bodies, "
             << m_softBodies.size() << " soft, funnel=" << m_funnel.size()
             << ")";
}

void VectorLayer::explodeFromCenter() {
  const thengine::Vector2 center(static_cast<float>(WINDOW_WIDTH) * 0.5f,
                                 static_cast<float>(WINDOW_HEIGHT) * 0.5f);
  if (m_game) {
    m_game->getAudio().playExplosion(1.8f, 0.0f);
  }
  for (auto &body : m_bodies) {
    if (!body.alive) {
      continue;
    }
    thengine::Vector2 dir = body.physics.position - center;
    const float len = dir.length();
    if (len < 1.0f) {
      dir = thengine::Vector2(randFloat(-1.0f, 1.0f), randFloat(-1.0f, 1.0f))
                .normalized();
    } else {
      dir = dir / len;
    }
    // Impulse magnitude scales lightly with mass so light bodies fling farther.
    body.physics.applyImpulse(dir * (kExplosionStrength * body.physics.mass));
  }

  for (auto &soft : m_softBodies) {
    if (!soft.alive) {
      continue;
    }
    soft.body.explodeFrom(center, kExplosionStrength);
  }

  m_warpGrid.applyExplosion(center, kWarpExplosionForce, kWarpExplosionRadius);
}

void VectorLayer::integrateAndCollide(float deltaTime) {
  // Accumulate gravity as force each frame (integrate clears force).
  for (auto &body : m_bodies) {
    if (!body.alive) {
      continue;
    }
    body.physics.force += m_gravity * body.physics.mass;
    body.physics.integrate(deltaTime);
  }

  for (auto &soft : m_softBodies) {
    if (!soft.alive) {
      continue;
    }
    soft.body.applyGravity(m_gravity);
    soft.body.update(deltaTime);
  }

  // Body vs walls (static inverseMass = 0).
  // checkCircleAABB normal points from AABB toward circle; resolve with the
  // static wall as body A and the dynamic body as B.
  thengine::PhysicsBody2D wallProxy;
  wallProxy.setMass(0.0f);
  wallProxy.restitution = 0.85f;

  for (auto &body : m_bodies) {
    if (!body.alive) {
      continue;
    }
    for (const auto &wall : m_walls) {
      thengine::Vector2 normal;
      float depth = 0.0f;
      if (thengine::Collision2D::checkCircleAABB(body.physics.position,
                                                 body.radius, wall, normal,
                                                 depth)) {
        wallProxy.position = body.physics.position - normal * body.radius;
        wallProxy.velocity = thengine::Vector2(0.0f, 0.0f);
        thengine::Collision2D::resolveCollision(wallProxy, body.physics, normal,
                                                depth);
      }
    }
  }

  for (auto &soft : m_softBodies) {
    if (!soft.alive) {
      continue;
    }
    soft.body.collideWalls(m_walls);
  }

  // Rigid / soft vs V-funnel slabs (circle–OBB).
  for (auto &body : m_bodies) {
    if (!body.alive) {
      continue;
    }
    for (const auto &slab : m_funnel) {
      thengine::Vector2 normal;
      float depth = 0.0f;
      if (thengine::Collision2D::checkCircleOBB(
              body.physics.position, body.radius, slab.position, slab.rotation,
              slab.halfWidth, slab.halfHeight, normal, depth)) {
        wallProxy.position = body.physics.position - normal * body.radius;
        wallProxy.velocity = thengine::Vector2(0.0f, 0.0f);
        thengine::Collision2D::resolveCollision(wallProxy, body.physics, normal,
                                                depth);
      }
    }
  }

  for (auto &soft : m_softBodies) {
    if (!soft.alive) {
      continue;
    }
    for (auto &node : soft.body.nodes()) {
      for (const auto &slab : m_funnel) {
        thengine::Vector2 normal;
        float depth = 0.0f;
        if (thengine::Collision2D::checkCircleOBB(
                node.position, soft.body.nodeRadius, slab.position,
                slab.rotation, slab.halfWidth, slab.halfHeight, normal,
                depth)) {
          thengine::PhysicsBody2D nodeProxy(node.position, node.mass);
          nodeProxy.velocity = node.velocity;
          nodeProxy.restitution = soft.body.restitution;
          wallProxy.position = node.position - normal * soft.body.nodeRadius;
          wallProxy.velocity = thengine::Vector2(0.0f, 0.0f);
          thengine::Collision2D::resolveCollision(wallProxy, nodeProxy, normal,
                                                  depth);
          node.position = nodeProxy.position;
          node.velocity = nodeProxy.velocity;
        }
      }
    }
  }

  // Body–body: circle–circle using bounding radii (squares/triangles approx).
  const size_t n = m_bodies.size();
  for (size_t i = 0; i < n; ++i) {
    if (!m_bodies[i].alive) {
      continue;
    }
    for (size_t j = i + 1; j < n; ++j) {
      if (!m_bodies[j].alive) {
        continue;
      }
      thengine::Vector2 normal;
      float depth = 0.0f;
      if (thengine::Collision2D::checkCircleCircle(
              m_bodies[i].physics.position, m_bodies[i].radius,
              m_bodies[j].physics.position, m_bodies[j].radius, normal,
              depth)) {
        const thengine::Vector2 rel =
            m_bodies[i].physics.velocity - m_bodies[j].physics.velocity;
        const float approach = -(rel.x * normal.x + rel.y * normal.y);
        thengine::Collision2D::resolveCollision(
            m_bodies[i].physics, m_bodies[j].physics, normal, depth);
        if (m_game && approach > 40.0f) {
          const float impactX = 0.5f * (m_bodies[i].physics.position.x +
                                        m_bodies[j].physics.position.x);
          const float intensity = std::clamp(approach / 280.0f, 0.2f, 1.2f);
          m_game->getAudio().playCollision(intensity, panAtX(impactX));
        }
      }
    }
  }

  // Soft nodes vs rigid circles (push-out so softs don't tunnel through).
  for (auto &soft : m_softBodies) {
    if (!soft.alive) {
      continue;
    }
    for (auto &body : m_bodies) {
      if (!body.alive) {
        continue;
      }
      soft.body.collideCircle(body.physics, body.radius);
    }
  }

  // Final hard clamp so fluid pressure / stacking cannot eject bodies.
  clampBodiesToArena();
}

void VectorLayer::clampBodiesToArena() {
  const thengine::Rectangle area = playArea();
  for (auto &body : m_bodies) {
    if (!body.alive || body.physics.inverseMass <= 0.0f) {
      continue; // static / infinite-mass left alone (funnel is not in m_bodies)
    }

    const float r = std::max(body.radius, 0.0f);
    const float minX = area.x + r;
    const float maxX = area.x + area.width - r;
    const float minY = area.y + r;
    const float maxY = area.y + area.height - r;

    auto &pos = body.physics.position;
    auto &vel = body.physics.velocity;

    if (minX <= maxX) {
      if (pos.x < minX) {
        pos.x = minX;
        if (vel.x < 0.0f) {
          vel.x = -vel.x; // reflect inward
        }
      } else if (pos.x > maxX) {
        pos.x = maxX;
        if (vel.x > 0.0f) {
          vel.x = -vel.x;
        }
      }
    } else {
      pos.x = area.x + area.width * 0.5f;
      vel.x = 0.0f;
    }

    if (minY <= maxY) {
      if (pos.y < minY) {
        pos.y = minY;
        if (vel.y < 0.0f) {
          vel.y = -vel.y;
        }
      } else if (pos.y > maxY) {
        pos.y = maxY;
        if (vel.y > 0.0f) {
          vel.y = -vel.y;
        }
      }
    } else {
      pos.y = area.y + area.height * 0.5f;
      vel.y = 0.0f;
    }
  }
}

void VectorLayer::updateFluid(float deltaTime) {
  if (m_fluid.particles.empty()) {
    return;
  }

  // Sync Y gravity with arena; keep a floor so fluid still pours when arrows
  // push gravity near zero.
  m_fluid.gravity = std::max(m_gravity.y, 120.0f);
  m_fluid.buoyancyPerParticle = kBuoyancyPerParticle;

  // Fresh contact counters; filled during collideObstacles via markBody.
  for (auto &body : m_bodies) {
    body.physics.clearSubmerged();
  }

  m_fluidObstacles.clear();
  m_fluidObstacles.reserve(m_funnel.size() + m_bodies.size());

  // Static funnel slabs: collide only — no buoyancy marking.
  for (const auto &slab : m_funnel) {
    thengine::FluidObstacle obs;
    obs.position = slab.position;
    obs.rotation = slab.rotation;
    obs.halfWidth = slab.halfWidth;
    obs.halfHeight = slab.halfHeight;
    obs.markBody = nullptr;
    m_fluidObstacles.push_back(obs);
  }

  for (auto &body : m_bodies) {
    if (!body.alive) {
      continue;
    }
    thengine::FluidObstacle obs;
    obs.position = body.physics.position;
    obs.rotation = body.physics.rotation;
    obs.radius = body.radius;
    // Parallel association: obstacle ↔ live PhysicsBody2D for submersion.
    obs.markBody = &body.physics;
    m_fluidObstacles.push_back(obs);
  }

  m_fluid.update(deltaTime, m_fluidObstacles, m_walls);

  // Archimedes + viscous drag from this frame's contact counts (+Y down).
  const float pr = std::max(m_fluid.particleRadius, 0.0f);
  const float particleArea = thengine::math::PI * pr * pr;
  for (auto &body : m_bodies) {
    if (!body.alive) {
      continue;
    }
    body.physics.applyFluidBuoyancy(deltaTime, m_gravity.y, particleArea,
                                    m_fluid.buoyancyPerParticle);
  }
}

void VectorLayer::updateWarpGrid(float deltaTime) {
  // Continuous wells only from SoftBody2D (Glenz). Rigid bodies leave the
  // lattice alone; explosions/bullet hits stay momentary applyExplosion only.
  for (const auto &soft : m_softBodies) {
    if (!soft.alive) {
      continue;
    }
    m_warpGrid.applyGravitationalWell(
        soft.body.centerOfMass(),
        soft.body.totalMass() * kWarpSoftWellMassScale, kWarpSoftWellRadius);
  }

  m_warpGrid.update(deltaTime);
}

void VectorLayer::spawnSparks(thengine::Vector2 position,
                              thengine::Vector2 impactDir,
                              const thengine::Color &color) {
  thengine::Vector2 base = impactDir;
  if (base.length() < 0.001f) {
    base = thengine::Vector2(1.0f, 0.0f);
  } else {
    base = base.normalized();
  }

  const int count = randInt(3, 5);
  for (int i = 0; i < count; ++i) {
    SparkLinelet s;
    s.position = position;
    const float spread = randFloat(-0.9f, 0.9f);
    const float c = std::cos(spread);
    const float sn = std::sin(spread);
    const thengine::Vector2 dir(base.x * c - base.y * sn,
                                base.x * sn + base.y * c);
    s.velocity = dir * randFloat(120.0f, 280.0f);
    s.age = 0.0f;
    s.lifetime = randFloat(0.18f, 0.32f);
    s.color = color;
    m_sparks.push_back(s);
  }
}

void VectorLayer::spawnDeathParticles(thengine::Vector2 position,
                                      const thengine::Color &color) {
  const int count = randInt(10, 20);
  for (int i = 0; i < count; ++i) {
    SparkLinelet s;
    s.position = position;
    const float angle = randFloat(0.0f, 6.2831853f);
    const thengine::Vector2 dir(std::cos(angle), std::sin(angle));
    s.velocity = dir * randFloat(90.0f, 320.0f);
    s.age = 0.0f;
    s.lifetime = randFloat(0.35f, 0.7f);
    s.color = color;
    m_sparks.push_back(s);
  }
}

VectorLayer::AquariumBody
VectorLayer::makeRigidFragment(const AquariumBody &parent,
                               thengine::Vector2 position,
                               thengine::Vector2 velocity) {
  AquariumBody frag;
  frag.kind = parent.kind;
  frag.size = parent.size * 0.5f;
  frag.color = parent.color;
  frag.alive = true;

  switch (frag.kind) {
  case ShapeKind::Circle:
    frag.radius = frag.size;
    break;
  case ShapeKind::Square:
    frag.radius = frag.size * 1.41421356f;
    break;
  case ShapeKind::Triangle:
    frag.radius = frag.size;
    break;
  }

  const float mass = std::max(0.15f, parent.physics.mass * 0.35f);
  frag.physics = thengine::PhysicsBody2D(position, mass);
  frag.physics.velocity = velocity;
  frag.physics.angularVelocity =
      parent.physics.angularVelocity + randFloat(-4.0f, 4.0f);
  frag.physics.restitution = parent.physics.restitution;
  frag.physics.tier = parent.physics.tier + 1;
  switch (frag.kind) {
  case ShapeKind::Circle:
    frag.physics.area = areaCircle(frag.size);
    break;
  case ShapeKind::Square:
    frag.physics.area = areaBox(frag.size);
    break;
  case ShapeKind::Triangle:
    frag.physics.area = areaTriangle(frag.size);
    break;
  }
  assignHealth(frag.physics, healthForRigidSize(frag.size));
  return frag;
}

VectorLayer::AquariumSoft
VectorLayer::makeSoftFragment(const AquariumSoft &parent,
                              thengine::Vector2 position) {
  AquariumSoft frag;
  frag.color = parent.color;
  frag.shape = parent.shape;
  frag.size = parent.size * 0.5f;
  frag.nodeMass = std::max(0.4f, parent.nodeMass * 0.45f);
  frag.alive = true;

  const float stiffness = parent.body.defaultStiffness;
  const float damping = parent.body.defaultDamping;
  switch (frag.shape) {
  case SoftShape::Box:
    frag.body = thengine::SoftBody2D::createBox(position, frag.size,
                                                frag.nodeMass, stiffness,
                                                damping);
    break;
  case SoftShape::Hex:
    frag.body = thengine::SoftBody2D::createRegularPolygon(
        6, position, frag.size, frag.nodeMass, stiffness, damping);
    break;
  case SoftShape::Oct:
    frag.body = thengine::SoftBody2D::createRegularPolygon(
        8, position, frag.size, frag.nodeMass, stiffness, damping);
    break;
  }
  frag.body.nodeRadius = std::max(3.0f, parent.body.nodeRadius * 0.75f);
  frag.body.restitution = parent.body.restitution;
  frag.body.tier = parent.body.tier + 1;
  assignHealth(frag.body, healthForSoftSize(frag.size));
  return frag;
}

void VectorLayer::shatterRigid(AquariumBody &body,
                               thengine::Vector2 breakCenter) {
  if (!body.alive) {
    return;
  }
  body.alive = false;

  if (body.physics.tier >= thengine::PhysicsBody2D::maxTier) {
    if (m_game) {
      m_game->getAudio().playExplosion(1.2f, panAtX(breakCenter.x));
    }
    spawnDeathParticles(breakCenter, body.color);
    m_warpGrid.applyExplosion(breakCenter, kDeathWarpForce, kDeathWarpRadius);
    return;
  }

  if (m_game) {
    m_game->getAudio().playShieldHit(panAtX(breakCenter.x));
  }

  const int pieces = randInt(2, 3);
  const thengine::Vector2 parentVel = body.physics.velocity;
  for (int i = 0; i < pieces; ++i) {
    const float angle =
        (static_cast<float>(i) / static_cast<float>(pieces)) * 6.2831853f +
        randFloat(-0.35f, 0.35f);
    const thengine::Vector2 dir(std::cos(angle), std::sin(angle));
    const thengine::Vector2 offset = dir * (body.size * 0.35f);
    thengine::Vector2 vel =
        parentVel * kShatterVelocityInherit + dir * kShatterImpulse;
    AquariumBody frag =
        makeRigidFragment(body, breakCenter + offset, vel);
    // Outward explosion impulse on top of inherited velocity.
    frag.physics.applyImpulse(dir * (kShatterImpulse * 0.35f * frag.physics.mass));
    m_pendingBodies.push_back(std::move(frag));
  }
}

void VectorLayer::shatterSoft(AquariumSoft &soft,
                              thengine::Vector2 breakCenter) {
  if (!soft.alive) {
    return;
  }
  soft.alive = false;

  if (soft.body.tier >= thengine::SoftBody2D::maxTier) {
    if (m_game) {
      m_game->getAudio().playExplosion(1.2f, panAtX(breakCenter.x));
    }
    spawnDeathParticles(breakCenter, soft.color);
    m_warpGrid.applyExplosion(breakCenter, kDeathWarpForce, kDeathWarpRadius);
    return;
  }

  if (m_game) {
    m_game->getAudio().playShieldHit(panAtX(breakCenter.x));
  }

  // Soft → two smaller SoftBodies of the same shape.
  constexpr int kSoftPieces = 2;
  thengine::Vector2 parentVel(0.0f, 0.0f);
  const auto &nodes = soft.body.nodes();
  if (!nodes.empty()) {
    for (const auto &n : nodes) {
      parentVel += n.velocity;
    }
    parentVel = parentVel / static_cast<float>(nodes.size());
  }

  for (int i = 0; i < kSoftPieces; ++i) {
    const float angle =
        (static_cast<float>(i) / static_cast<float>(kSoftPieces)) *
            6.2831853f +
        randFloat(-0.25f, 0.25f);
    const thengine::Vector2 dir(std::cos(angle), std::sin(angle));
    const thengine::Vector2 offset = dir * (soft.size * 0.4f);
    AquariumSoft frag = makeSoftFragment(soft, breakCenter + offset);
    const thengine::Vector2 kick =
        parentVel * kShatterVelocityInherit + dir * (kShatterImpulse * 0.55f);
    frag.body.applyImpulseAll(kick);
    m_pendingSoftBodies.push_back(std::move(frag));
  }
}

void VectorLayer::flushPendingBodies() {
  m_bodies.erase(std::remove_if(m_bodies.begin(), m_bodies.end(),
                                [](const AquariumBody &b) { return !b.alive; }),
                 m_bodies.end());
  m_softBodies.erase(
      std::remove_if(m_softBodies.begin(), m_softBodies.end(),
                     [](const AquariumSoft &s) { return !s.alive; }),
      m_softBodies.end());

  if (!m_pendingBodies.empty()) {
    m_bodies.insert(m_bodies.end(),
                    std::make_move_iterator(m_pendingBodies.begin()),
                    std::make_move_iterator(m_pendingBodies.end()));
    m_pendingBodies.clear();
  }
  if (!m_pendingSoftBodies.empty()) {
    m_softBodies.insert(m_softBodies.end(),
                        std::make_move_iterator(m_pendingSoftBodies.begin()),
                        std::make_move_iterator(m_pendingSoftBodies.end()));
    m_pendingSoftBodies.clear();
  }
}

bool VectorLayer::collideBulletSoft(Bullet &bullet, AquariumSoft &soft) {
  if (!soft.alive) {
    return false;
  }

  auto &nodes = soft.body.nodes();
  const std::size_t peri = soft.body.perimeterCount();
  if (peri < 3 || nodes.size() < peri) {
    return false;
  }

  std::vector<thengine::Vector2> poly;
  poly.reserve(peri);
  for (std::size_t i = 0; i < peri; ++i) {
    poly.push_back(nodes[i].position);
  }

  bool hit = thengine::Collision2D::pointInPolygon(bullet.position, poly);
  if (!hit) {
    for (std::size_t i = 0; i < peri; ++i) {
      const thengine::Vector2 d = nodes[i].position - bullet.position;
      const float r = soft.body.nodeRadius + kBulletSoftHitRadius;
      if (d.x * d.x + d.y * d.y <= r * r) {
        hit = true;
        break;
      }
    }
  }
  if (!hit) {
    return false;
  }

  // Push nearby perimeter nodes inward (toward COM).
  const thengine::Vector2 com = soft.body.centerOfMass();
  for (std::size_t i = 0; i < peri; ++i) {
    auto &node = nodes[i];
    const thengine::Vector2 toHit = node.position - bullet.position;
    const float dist = toHit.length();
    if (dist > soft.body.nodeRadius + kBulletSoftHitRadius * 1.6f) {
      continue;
    }
    thengine::Vector2 inward = com - node.position;
    const float len = inward.length();
    if (len < 0.001f) {
      continue;
    }
    inward = inward / len;
    const float falloff = 1.0f - std::clamp(dist / (kBulletSoftHitRadius * 2.0f),
                                            0.0f, 1.0f);
    // Fixed impulse: heavier nodes (Glenz) mostly local spring jiggle.
    node.applyImpulse(inward * (kSoftNodeImpulse * falloff));
  }

  soft.body.health -= randFloat(kBulletDamageMin, kBulletDamageMax);
  spawnSparks(bullet.position, bullet.velocity * -1.0f, soft.color);
  m_warpGrid.applyExplosion(bullet.position, kWarpBulletForce, kWarpBulletRadius);
  if (m_game) {
    m_game->getAudio().playCollision(0.55f, panAtX(bullet.position.x));
  }
  bullet.alive = false;

  if (soft.body.health <= 0.0f) {
    shatterSoft(soft, bullet.position);
  }
  return true;
}

bool VectorLayer::collideBulletRigid(Bullet &bullet, AquariumBody &body) {
  if (!body.alive) {
    return false;
  }

  thengine::Vector2 normal;
  float depth = 0.0f;
  if (!thengine::Collision2D::checkCircleCircle(
          bullet.position, kBulletRadius, body.physics.position, body.radius,
          normal, depth)) {
    return false;
  }

  thengine::Vector2 impulseDir = bullet.velocity;
  if (impulseDir.length() < 0.001f) {
    impulseDir = normal;
  } else {
    impulseDir = impulseDir.normalized();
  }
  // Fixed impulse → Δv ∝ 1/mass (light triangles/balls fly far).
  body.physics.applyImpulse(impulseDir * kBulletImpulse);
  body.physics.health -= randFloat(kBulletDamageMin, kBulletDamageMax);
  spawnSparks(bullet.position, impulseDir * -1.0f, body.color);
  m_warpGrid.applyExplosion(bullet.position, kWarpBulletForce, kWarpBulletRadius);
  if (m_game) {
    m_game->getAudio().playCollision(0.7f, panAtX(bullet.position.x));
  }
  bullet.alive = false;

  if (body.physics.health <= 0.0f) {
    shatterRigid(body, body.physics.position);
  }
  return true;
}

void VectorLayer::updateBullets(float deltaTime) {
  const thengine::Rectangle area = playArea();

  for (auto &spark : m_sparks) {
    spark.age += deltaTime;
    spark.position += spark.velocity * deltaTime;
    spark.velocity *= std::exp(-4.0f * deltaTime);
  }
  m_sparks.erase(std::remove_if(m_sparks.begin(), m_sparks.end(),
                                [](const SparkLinelet &s) {
                                  return s.expired();
                                }),
                 m_sparks.end());

  for (auto &bullet : m_bullets) {
    if (!bullet.alive) {
      continue;
    }
    bullet.age += deltaTime;
    bullet.position += bullet.velocity * deltaTime;

    // Destroy on outer neon frame exit.
    if (bullet.position.x < area.x ||
        bullet.position.x > area.x + area.width ||
        bullet.position.y < area.y ||
        bullet.position.y > area.y + area.height || bullet.expired()) {
      bullet.alive = false;
      continue;
    }

    for (auto &soft : m_softBodies) {
      if (!soft.alive) {
        continue;
      }
      if (collideBulletSoft(bullet, soft)) {
        break;
      }
    }
    if (!bullet.alive) {
      continue;
    }

    for (auto &body : m_bodies) {
      if (!body.alive) {
        continue;
      }
      if (collideBulletRigid(bullet, body)) {
        break;
      }
    }
  }

  m_bullets.erase(std::remove_if(m_bullets.begin(), m_bullets.end(),
                                 [](const Bullet &b) { return b.expired(); }),
                  m_bullets.end());
}

void VectorLayer::drawBullets(thengine::VectorBatch &batch) {
  const thengine::Color bulletColor(255, 255, 240, 255);
  for (const auto &bullet : m_bullets) {
    if (!bullet.alive) {
      continue;
    }
    batch.drawParticle(bullet.position, kBulletParticleSize, bulletColor);
  }
}

void VectorLayer::drawSparks(thengine::VectorBatch &batch) {
  for (const auto &spark : m_sparks) {
    const float t = 1.0f - spark.age / spark.lifetime;
    const thengine::Color c(
        spark.color.r, spark.color.g, spark.color.b,
        static_cast<uint8_t>(std::clamp(255.0f * t, 0.0f, 255.0f)));
    // Young sparks as small particles; older ones as points for density.
    if (t > 0.45f) {
      batch.drawParticle(spark.position, 2.0f + 3.0f * t, c);
    } else {
      batch.drawPoint(spark.position, c);
    }
  }
}

void VectorLayer::drawFunnel(thengine::VectorBatch &batch) {
  for (const auto &slab : m_funnel) {
    const float c = std::cos(slab.rotation);
    const float s = std::sin(slab.rotation);
    const float hw = slab.halfWidth;
    const float hh = slab.halfHeight;
    const thengine::Vector2 local[4] = {
        {-hw, -hh}, {hw, -hh}, {hw, hh}, {-hw, hh}};
    std::vector<thengine::Vector2> poly;
    poly.reserve(4);
    for (const auto &p : local) {
      poly.emplace_back(slab.position.x + p.x * c - p.y * s,
                        slab.position.y + p.x * s + p.y * c);
    }
    batch.drawPolyline(poly, kLineThickness + 1.0f, slab.color, true);
  }
}

void VectorLayer::drawBody(thengine::VectorBatch &batch,
                           const AquariumBody &body) {
  const thengine::Vector2 &p = body.physics.position;
  const float angle = body.physics.rotation;
  const float s = body.size;

  switch (body.kind) {
  case ShapeKind::Circle:
    batch.drawCircle(p, s, kLineThickness, body.color, 28);
    break;
  case ShapeKind::Square: {
    auto poly = rotatedPolygon(p, {{-s, -s}, {s, -s}, {s, s}, {-s, s}}, angle);
    batch.drawPolyline(poly, kLineThickness, body.color, true);
    break;
  }
  case ShapeKind::Triangle: {
    auto poly = rotatedPolygon(
        p,
        {{0.0f, -s},
         {s * 0.8660254f, s * 0.5f},
         {-s * 0.8660254f, s * 0.5f}},
        angle);
    batch.drawPolyline(poly, kLineThickness, body.color, true);
    break;
  }
  }
}

void VectorLayer::drawSoftBody(thengine::VectorBatch &batch,
                               const AquariumSoft &soft) {
  const auto &nodes = soft.body.nodes();
  const auto &springs = soft.body.springs();
  const std::size_t peri = soft.body.perimeterCount();
  if (peri < 3 || nodes.size() < peri) {
    return;
  }

  // Semi-transparent Glenz facets: fan from center (hub or COM) to edges.
  thengine::Vector2 hub;
  if (soft.body.hasHub() && nodes.size() > peri) {
    hub = nodes[peri].position;
  } else {
    hub = soft.body.centerOfMass();
  }

  const thengine::Color fill(soft.color.r, soft.color.g, soft.color.b,
                             kGlenzFillAlpha);
  for (std::size_t i = 0; i < peri; ++i) {
    const auto &a = nodes[i].position;
    const auto &b = nodes[(i + 1) % peri].position;
    batch.drawTriangle(hub, a, b, fill);
  }

  // Dimmer internal springs, then bright perimeter edges through bloom.
  const thengine::Color internalColor(
      static_cast<uint8_t>(soft.color.r * 0.55f),
      static_cast<uint8_t>(soft.color.g * 0.55f),
      static_cast<uint8_t>(soft.color.b * 0.55f), 180);

  for (const auto &s : springs) {
    if (s.edge) {
      continue;
    }
    const auto &a = nodes[static_cast<std::size_t>(s.i)].position;
    const auto &b = nodes[static_cast<std::size_t>(s.j)].position;
    batch.drawLine(a, b, kSoftInternalThickness, internalColor);
  }

  for (const auto &s : springs) {
    if (!s.edge) {
      continue;
    }
    const auto &a = nodes[static_cast<std::size_t>(s.i)].position;
    const auto &b = nodes[static_cast<std::size_t>(s.j)].position;
    batch.drawLine(a, b, kSoftEdgeThickness, soft.color);
  }
}

void VectorLayer::update(float deltaTime) {
  m_time += deltaTime;

  if (m_bloomBench) {
    // Keep physics moving during bench so the scene stays representative.
    integrateAndCollide(deltaTime);
    updateFluid(deltaTime);
    updateWarpGrid(deltaTime);
    updateBloomBench(deltaTime);
    return;
  }

  const thengine::Key digitKeys[5] = {
      thengine::Key::Digit0, thengine::Key::Digit1, thengine::Key::Digit2,
      thengine::Key::Digit3, thengine::Key::Digit4};

  for (int i = 0; i < 5; ++i) {
    const bool down = thengine::Input::isKeyPressed(digitKeys[i]);
    if (down && !m_prevDigit[i]) {
      applyBloomPreset(i);
    }
    m_prevDigit[i] = down;
  }

  // Rigid spawn: Middle mouse or T (LMB is ship fire).
  const bool spawnRigid =
      thengine::Input::isMouseButtonJustPressed(thengine::MouseButton::Middle) ||
      thengine::Input::isKeyJustPressed(thengine::Key::T);
  if (spawnRigid) {
    float mx = 0.0f;
    float my = 0.0f;
    thengine::Input::getMousePosition(&mx, &my);
    spawnBody(thengine::Vector2(mx, my),
              thengine::Vector2(randFloat(-220.0f, 220.0f),
                                randFloat(-220.0f, 220.0f)));
  }

  if (thengine::Input::isMouseButtonJustPressed(thengine::MouseButton::Right)) {
    float mx = 0.0f;
    float my = 0.0f;
    thengine::Input::getMousePosition(&mx, &my);
    spawnSoftBody(thengine::Vector2(mx, my));
  }

  if (thengine::Input::isKeyJustPressed(thengine::Key::G)) {
    spawnFluidBurst();
  }

  if (thengine::Input::isKeyJustPressed(thengine::Key::F)) {
    m_fluidSandMode = !m_fluidSandMode;
    m_fluid.friction = m_fluidSandMode ? kSandFriction : kFluidFriction;
    LOG_INFO() << "Fluid friction=" << m_fluid.friction
               << (m_fluidSandMode ? " (sand)" : " (fluid)");
  }

  // Explode on E — Space is reserved for continuous ship fire.
  if (thengine::Input::isKeyJustPressed(thengine::Key::E)) {
    explodeFromCenter();
  }

  if (thengine::Input::isKeyJustPressed(thengine::Key::R)) {
    resetAquarium();
  }

  // Gravity: keyboard arrows only. When a gamepad is connected the left stick
  // belongs to the ship (twin-stick move); do not dual-purpose it for gravity.
  thengine::Vector2 gravityDelta(0.0f, 0.0f);
  if (thengine::Input::isKeyPressed(thengine::Key::Left)) {
    gravityDelta.x -= kGravityStep;
  }
  if (thengine::Input::isKeyPressed(thengine::Key::Right)) {
    gravityDelta.x += kGravityStep;
  }
  if (thengine::Input::isKeyPressed(thengine::Key::Up)) {
    gravityDelta.y -= kGravityStep;
  }
  if (thengine::Input::isKeyPressed(thengine::Key::Down)) {
    gravityDelta.y += kGravityStep;
  }

  m_gravity += gravityDelta * deltaTime;
  m_gravity.x = std::clamp(m_gravity.x, -kMaxGravity, kMaxGravity);
  m_gravity.y = std::clamp(m_gravity.y, -kMaxGravity, kMaxGravity);

  if (m_ship.update(deltaTime, playArea(), m_bullets) && m_game) {
    m_game->getAudio().playLaser(thengine::audio::LaserType::PulseLaser,
                                 panAtX(m_ship.position.x));
  }
  integrateAndCollide(deltaTime);
  updateFluid(deltaTime);
  updateBullets(deltaTime);
  flushPendingBodies();
  updateWarpGrid(deltaTime);
}

void VectorLayer::render() {
  if (!m_game || !m_game->m_vectorBatch) {
    return;
  }

  if (m_bloom) {
    m_bloom->begin();
  }

  auto &batch = *m_game->m_vectorBatch;
  batch.begin(m_camera);

  // Reactive mass-spring warp grid (dim so bloom / gameplay stay readable).
  m_warpGrid.draw(batch, kWarpGridColor, 1.0f);

  // Thick neon screen-edge bounding box (play-area frame).
  const thengine::Rectangle area = playArea();
  const thengine::Color frameColor(80, 255, 220, 255);
  const float frameThick = 5.0f;
  const std::vector<thengine::Vector2> frame = {
      {area.x, area.y},
      {area.x + area.width, area.y},
      {area.x + area.width, area.y + area.height},
      {area.x, area.y + area.height},
  };
  batch.drawPolyline(frame, frameThick, frameColor, true);

  drawFunnel(batch);

  for (const auto &body : m_bodies) {
    if (!body.alive) {
      continue;
    }
    drawBody(batch, body);
  }

  for (const auto &soft : m_softBodies) {
    if (!soft.alive) {
      continue;
    }
    drawSoftBody(batch, soft);
  }

  m_fluid.render(batch);

  drawBullets(batch);
  drawSparks(batch);
  m_ship.draw(batch);

  batch.end();

  if (m_bloom) {
    m_bloom->end();
  }
}
