#pragma once

#include "thengine/core/GameState.h"
#include <memory>

class VectorboxGame;

class DreamBlastState : public thengine::GameState {
public:
  explicit DreamBlastState(VectorboxGame *game);
  ~DreamBlastState() override = default;

  void onEnter() override;
  void onExit() override;

  bool update(float deltaTime) override;

private:
  VectorboxGame *m_game = nullptr;
};
