#include "SandboxHudLayer.h"
#include "SandboxGame.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/BasicEffect.h"
#include "thengine/graphics/SpriteFont.h"
#include "thengine/math/Matrix4.h"
#include <string>
#include <format>

SandboxHudLayer::SandboxHudLayer(SandboxGame* game)
    : m_game(game) {}

void SandboxHudLayer::update(float deltaTime) {
    if (!m_game) return;

    m_game->m_fpsCounter.update(deltaTime);
}

void SandboxHudLayer::render() {
    if (!m_game) return;

    // Reset to fully lit for the HUD overlay in screen space and clear lights
    m_game->m_basicEffect->setAmbientColor(thengine::Color(255, 255, 255, 255));
    m_game->m_basicEffect->setAmbientIntensity(1.0f);
    m_game->m_basicEffect->clearLights();

    // Draw HUD overlay in screen space
    if (m_game->m_debugFont) {
        m_game->m_spriteBatch->begin(m_game->m_basicEffect, thengine::Matrix4::identity());

        std::string posStr = std::format("Pelaajan Sijainti: ({:.2f}, {:.2f})", m_game->m_player.getPosition().x, m_game->m_player.getPosition().y);
        m_game->m_spriteBatch->drawString(m_game->m_debugFont, posStr, thengine::Vector2(20.0f, 20.0f), thengine::Color(255, 255, 0, 255));

        std::string camStr = std::format("Kamera Zoomaus: {:.2f} | Kierto: {:.2f} | Karsitut: {}/{}", m_game->m_camera.getZoom(), m_game->m_camera.getRotation(), m_game->m_culledCount, MAX_SPRITES);
        m_game->m_spriteBatch->drawString(m_game->m_debugFont, camStr, thengine::Vector2(20.0f, 50.0f), thengine::Color(255, 255, 255, 255));

        m_game->m_spriteBatch->drawString(m_game->m_debugFont, "Ääkköstesti: Hyvää päivää! Åäö", thengine::Vector2(20.0f, 80.0f), thengine::Color(255, 100, 255, 255));

        m_game->m_spriteBatch->drawString(m_game->m_debugFont, "Ohjaus: WASD=Liiku | Ylös/Alas=Zoomaus | Vasen/Oikea=Kierto | TAB=3D | ESC=Poistu",
                                         thengine::Vector2(20.0f, static_cast<float>(WINDOW_HEIGHT) - 40.0f), thengine::Color(0, 255, 0, 255));

        // Draw FPS in the top right corner
        std::string fpsStr = std::format("FPS: {:.1f}", m_game->m_fpsCounter.getFps());
        thengine::Vector2 size = m_game->m_debugFont->measureString(fpsStr);
        m_game->m_spriteBatch->drawString(m_game->m_debugFont, fpsStr, thengine::Vector2(static_cast<float>(WINDOW_WIDTH) - size.x - 20.0f, 20.0f), thengine::Color(0, 255, 255, 255));

        m_game->m_spriteBatch->end();
    }
}
