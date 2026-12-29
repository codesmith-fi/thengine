#include "HourglassModel.h"

#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include <algorithm>
#include <cmath>
#include <span>

namespace {

constexpr float kSandGravity = 220.0f;
/** Collision radius under draw size so grains can roll past each other. */
constexpr float kSandRadius = 1.55f;
constexpr float kSandFriction = 0.55f;
/** The sand is simulated in fixed steps, so the flow does not depend on FPS. */
constexpr float kSandStep = 1.0f / 60.0f;
/** Simulated seconds per real second: paces the glass to about a minute. */
constexpr float kSandTimeScale = 1.0f / 10.0f;
/**
 * Full throat gap = 2×half. Must be ≥ 3×r so a grain always fits with margin.
 * 2×6.0 = 12 ≥ 3×1.55.
 */
constexpr float kThroatHalf = 6.0f;
/** Vertical neck height (full); walls are parallel here — no pinch to a point. */
constexpr float kNeckHeight = 14.0f;
constexpr float kWallThick = 10.0f;
constexpr float kLidThickness = 4.0f;
constexpr float kBulbInset = 4.0f;
constexpr int kFunnelSteps = 24;
/** Per-grain radius jitter (±10%) breaks hexagonal crystallization. */
constexpr float kRadiusJitter = 0.10f;
/** Keep spawn centers ≥ 1.5×r from walls / neck. */
constexpr float kSpawnWallMargin = 1.5f * kSandRadius * (1.0f + kRadiusJitter);

const thengine::Color kSandColor(255, 190, 70, 255);

float grainRadiusScale(int index) noexcept {
  unsigned x = static_cast<unsigned>(index + 1) * 747796405u + 2891336453u;
  x = (x ^ (x >> 16)) * 0x7feb352du;
  x = (x ^ (x >> 15)) * 0x846ca68bu;
  x ^= x >> 16;
  const float u = static_cast<float>(x & 0xFFFFFFu) / static_cast<float>(0xFFFFFFu);
  return 1.0f + (u * 2.0f - 1.0f) * kRadiusJitter;
}

thengine::FluidObstacle makeSlab(float x, float y, float w, float h) {
  thengine::FluidObstacle o;
  o.position = thengine::Vector2(x + w * 0.5f, y + h * 0.5f);
  o.rotation = 0.0f;
  o.halfWidth = std::max(w * 0.5f, 0.5f);
  o.halfHeight = std::max(h * 0.5f, 0.5f);
  o.radius = 0.0f;
  return o;
}

float neckTopY() noexcept {
  return HourglassModel::kThroatY - kNeckHeight * 0.5f;
}

float neckBotY() noexcept {
  return HourglassModel::kThroatY + kNeckHeight * 0.5f;
}

float bulbHalf() noexcept {
  return HourglassModel::kLocalWidth * 0.5f - kBulbInset;
}

void pushSideSlabs(std::vector<thengine::FluidObstacle> &out, float y0,
                   float y1, float half) {
  const float midX = HourglassModel::kLocalWidth * 0.5f;
  const float leftW = midX - half;
  const float bandH = y1 - y0;
  if (leftW <= 0.5f || bandH <= 0.5f) {
    return;
  }
  out.push_back(makeSlab(0.0f, y0, leftW, bandH));
  out.push_back(makeSlab(midX + half, y0, leftW, bandH));
}

} // namespace

float HourglassModel::throatHalfWidth() noexcept { return kThroatHalf; }

float HourglassModel::neckHalfHeight() noexcept { return kNeckHeight * 0.5f; }

float HourglassModel::upperInnerHalfWidth(float localY) noexcept {
  const float neckTop = neckTopY();
  if (localY >= neckTop) {
    return kThroatHalf;
  }
  const float y0 = kLidThickness;
  const float span = std::max(neckTop - y0, 1.0f);
  const float t = std::clamp((localY - y0) / span, 0.0f, 1.0f);
  // Linear trapezoid: wide lid → throat at neck top (steep ~67° walls).
  return bulbHalf() + (kThroatHalf - bulbHalf()) * t;
}

float HourglassModel::lowerInnerHalfWidth(float localY) noexcept {
  const float h = kLocalHeight;
  const float neckBot = neckBotY();
  if (localY <= neckBot) {
    return kThroatHalf;
  }
  const float y1 = h - 4.0f;
  const float span = std::max(y1 - neckBot, 1.0f);
  const float t = std::clamp((localY - neckBot) / span, 0.0f, 1.0f);
  return kThroatHalf + (bulbHalf() - kThroatHalf) * t;
}

void HourglassModel::buildGeometry() {
  m_walls.clear();
  m_funnel.clear();
  const float w = kLocalWidth;
  const float h = kLocalHeight;
  const float t = kWallThick;
  const float midX = w * 0.5f;
  const float neckTop = neckTopY();
  const float neckBot = neckBotY();

  m_walls.push_back(thengine::Rectangle(-t, -t, w + 2.0f * t, t));
  m_walls.push_back(thengine::Rectangle(-t, h, w + 2.0f * t, t));
  m_walls.push_back(thengine::Rectangle(-t, -t, t, h + 2.0f * t));
  m_walls.push_back(thengine::Rectangle(w, -t, t, h + 2.0f * t));

  m_funnel.push_back(makeSlab(0.0f, 0.0f, w, kLidThickness));

  // Upper trapezoid: side fills follow upperInnerHalfWidth (never below throat).
  for (int i = 0; i < kFunnelSteps; ++i) {
    const float u0 = static_cast<float>(i) / static_cast<float>(kFunnelSteps);
    const float u1 = static_cast<float>(i + 1) / static_cast<float>(kFunnelSteps);
    const float y0 = kLidThickness + (neckTop - kLidThickness) * u0;
    const float y1 = kLidThickness + (neckTop - kLidThickness) * u1;
    const float half = std::max(
        kThroatHalf,
        std::min(upperInnerHalfWidth(y0), upperInnerHalfWidth(y1)));
    pushSideSlabs(m_funnel, y0, y1, half);
  }

  // Vertical neck channel — parallel walls, open through-gap.
  {
    const float leftW = midX - kThroatHalf;
    if (leftW > 0.5f && kNeckHeight > 0.5f) {
      m_funnel.push_back(makeSlab(0.0f, neckTop, leftW, kNeckHeight));
      m_funnel.push_back(
          makeSlab(midX + kThroatHalf, neckTop, leftW, kNeckHeight));
    }
  }

  // Lower trapezoid — opens from neck; first band stays at throat half.
  for (int i = 0; i < kFunnelSteps; ++i) {
    const float u0 = static_cast<float>(i) / static_cast<float>(kFunnelSteps);
    const float u1 = static_cast<float>(i + 1) / static_cast<float>(kFunnelSteps);
    const float y0 = neckBot + (h - 2.0f - neckBot) * u0;
    const float y1 = neckBot + (h - 2.0f - neckBot) * u1;
    const float half = std::max(
        kThroatHalf,
        std::min(lowerInnerHalfWidth(y0), lowerInnerHalfWidth(y1)));
    pushSideSlabs(m_funnel, y0, y1, half);
  }
}

void HourglassModel::fillTopChamber() {
  m_fluid.clear();
  m_fluid.gravity = kSandGravity;
  m_fluid.particleRadius = kSandRadius * (1.0f + kRadiusJitter);
  m_fluid.friction = kSandFriction;
  m_fluid.solverIterations = 1;
  m_fluid.maxParticles = static_cast<std::size_t>(kSandCount) + 16;
  m_fluid.separationScale = 0.40f;
  m_fluid.velocityDamping = 0.85f;

  const float midX = kLocalWidth * 0.5f;
  const float neckTop = neckTopY();
  // Narrow tall central pack — settles into the funnel without wall wedging.
  constexpr float kPackHalf = 9.0f;
  constexpr float kColPitch = 3.6f;
  constexpr float kRowPitch = 3.4f;
  const float yMin = kLidThickness + kSpawnWallMargin + 2.0f;
  const float yMax = neckTop - kSpawnWallMargin * 2.0f;

  int spawned = 0;
  for (int row = 0; row < 22 && spawned < kSandCount; ++row) {
    const float y = yMin + static_cast<float>(row) * kRowPitch;
    if (y > yMax) {
      break;
    }
    const float freeHalf =
        upperInnerHalfWidth(y) - kSpawnWallMargin;
    if (freeHalf <= kSandRadius) {
      continue;
    }
    const float packHalf = std::min(kPackHalf, freeHalf);
    const int cols = std::max(
        1, static_cast<int>(std::floor((packHalf * 2.0f) / kColPitch)) + 1);
    for (int col = 0; col < cols && spawned < kSandCount; ++col) {
      const float x =
          midX - packHalf + static_cast<float>(col) * kColPitch +
          (row & 1 ? kColPitch * 0.5f : 0.0f);
      if (std::abs(x - midX) > packHalf) {
        continue;
      }
      // Bounding trapezoid check — reject anything near the slanted glass.
      if (std::abs(x - midX) >= freeHalf) {
        continue;
      }
      const std::size_t before = m_fluid.particles.size();
      m_fluid.spawnBurst(thengine::Vector2(x, y), 1, kSandColor, 0.4f,
                         thengine::Vector2(0.0f, 2.0f), m_funnel);
      if (m_fluid.particles.size() > before) {
        auto &grain = m_fluid.particles.back();
        grain.radius = kSandRadius * grainRadiusScale(spawned);
        ++spawned;
      }
    }
  }
}

void HourglassModel::recountTop() {
  m_topCount = 0;
  const float neckTop = neckTopY();
  for (const auto &p : m_fluid.particles) {
    if (p.position.y < neckTop) {
      ++m_topCount;
    }
  }
}

void HourglassModel::reset() {
  m_phase = LifeSupportPhase::Active;
  m_frozen = false;
  m_collapseElapsed = 0.0f;
  m_sandClock = 0.0f;
  buildGeometry();
  fillTopChamber();
  recountTop();
}

void HourglassModel::freeze() {
  m_frozen = true;
  m_fluid.gravity = 0.0f;
  for (auto &p : m_fluid.particles) {
    p.velocity = thengine::Vector2(0.0f, 0.0f);
    p.oldPosition = p.position;
    p.isSleeping = true;
  }
}

void HourglassModel::beginCollapse() {
  m_phase = LifeSupportPhase::CrtCollapse;
  m_collapseElapsed = 0.0f;
  freeze();
}

float HourglassModel::collapseNorm() const {
  if (m_phase == LifeSupportPhase::Active) {
    return 0.0f;
  }
  return std::clamp(m_collapseElapsed / kCollapseFadeEnd, 0.0f, 1.0f);
}

float HourglassModel::lifeRatio() const {
  return std::clamp(static_cast<float>(m_topCount) /
                        static_cast<float>(std::max(1, kSandCount)),
                    0.0f, 1.0f);
}

float HourglassModel::urgency() const {
  const float life = lifeRatio();
  if (life > 0.40f) {
    return std::clamp((0.55f - life) / 0.15f, 0.0f, 0.35f);
  }
  return std::clamp(1.0f - life / 0.40f, 0.35f, 1.0f);
}

void HourglassModel::update(float deltaTime) {
  if (deltaTime <= 0.0f) {
    return;
  }

  if (m_phase == LifeSupportPhase::CrtCollapse) {
    m_collapseElapsed += deltaTime;
    if (m_collapseElapsed >= kCollapseFadeEnd) {
      m_phase = LifeSupportPhase::Dead;
      m_collapseElapsed = kCollapseFadeEnd;
    }
    return;
  }

  if (m_phase == LifeSupportPhase::Dead || m_frozen) {
    return;
  }

  // A hitch must not dump seconds of sand at once.
  m_sandClock += std::min(deltaTime, 0.1f) * kSandTimeScale;
  while (m_sandClock >= kSandStep) {
    m_sandClock -= kSandStep;
    // A sleeping particle is only woken by a fast mover, which sand never is:
    // left asleep, grains hang in mid-air and the neck stays blocked.
    for (auto &grain : m_fluid.particles) {
      grain.isSleeping = false;
      grain.sleepTimer = 0.0f;
    }
    m_fluid.update(kSandStep, m_funnel, m_walls);
  }
  recountTop();

  if (m_topCount <= 0) {
    beginCollapse();
  }
}
