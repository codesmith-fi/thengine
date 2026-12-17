#include "DreamBlastState.h"
#include "layers/BubbleLayer.h"
#include "layers/DreamBlastClearLayer.h"
#include "layers/DreamBlastHudLayer.h"
#include "thengine/DebugLogger.h"
#include "thengine/Input.h"

DreamBlastState::DreamBlastState(VectorboxGame *game)
    : thengine::GameState(), m_game(game) {
  addLayer(std::make_shared<DreamBlastClearLayer>(game));
  addLayer(std::make_shared<BubbleLayer>(game));
  addLayer(std::make_shared<DreamBlastHudLayer>(game));
}

void DreamBlastState::onEnter() {
  LOG_INFO() << "[STATE] Entered DreamBlast State (id 1).";
}

void DreamBlastState::onExit() {
  LOG_INFO() << "[STATE] Exited DreamBlast State.";
}

bool DreamBlastState::update(float deltaTime) {
  if (thengine::Input::isKeyPressed(thengine::Key::Escape)) {
    LOG_INFO() << "ESCAPE pressed, exiting vectorbox.";
    return false;
  }
  (void)m_game;
  return thengine::GameState::update(deltaTime);
}
