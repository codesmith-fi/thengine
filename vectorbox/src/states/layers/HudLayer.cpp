#include "HudLayer.h"
#include "VectorboxGame.h"
#include "thengine/graphics/BasicEffect.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/SpriteFont.h"
#include "thengine/math/Matrix4.h"
#include <format>
#include <string>

HudLayer::HudLayer(VectorboxGame *game) : m_game(game) {}

void HudLayer::update(float deltaTime) {
  if (!m_game)
    return;

  m_game->m_fpsCounter.update(deltaTime);
}

void HudLayer::render() {
  if (!m_game || !m_game->m_debugFont)
    return;

  m_game->m_basicEffect->setAmbientColor(thengine::Color(255, 255, 255, 255));
  m_game->m_basicEffect->setAmbientIntensity(1.0f);
  m_game->m_basicEffect->clearLights();

  m_game->m_spriteBatch->begin(m_game->m_basicEffect,
                               thengine::Matrix4::identity());

  std::string fpsStr = std::format("FPS: {:.1f}", m_game->m_fpsCounter.getFps());
  thengine::Vector2 size = m_game->m_debugFont->measureString(fpsStr);
  m_game->m_spriteBatch->drawString(
      m_game->m_debugFont, fpsStr,
      thengine::Vector2(static_cast<float>(WINDOW_WIDTH) - size.x - 20.0f,
                        20.0f),
      thengine::Color(0, 255, 255, 255));

  const std::string hint =
      "F1 Aquarium | F2 DreamBlast | F3 SpaceRogue  |  WASD/L-stick move  "
      "Mouse/R-stick aim  LMB/Space/R-stick fire  MMB/T spawn  RMB soft  "
      "G fluid  F sand/fluid  E explode  R reset  Arrows gravity  |  Bloom 0-4";
  m_game->m_spriteBatch->drawString(m_game->m_debugFont, hint,
                                    thengine::Vector2(20.0f, 20.0f),
                                    thengine::Color(180, 180, 200, 255));

  m_game->m_spriteBatch->end();
}
