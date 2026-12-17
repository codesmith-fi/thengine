#include "VectorboxState.h"
#include "VectorboxGame.h"
#include "layers/ClearLayer.h"
#include "layers/HudLayer.h"
#include "layers/VectorLayer.h"
#include "thengine/DebugLogger.h"
#include "thengine/Input.h"

VectorboxState::VectorboxState(VectorboxGame *game)
    : thengine::GameState(), m_game(game) {
  addLayer(std::make_shared<ClearLayer>(game));
  addLayer(std::make_shared<VectorLayer>(game));
  addLayer(std::make_shared<HudLayer>(game));
}

void VectorboxState::onEnter() {
  LOG_INFO() << "[STATE] Entered Vectorbox State.";
}

void VectorboxState::onExit() {
  LOG_INFO() << "[STATE] Exited Vectorbox State.";
}

bool VectorboxState::update(float deltaTime) {
  if (thengine::Input::isKeyPressed(thengine::Key::Escape)) {
    LOG_INFO() << "ESCAPE pressed, exiting vectorbox.";
    return false;
  }
  if (m_game && m_game->m_requestExit) {
    return false;
  }
  return thengine::GameState::update(deltaTime);
}
