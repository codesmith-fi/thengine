#pragma once

#include "thengine/graphics/VectorBatch.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Rectangle.h"
#include "thengine/primitives/Vector2.h"
#include "Bullet.h"
#include <vector>

/**
 * Classic neon triangle ship for the vectorbox aquarium.
 *
 * Controls (also mirrored in HudLayer):
 * - Twin-stick gamepad: left stick move, right stick aim + auto-fire
 *   when |stick| > ~0.4. When a pad is connected, left stick is owned by
 *   the ship; gravity stays on keyboard arrows only.
 * - Keyboard/mouse: WASD move, aim at cursor, LMB held or Space fire.
 * - Space is fire (not explode); explode moved to E.
 */
struct PlayerShip {
  thengine::Vector2 position;
  thengine::Vector2 velocity;
  float aimAngle = -1.5707963f; // tip points up by default
  float fireCooldown = 0.0f;
  float size = 14.0f;

  static constexpr float kAccel = 980.0f;
  static constexpr float kDamping = 3.2f;
  static constexpr float kFireInterval = 0.09f;
  static constexpr float kBulletSpeed = 640.0f;
  static constexpr float kAimFireThreshold = 0.4f;
  static constexpr float kStickDeadzone = 0.18f;

  void reset(const thengine::Rectangle &playArea);
  /** @return true if a bullet was spawned this frame. */
  bool update(float deltaTime, const thengine::Rectangle &playArea,
              std::vector<Bullet> &outBullets);
  void draw(thengine::VectorBatch &batch) const;

  [[nodiscard]] thengine::Vector2 tip() const;
  [[nodiscard]] thengine::Vector2 forward() const;
};
