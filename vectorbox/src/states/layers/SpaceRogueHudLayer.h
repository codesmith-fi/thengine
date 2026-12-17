#pragma once

#include "thengine/core/GameStateLayer.h"

class VectorboxGame;
class SpaceRogueState;

class SpaceRogueHudLayer : public thengine::GameStateLayer {
public:
  SpaceRogueHudLayer(VectorboxGame *game, SpaceRogueState *state);
  ~SpaceRogueHudLayer() override = default;

  void update(float deltaTime) override;
  void render() override;

private:
  VectorboxGame *m_game = nullptr;
  SpaceRogueState *m_state = nullptr;
};
