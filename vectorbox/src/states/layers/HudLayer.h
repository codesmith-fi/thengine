#pragma once

#include "thengine/core/GameStateLayer.h"

class VectorboxGame;

class HudLayer : public thengine::GameStateLayer {
public:
  explicit HudLayer(VectorboxGame *game);
  ~HudLayer() override = default;

  void update(float deltaTime) override;
  void render() override;

private:
  VectorboxGame *m_game;
};
