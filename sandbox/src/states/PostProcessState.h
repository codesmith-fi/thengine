#pragma once
#include "thengine/core/GameState.h"

class SandboxGame;

/** Example: 3D scene -> offscreen render target -> vignette shader -> screen. */
class PostProcessState : public thengine::GameState {
public:
    explicit PostProcessState(SandboxGame* game);
    ~PostProcessState() override = default;

    void onEnter() override;
    void onExit() override;

    bool update(float deltaTime) override;
};
