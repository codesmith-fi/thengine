#pragma once

#include "model/SpaceRogueModel.h"
#include "thengine/core/GameState.h"
#include <memory>

class VectorboxGame;

/**
 * SpaceRogue controller: movement, hacking, life-support hourglass.
 * Does not draw.
 */
class SpaceRogueState : public thengine::GameState {
public:
  explicit SpaceRogueState(VectorboxGame *game);
  ~SpaceRogueState() override = default;

  void onEnter() override;
  void onExit() override;

  bool update(float deltaTime) override;

  [[nodiscard]] const SpaceRogueModel &model() const { return m_model; }

  /** Interpolated eye position in tile space (cell centers). */
  [[nodiscard]] float cameraX() const { return m_camX; }
  [[nodiscard]] float cameraY() const { return m_camY; }
  /** Radians; 0 = North (−Z / −gridY). */
  [[nodiscard]] float cameraYaw() const { return m_camYaw; }

  [[nodiscard]] bool cameraBusy() const { return m_camT < 1.0f; }
  [[nodiscard]] bool isHacking() const {
    return m_model.hacking().sessionOpen();
  }
  [[nodiscard]] bool isLifeSupportDown() const {
    return m_model.isLifeSupportDown();
  }

private:
  void syncCameraTargetsFromModel();
  void snapCameraToModel();
  void updateCamera(float deltaTime);
  void handleGameplayInput();
  void handleHackingInput();
  void handleCollapseInput();
  void handleStateHotkeys();
  void restartDive();

  VectorboxGame *m_game = nullptr;
  SpaceRogueModel m_model;

  float m_camX = 0.0f;
  float m_camY = 0.0f;
  float m_camYaw = 0.0f;

  float m_camFromX = 0.0f;
  float m_camFromY = 0.0f;
  float m_camFromYaw = 0.0f;
  float m_camToX = 0.0f;
  float m_camToY = 0.0f;
  float m_camToYaw = 0.0f;
  float m_camT = 1.0f;

  /** Held A/D / arrows accumulate for smooth CRT dialing. */
  float m_hackAdjustHold = 0.0f;
};
