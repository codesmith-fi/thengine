#pragma once

#include "thengine/core/GameStateLayer.h"

class VectorboxGame;

/** Near-black clear so neon vectors bloom cleanly. */
class DreamBlastClearLayer : public thengine::GameStateLayer {
public:
  explicit DreamBlastClearLayer(VectorboxGame *game);
  ~DreamBlastClearLayer() override = default;

  void update(float deltaTime) override;
  void render() override;

private:
  VectorboxGame *m_game;
};
