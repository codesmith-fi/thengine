#pragma once

#include "thengine/core/GameStateLayer.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/view/Camera2D.h"

class VectorboxGame;
class SpaceRogueState;

namespace thengine {
class VectorBatch;
}

/**
 * CRT oscilloscope view for the SpaceRogue terminal hacking session.
 * Presentation only — reads SignalHackingModel, never mutates sim rules.
 */
class SignalHackingOverlay : public thengine::GameStateLayer {
public:
  SignalHackingOverlay(VectorboxGame *game, SpaceRogueState *state);
  ~SignalHackingOverlay() override = default;

  void update(float deltaTime) override;
  void render() override;

private:
  void drawFrame(thengine::VectorBatch &batch, float x0, float y0, float x1,
                 float y1) const;
  void drawGrid(thengine::VectorBatch &batch, float x0, float y0, float x1,
                float y1) const;
  void drawWave(thengine::VectorBatch &batch, float x0, float y0, float x1,
                float y1, bool target) const;
  void drawMeters(thengine::VectorBatch &batch, float x0, float y0, float x1,
                  float y1) const;

  VectorboxGame *m_game = nullptr;
  SpaceRogueState *m_state = nullptr;
  thengine::Camera2D m_camera;
};
