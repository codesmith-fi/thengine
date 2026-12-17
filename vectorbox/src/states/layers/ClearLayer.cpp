#include "ClearLayer.h"
#include "VectorboxGame.h"
#include "thengine/Renderer.h"

ClearLayer::ClearLayer(VectorboxGame *game) : m_game(game) {}

void ClearLayer::update(float /*deltaTime*/) {}

void ClearLayer::render() {
  if (!m_game)
    return;

  // Near-black — lets neon vectors bloom cleanly
  m_game->getRenderer().clear(6, 6, 10, 255);
}
