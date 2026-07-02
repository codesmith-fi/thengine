#pragma once
#include "thengine/core/GameStateLayer.h"

class SandboxGame;

class SandboxWorldLayer : public thengine::GameStateLayer {
public:
    explicit SandboxWorldLayer(SandboxGame* game);
    ~SandboxWorldLayer() override = default;

    void update(float deltaTime) override;
    void render() override;

private:
    SandboxGame* m_game;
};
