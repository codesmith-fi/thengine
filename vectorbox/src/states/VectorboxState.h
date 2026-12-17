#pragma once

#include "thengine/core/GameState.h"

class VectorboxGame;

class VectorboxState : public thengine::GameState {
public:
  explicit VectorboxState(VectorboxGame *game);
  ~VectorboxState() override = default;

  void onEnter() override;
  void onExit() override;

  bool update(float deltaTime) override;

private:
  VectorboxGame *m_game = nullptr;
};
