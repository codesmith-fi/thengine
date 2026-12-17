#include "DreamBlastHudLayer.h"
#include "VectorboxGame.h"
#include "thengine/graphics/BasicEffect.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/SpriteFont.h"
#include "thengine/math/Matrix4.h"
#include <format>
#include <string>

DreamBlastHudLayer::DreamBlastHudLayer(VectorboxGame *game) : m_game(game) {}

void DreamBlastHudLayer::update(float deltaTime) {
  if (!m_game) {
    return;
  }
  m_game->m_fpsCounter.update(deltaTime);
}

void DreamBlastHudLayer::render() {
  if (!m_game || !m_game->m_debugFont) {
    return;
  }

  m_game->m_basicEffect->setAmbientColor(thengine::Color(255, 255, 255, 255));
  m_game->m_basicEffect->setAmbientIntensity(1.0f);
  m_game->m_basicEffect->clearLights();

  m_game->m_spriteBatch->begin(m_game->m_basicEffect,
                               thengine::Matrix4::identity());

  std::string fpsStr = std::format("FPS: {:.1f}", m_game->m_fpsCounter.getFps());
  thengine::Vector2 size = m_game->m_debugFont->measureString(fpsStr);
  m_game->m_spriteBatch->drawString(
      m_game->m_debugFont, fpsStr,
      thengine::Vector2(static_cast<float>(WINDOW_WIDTH) - size.x - 20.0f, 20.0f),
      thengine::Color(0, 255, 255, 255));

  const std::string title = "DreamBlast";
  m_game->m_spriteBatch->drawString(m_game->m_debugFont, title,
                                    thengine::Vector2(20.0f, 20.0f),
                                    thengine::Color(255, 120, 255, 255));

  const std::string hint =
      "LMB: blast same-color cluster (>=3)  |  F1 Aquarium | F2 DreamBlast | "
      "F3 SpaceRogue  |  TAB cycle  |  ESC quit";
  m_game->m_spriteBatch->drawString(
      m_game->m_debugFont, hint,
      thengine::Vector2(20.0f, static_cast<float>(WINDOW_HEIGHT) - 40.0f),
      thengine::Color(180, 200, 220, 255));

  m_game->m_spriteBatch->end();
}
