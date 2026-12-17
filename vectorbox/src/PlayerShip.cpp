#include "PlayerShip.h"
#include "thengine/Input.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr float kShipLineThickness = 2.75f;
const thengine::Color kShipColor(180, 240, 255, 255); // electric blue-white

thengine::Vector2 stickWithDeadzone(float x, float y, float deadzone) {
  const float mag = std::sqrt(x * x + y * y);
  if (mag < deadzone) {
    return thengine::Vector2(0.0f, 0.0f);
  }
  // Rescale so values past the deadzone use the full [0,1] range.
  const float scale = (mag - deadzone) / (1.0f - deadzone);
  return thengine::Vector2(x, y).normalized() * std::min(scale, 1.0f);
}

} // namespace

void PlayerShip::reset(const thengine::Rectangle &playArea) {
  position = thengine::Vector2(playArea.x + playArea.width * 0.5f,
                               playArea.y + playArea.height * 0.5f);
  velocity = thengine::Vector2(0.0f, 0.0f);
  aimAngle = -1.5707963f;
  fireCooldown = 0.0f;
}

thengine::Vector2 PlayerShip::forward() const {
  return thengine::Vector2(std::cos(aimAngle), std::sin(aimAngle));
}

thengine::Vector2 PlayerShip::tip() const {
  return position + forward() * size;
}

bool PlayerShip::update(float deltaTime, const thengine::Rectangle &playArea,
                        std::vector<Bullet> &outBullets) {
  thengine::Vector2 moveInput(0.0f, 0.0f);
  bool wantFire = false;
  bool fired = false;
  bool haveAim = false;
  thengine::Vector2 aimDir = forward();

  const bool pad = thengine::Input::isGamepadConnected(0);
  if (pad) {
    const float lx = thengine::Input::getGamepadAxis(thengine::GamepadAxis::LeftX, 0);
    const float ly = thengine::Input::getGamepadAxis(thengine::GamepadAxis::LeftY, 0);
    moveInput += stickWithDeadzone(lx, ly, kStickDeadzone);

    const float rx = thengine::Input::getGamepadAxis(thengine::GamepadAxis::RightX, 0);
    const float ry = thengine::Input::getGamepadAxis(thengine::GamepadAxis::RightY, 0);
    const thengine::Vector2 rightStick = stickWithDeadzone(rx, ry, kStickDeadzone);
    const float rightMag = rightStick.length();
    if (rightMag > 0.001f) {
      aimDir = rightStick.normalized();
      haveAim = true;
      if (rightMag >= kAimFireThreshold) {
        wantFire = true;
      }
    }
  }

  if (thengine::Input::isKeyPressed(thengine::Key::W)) {
    moveInput.y -= 1.0f;
  }
  if (thengine::Input::isKeyPressed(thengine::Key::S)) {
    moveInput.y += 1.0f;
  }
  if (thengine::Input::isKeyPressed(thengine::Key::A)) {
    moveInput.x -= 1.0f;
  }
  if (thengine::Input::isKeyPressed(thengine::Key::D)) {
    moveInput.x += 1.0f;
  }

  // Mouse aim is always available as a fallback / hybrid with keyboard.
  {
    float mx = 0.0f;
    float my = 0.0f;
    thengine::Input::getMousePosition(&mx, &my);
    const thengine::Vector2 toMouse(mx - position.x, my - position.y);
    if (toMouse.length() > 4.0f && !haveAim) {
      aimDir = toMouse.normalized();
      haveAim = true;
    }
  }

  if (thengine::Input::isMouseButtonPressed(thengine::MouseButton::Left) ||
      thengine::Input::isKeyPressed(thengine::Key::Space)) {
    wantFire = true;
  }

  const float moveMag = moveInput.length();
  if (moveMag > 1.0f) {
    moveInput = moveInput / moveMag;
  }

  velocity += moveInput * (kAccel * deltaTime);
  // Light exponential damping toward stop when no thrust.
  const float damp = std::exp(-kDamping * deltaTime);
  velocity *= damp;

  position += velocity * deltaTime;

  // Clamp inside neon bounding box with a small margin for the hull.
  const float margin = size * 0.85f;
  position.x = std::clamp(position.x, playArea.x + margin,
                          playArea.x + playArea.width - margin);
  position.y = std::clamp(position.y, playArea.y + margin,
                          playArea.y + playArea.height - margin);

  if (haveAim) {
    aimAngle = std::atan2(aimDir.y, aimDir.x);
  }

  fireCooldown = std::max(0.0f, fireCooldown - deltaTime);
  if (wantFire && fireCooldown <= 0.0f) {
    Bullet b;
    const thengine::Vector2 fwd = forward();
    b.position = tip();
    b.velocity = fwd * kBulletSpeed + velocity * 0.25f;
    b.age = 0.0f;
    b.lifetime = 1.75f;
    b.alive = true;
    outBullets.push_back(b);
    fireCooldown = kFireInterval;
    fired = true;
  }
  return fired;
}

void PlayerShip::draw(thengine::VectorBatch &batch) const {
  const thengine::Vector2 fwd = forward();
  // Perpendicular for a sharp classic triangle (nose, left wing, right wing).
  const thengine::Vector2 right(-fwd.y, fwd.x);
  const thengine::Vector2 nose = position + fwd * size;
  const thengine::Vector2 leftWing = position - fwd * (size * 0.65f) - right * (size * 0.55f);
  const thengine::Vector2 rightWing =
      position - fwd * (size * 0.65f) + right * (size * 0.55f);

  // Soft aim/fire sensor cone ahead of the nose.
  constexpr float kConeHalf = 0.42f;
  constexpr float kConeRadius = 38.0f;
  const float coneStart = aimAngle - kConeHalf;
  const float coneEnd = aimAngle + kConeHalf;
  const float fireGlow =
      fireCooldown > 0.0f
          ? std::clamp(1.0f - fireCooldown / kFireInterval, 0.0f, 1.0f)
          : 0.35f;
  const uint8_t coneAlpha =
      static_cast<uint8_t>(std::clamp(28.0f + 70.0f * fireGlow, 0.0f, 255.0f));
  batch.fillPieSector(position, kConeRadius, coneStart, coneEnd,
                      thengine::Color(120, 220, 255, coneAlpha), 12);
  batch.drawArc(position, kConeRadius, coneStart, coneEnd, 1.6f,
                thengine::Color(180, 240, 255,
                                static_cast<uint8_t>(90 + 120 * fireGlow)),
                12);
  // Inner glowing ring near the hull for bloom pop.
  batch.drawArc(position, size * 1.35f, coneStart, coneEnd, 2.2f,
                thengine::Color(255, 255, 255,
                                static_cast<uint8_t>(60 + 140 * fireGlow)),
                8);

  const std::vector<thengine::Vector2> hull = {nose, leftWing, rightWing};
  batch.drawPolyline(hull, kShipLineThickness, kShipColor, true);

  // Bright tip accent for bloom.
  batch.drawLine(nose, nose - fwd * (size * 0.35f), 1.5f,
                 thengine::Color(255, 255, 255, 255));
}
