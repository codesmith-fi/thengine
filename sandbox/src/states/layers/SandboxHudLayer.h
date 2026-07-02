#pragma once
#include "thengine/core/GameStateLayer.h"

class SandboxGame;

class SandboxHudLayer : public thengine::GameStateLayer {
public:
    explicit SandboxHudLayer(SandboxGame* game);
    ~SandboxHudLayer() override = default;

    void update(float deltaTime) override;
    void render() override;

private:
    SandboxGame* m_game;
};
