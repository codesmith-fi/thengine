#include "SandboxState.h"
#include "layers/SandboxWorldLayer.h"
#include "layers/SandboxHudLayer.h"
#include "thengine/Input.h"
#include "thengine/DebugLogger.h"

SandboxState::SandboxState(SandboxGame* game) : thengine::GameState() {
    auto worldLayer = std::make_shared<SandboxWorldLayer>(game);
    auto hudLayer = std::make_shared<SandboxHudLayer>(game);

    addLayer(worldLayer);
    addLayer(hudLayer);
}

void SandboxState::onEnter() {
    LOG_INFO() << "[STATE] Entered Sandbox State.";
}

void SandboxState::onExit() {
    LOG_INFO() << "[STATE] Exited Sandbox State.";
}

bool SandboxState::update(float deltaTime) {
    if (thengine::Input::isKeyPressed(thengine::Key::Escape)) {
        LOG_INFO() << "ESCAPE pressed, exiting sandbox.";
        return false;
    }
    return thengine::GameState::update(deltaTime);
}
