#include "DreamBlastClearLayer.h"
#include "VectorboxGame.h"
#include "thengine/Renderer.h"

DreamBlastClearLayer::DreamBlastClearLayer(VectorboxGame *game) : m_game(game) {}

void DreamBlastClearLayer::update(float /*deltaTime*/) {}

void DreamBlastClearLayer::render() {
  if (!m_game) {
    return;
  }
  m_game->getRenderer().clear(6, 6, 10, 255);
}
