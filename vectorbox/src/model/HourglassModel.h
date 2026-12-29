#pragma once

#include "thengine/physics/ParticleFluid2D.h"
#include "thengine/primitives/Rectangle.h"
#include <cstddef>
#include <vector>

enum class LifeSupportPhase : int {
  Active = 0,
  CrtCollapse = 1,
  Dead = 2,
};

/**
 * Life-support hourglass: ParticleFluid2D sand in dual chambers.
 * Top-chamber count is remaining dive time. No input / graphics.
 */
class HourglassModel {
public:
  /** Sparse pack — air in the bulb, no brick wall. */
  static constexpr int kSandCount = 60;
  /** Visual grain radius (screen draw); physics radii are smaller. */
  static constexpr float kSandDrawRadius = 2.05f;
  static constexpr float kLocalWidth = 72.0f;
  static constexpr float kLocalHeight = 148.0f;
  static constexpr float kThroatY = kLocalHeight * 0.5f;
  static constexpr float kCollapseVerticalEnd = 0.25f;
  static constexpr float kCollapseHorizontalEnd = 0.40f;
  static constexpr float kCollapseFadeEnd = 1.20f;
  /** Half-width of open throat (full opening = 2× this). */
  [[nodiscard]] static float throatHalfWidth() noexcept;
  /** Half-height of the vertical neck channel around the throat. */
  [[nodiscard]] static float neckHalfHeight() noexcept;
  /** Inner free half-width of the upper funnel at local Y (physics + HUD). */
  [[nodiscard]] static float upperInnerHalfWidth(float localY) noexcept;
  /** Inner free half-width of the lower funnel at local Y. */
  [[nodiscard]] static float lowerInnerHalfWidth(float localY) noexcept;

  void reset();
  void update(float deltaTime);

  /** Stop sand flow after successful terminal lock. */
  void freeze();
  [[nodiscard]] bool frozen() const { return m_frozen; }

  [[nodiscard]] LifeSupportPhase phase() const { return m_phase; }
  [[nodiscard]] bool isCollapsing() const {
    return m_phase == LifeSupportPhase::CrtCollapse;
  }
  [[nodiscard]] bool isDead() const { return m_phase == LifeSupportPhase::Dead; }
  [[nodiscard]] bool isPlaying() const {
    return m_phase == LifeSupportPhase::Active;
  }

  /** Seconds into CRT collapse (0 when not collapsing/dead). */
  [[nodiscard]] float collapseElapsed() const { return m_collapseElapsed; }
  /** Normalized collapse progress over full CRT sequence [0,1]. */
  [[nodiscard]] float collapseNorm() const;

  [[nodiscard]] int particlesInTopChamber() const { return m_topCount; }
  [[nodiscard]] int sandCount() const {
    return static_cast<int>(m_fluid.particles.size());
  }
  /** 1 = full top, 0 = empty. */
  [[nodiscard]] float lifeRatio() const;
  /** 0 = calm, 1 = critical (drives glitch). */
  [[nodiscard]] float urgency() const;

  [[nodiscard]] const thengine::ParticleFluid2D &fluid() const { return m_fluid; }
  [[nodiscard]] const std::vector<thengine::Rectangle> &walls() const {
    return m_walls;
  }

private:
  void buildGeometry();
  void fillTopChamber();
  void recountTop();
  void beginCollapse();

  thengine::ParticleFluid2D m_fluid;
  /** Outer AABB frame only — keeps ParticleFluid2D arena bounds sane. */
  std::vector<thengine::Rectangle> m_walls;
  /** Funnel slabs as obstacles (not frame walls). */
  std::vector<thengine::FluidObstacle> m_funnel;
  LifeSupportPhase m_phase = LifeSupportPhase::Active;
  bool m_frozen = false;
  int m_topCount = 0;
  float m_collapseElapsed = 0.0f;
  float m_sandClock = 0.0f;
};
