#include "SpaceRogueHudLayer.h"
#include "VectorboxGame.h"
#include "states/SpaceRogueState.h"
#include "thengine/graphics/BasicEffect.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/SpriteFont.h"
#include "thengine/math/Matrix4.h"
#include <format>
#include <string>

SpaceRogueHudLayer::SpaceRogueHudLayer(VectorboxGame *game,
                                       SpaceRogueState *state)
    : m_game(game), m_state(state) {}

void SpaceRogueHudLayer::update(float deltaTime) {
  if (!m_game) {
    return;
  }
  m_game->m_fpsCounter.update(deltaTime);
}

void SpaceRogueHudLayer::render() {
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

  const std::string modes = "F1 Aquarium | F2 DreamBlast | F3 SpaceRogue";
  m_game->m_spriteBatch->drawString(m_game->m_debugFont, modes,
                                    thengine::Vector2(20.0f, 20.0f),
                                    thengine::Color(180, 220, 255, 255));

  std::string status = "SpaceRogue  |  WASD move/turn  Q/E strafe  R regen";
  if (m_state) {
    if (m_state->isLifeSupportDown()) {
      status = m_state->model().hourglass().isDead()
                   ? "SIGNAL LOST  |  [R] RESTART DIVE"
                   : "LIFE SUPPORT COLLAPSING...";
    } else if (m_state->isHacking()) {
      status = "TERMINAL CRT  |  1/2/3 or TAB param  A/D adjust  E/ESC close";
      if (m_state->model().hacking().unlocked()) {
        status += "  |  LOCKED — LIFE SUPPORT SECURED";
      } else {
        status += std::format("  |  LOCK {:.0f}%",
                              m_state->model().hacking().lockPercent());
      }
    } else {
      status += std::format(
          "  |  LIFE {:.0f}%  ({},{})  facing {}°",
          m_state->model().hourglass().lifeRatio() * 100.0f,
          m_state->model().gridX(), m_state->model().gridY(),
          m_state->model().facingDegrees());
      if (m_state->model().hourglass().frozen()) {
        status += "  |  CHANNEL OPEN";
      }
      if (m_state->model().atTerminal()) {
        status += m_state->model().terminal().unlocked
                      ? "  |  TERMINAL OPEN — E/Space reopen"
                      : "  |  TERMINAL — E/Space hack";
      }
    }
  }
  m_game->m_spriteBatch->drawString(
      m_game->m_debugFont, status,
      thengine::Vector2(20.0f, static_cast<float>(WINDOW_HEIGHT) - 40.0f),
      thengine::Color(180, 200, 220, 255));

  m_game->m_spriteBatch->end();
}
