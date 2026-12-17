#pragma once

#include "thengine/core/GameStateLayer.h"

class VectorboxGame;

class DreamBlastHudLayer : public thengine::GameStateLayer {
public:
  explicit DreamBlastHudLayer(VectorboxGame *game);
  ~DreamBlastHudLayer() override = default;

  void update(float deltaTime) override;
  void render() override;

private:
  VectorboxGame *m_game;
};
