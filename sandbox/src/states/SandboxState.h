#pragma once
#include "thengine/core/GameState.h"
#include <memory>

class SandboxGame;

class SandboxState : public thengine::GameState {
public:
    explicit SandboxState(SandboxGame* game);
    ~SandboxState() override = default;

    void onEnter() override;
    void onExit() override;

    bool update(float deltaTime) override;
};
