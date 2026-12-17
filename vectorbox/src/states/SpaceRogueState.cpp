#include "SpaceRogueState.h"
#include "VectorboxGame.h"
#include "layers/ClearLayer.h"
#include "layers/SignalHackingOverlay.h"
#include "layers/SpaceRogueHudLayer.h"
#include "layers/SpaceRogueLayer.h"
#include "thengine/DebugLogger.h"
#include "thengine/Input.h"
#include "thengine/math/Math.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr float kCameraLerpSeconds = 0.12f;
constexpr float kHackAdjustRate = 14.0f; // steps / second while held

float yawForFacing(int facing) {
  return static_cast<float>(facing & 3) * thengine::math::degToRad(90.0f);
}

float shortestYawDelta(float from, float to) {
  float d = to - from;
  while (d > thengine::math::PI) {
    d -= thengine::math::TWO_PI;
  }
  while (d < -thengine::math::PI) {
    d += thengine::math::TWO_PI;
  }
  return d;
}

float easeInOut(float t) {
  t = std::clamp(t, 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

} // namespace

SpaceRogueState::SpaceRogueState(VectorboxGame *game)
    : thengine::GameState(), m_game(game) {
  m_model.reset();
  snapCameraToModel();

  addLayer(std::make_shared<ClearLayer>(game));
  addLayer(std::make_shared<SpaceRogueLayer>(game, this));
  addLayer(std::make_shared<SignalHackingOverlay>(game, this));
  addLayer(std::make_shared<SpaceRogueHudLayer>(game, this));
}

void SpaceRogueState::onEnter() {
  LOG_INFO() << "[STATE] Entered SpaceRogue State (id 2).";
}

void SpaceRogueState::onExit() {
  m_model.endHacking();
  LOG_INFO() << "[STATE] Exited SpaceRogue State.";
}

void SpaceRogueState::syncCameraTargetsFromModel() {
  m_camFromX = m_camX;
  m_camFromY = m_camY;
  m_camFromYaw = m_camYaw;

  m_camToX = static_cast<float>(m_model.gridX()) + 0.5f;
  m_camToY = static_cast<float>(m_model.gridY()) + 0.5f;

  const float desired = yawForFacing(m_model.facing());
  m_camToYaw = m_camFromYaw + shortestYawDelta(m_camFromYaw, desired);
  m_camT = 0.0f;
}

void SpaceRogueState::snapCameraToModel() {
  m_camX = static_cast<float>(m_model.gridX()) + 0.5f;
  m_camY = static_cast<float>(m_model.gridY()) + 0.5f;
  m_camYaw = yawForFacing(m_model.facing());
  m_camFromX = m_camToX = m_camX;
  m_camFromY = m_camToY = m_camY;
  m_camFromYaw = m_camToYaw = m_camYaw;
  m_camT = 1.0f;
}

void SpaceRogueState::updateCamera(float deltaTime) {
  if (m_camT >= 1.0f) {
    m_camX = m_camToX;
    m_camY = m_camToY;
    m_camYaw = m_camToYaw;
    return;
  }

  m_camT = std::min(1.0f, m_camT + deltaTime / kCameraLerpSeconds);
  const float u = easeInOut(m_camT);
  m_camX = m_camFromX + (m_camToX - m_camFromX) * u;
  m_camY = m_camFromY + (m_camToY - m_camFromY) * u;
  m_camYaw = m_camFromYaw + (m_camToYaw - m_camFromYaw) * u;
}

void SpaceRogueState::restartDive() {
  m_model.reset();
  snapCameraToModel();
  m_hackAdjustHold = 0.0f;
  LOG_INFO() << "SpaceRogue: dive restarted.";
}

void SpaceRogueState::handleStateHotkeys() {
  if (!m_game || isHacking() || isLifeSupportDown()) {
    return;
  }
  if (thengine::Input::isKeyJustPressed(thengine::Key::F1)) {
    m_game->switchToState(0);
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::F2)) {
    m_game->switchToState(1);
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::F3)) {
    m_game->switchToState(2);
  }
}

void SpaceRogueState::handleCollapseInput() {
  if (thengine::Input::isKeyJustPressed(thengine::Key::R)) {
    restartDive();
  }
}

void SpaceRogueState::handleHackingInput() {
  auto &hack = m_model.hacking();

  if (thengine::Input::isKeyJustPressed(thengine::Key::Escape) ||
      thengine::Input::isKeyJustPressed(thengine::Key::E)) {
    m_model.endHacking();
    m_hackAdjustHold = 0.0f;
    return;
  }

  if (thengine::Input::isKeyJustPressed(thengine::Key::Digit1)) {
    hack.selectParam(HackParam::Frequency);
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::Digit2)) {
    hack.selectParam(HackParam::Amplitude);
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::Digit3)) {
    hack.selectParam(HackParam::Phase);
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::Tab)) {
    hack.cycleParam(1);
  }
}

void SpaceRogueState::handleGameplayInput() {
  if (isHacking() || isLifeSupportDown() || cameraBusy()) {
    return;
  }

  bool moved = false;

  if (m_model.atTerminal() &&
      (thengine::Input::isKeyJustPressed(thengine::Key::Space) ||
       thengine::Input::isKeyJustPressed(thengine::Key::E))) {
    if (m_model.tryBeginHacking()) {
      LOG_INFO() << "SpaceRogue: terminal hacking session opened.";
      m_hackAdjustHold = 0.0f;
    }
    return;
  }

  if (thengine::Input::isKeyJustPressed(thengine::Key::W)) {
    moved = m_model.tryStepForward();
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::S)) {
    moved = m_model.tryStepBackward();
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::Q)) {
    moved = m_model.tryStrafeLeft();
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::E)) {
    moved = m_model.tryStrafeRight();
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::A)) {
    m_model.turnLeft();
    moved = true;
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::D)) {
    m_model.turnRight();
    moved = true;
  } else if (thengine::Input::isKeyJustPressed(thengine::Key::R)) {
    restartDive();
    return;
  }

  if (moved) {
    syncCameraTargetsFromModel();
  }
}

bool SpaceRogueState::update(float deltaTime) {
  if (isLifeSupportDown()) {
    handleCollapseInput();
    m_model.update(deltaTime);
    return thengine::GameState::update(deltaTime);
  }

  if (isHacking()) {
    handleHackingInput();
    float dir = 0.0f;
    if (thengine::Input::isKeyPressed(thengine::Key::A) ||
        thengine::Input::isKeyPressed(thengine::Key::Left)) {
      dir -= 1.0f;
    }
    if (thengine::Input::isKeyPressed(thengine::Key::D) ||
        thengine::Input::isKeyPressed(thengine::Key::Right)) {
      dir += 1.0f;
    }
    if (dir != 0.0f) {
      m_hackAdjustHold += dir * kHackAdjustRate * deltaTime;
      while (m_hackAdjustHold >= 1.0f) {
        m_model.hacking().adjustSelected(1.0f);
        m_hackAdjustHold -= 1.0f;
      }
      while (m_hackAdjustHold <= -1.0f) {
        m_model.hacking().adjustSelected(-1.0f);
        m_hackAdjustHold += 1.0f;
      }
    } else {
      m_hackAdjustHold = 0.0f;
    }
  } else {
    if (thengine::Input::isKeyPressed(thengine::Key::Escape)) {
      LOG_INFO() << "ESCAPE pressed, exiting vectorbox.";
      return false;
    }
    handleStateHotkeys();
    handleGameplayInput();
    updateCamera(deltaTime);
  }

  m_model.update(deltaTime);
  return thengine::GameState::update(deltaTime);
}
