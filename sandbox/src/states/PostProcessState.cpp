#include "PostProcessState.h"
#include "layers/PostProcessLayer.h"
#include "thengine/DebugLogger.h"
#include "thengine/Input.h"

PostProcessState::PostProcessState(SandboxGame* game) : thengine::GameState() {
    addLayer(std::make_shared<PostProcessLayer>(game));
}

void PostProcessState::onEnter() {
    LOG_INFO() << "[STATE] Entered PostProcess State.";
}

void PostProcessState::onExit() {
    LOG_INFO() << "[STATE] Exited PostProcess State.";
}

bool PostProcessState::update(float deltaTime) {
    if (thengine::Input::isKeyPressed(thengine::Key::Escape)) {
        LOG_INFO() << "ESCAPE pressed, exiting sandbox.";
        return false;
    }
    return thengine::GameState::update(deltaTime);
}
