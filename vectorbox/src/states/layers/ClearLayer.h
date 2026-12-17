#pragma once

#include "thengine/core/GameStateLayer.h"

class VectorboxGame;

class ClearLayer : public thengine::GameStateLayer {
public:
  explicit ClearLayer(VectorboxGame *game);
  ~ClearLayer() override = default;

  void update(float deltaTime) override;
  void render() override;

private:
  VectorboxGame *m_game;
};
