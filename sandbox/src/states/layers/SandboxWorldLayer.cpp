#include "SandboxWorldLayer.h"
#include "SandboxGame.h"
#include "thengine/Input.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/BasicEffect.h"
#include "thengine/Renderer.h"
#include <cmath>
#include <algorithm>

SandboxWorldLayer::SandboxWorldLayer(SandboxGame* game)
    : m_game(game) {}

void SandboxWorldLayer::update(float deltaTime) {
    if (!m_game) return;

    m_game->m_lightingTime += deltaTime;

    thengine::Vector2 direction(0.0f, 0.0f);
    if (thengine::Input::isKeyPressed(thengine::Key::W)) {
        direction.y -= 1.0f;
    }
    if (thengine::Input::isKeyPressed(thengine::Key::S)) {
        direction.y += 1.0f;
    }
    if (thengine::Input::isKeyPressed(thengine::Key::A)) {
        direction.x -= 1.0f;
    }
    if (thengine::Input::isKeyPressed(thengine::Key::D)) {
        direction.x += 1.0f;
    }

    direction = direction.normalized();
    float speed = 200.0f;
    thengine::Vector2 velocity = direction * (speed * deltaTime);
    m_game->m_player.move(velocity);

    // Rotate slowly over time
    m_game->m_player.rotate(deltaTime * 2.0f);

    // Camera follows player
    m_game->m_camera.setPosition(m_game->m_player.getPosition());

    // Zoom controls
    if (thengine::Input::isKeyPressed(thengine::Key::Up)) {
        m_game->m_camera.setZoom(m_game->m_camera.getZoom() + deltaTime * 1.0f);
    }
    if (thengine::Input::isKeyPressed(thengine::Key::Down)) {
        m_game->m_camera.setZoom(m_game->m_camera.getZoom() - deltaTime * 1.0f);
        if (m_game->m_camera.getZoom() < 0.1f) m_game->m_camera.setZoom(0.1f);
    }

    // Camera rotation controls
    if (thengine::Input::isKeyPressed(thengine::Key::Left)) {
        m_game->m_camera.setRotation(m_game->m_camera.getRotation() - deltaTime * 1.0f);
    }
    if (thengine::Input::isKeyPressed(thengine::Key::Right)) {
        m_game->m_camera.setRotation(m_game->m_camera.getRotation() + deltaTime * 1.0f);
    }
}

void SandboxWorldLayer::render() {
    if (!m_game) return;

    m_game->getRenderer().clear(100, 149, 237, 255);

    // Set dark atmospheric ambient lighting for the world-space batch
    m_game->m_basicEffect->setAmbientColor(thengine::Color(0x33, 0x33, 0x33, 255)); // Dark grey
    m_game->m_basicEffect->setAmbientIntensity(0.25f);

    // Clear previous frame lights
    m_game->m_basicEffect->clearLights();

    float centerWorldX = static_cast<float>(WINDOW_WIDTH) / 2.0f;
    float centerWorldY = static_cast<float>(WINDOW_HEIGHT) / 2.0f;

    // 1. Light 1 (Red / Torch): Medium radius, moderate speed
    m_game->m_redLight.position[0] = centerWorldX + std::cos(m_game->m_lightingTime * 1.2f) * 200.0f;
    m_game->m_redLight.position[1] = centerWorldY + std::sin(m_game->m_lightingTime * 1.2f) * 200.0f;
    m_game->m_basicEffect->addPointLight(m_game->m_redLight);

    // 2. Light 2 (Green / Chemical): Large radius, slower speed
    m_game->m_greenLight.position[0] = centerWorldX + std::cos(m_game->m_lightingTime * 0.6f) * 350.0f;
    m_game->m_greenLight.position[1] = centerWorldY + std::sin(m_game->m_lightingTime * 0.6f) * 350.0f;
    m_game->m_basicEffect->addPointLight(m_game->m_greenLight);

    // 3. Light 3 (Blue / Magic): Small radius, fast speed
    m_game->m_blueLight.position[0] = centerWorldX + std::cos(m_game->m_lightingTime * 2.4f) * 100.0f;
    m_game->m_blueLight.position[1] = centerWorldY + std::sin(m_game->m_lightingTime * 2.4f) * 100.0f;
    m_game->m_basicEffect->addPointLight(m_game->m_blueLight);

    thengine::Matrix4 cameraTransform = m_game->m_camera.getTransform(WINDOW_WIDTH, WINDOW_HEIGHT);
    m_game->m_spriteBatch->begin(m_game->m_basicEffect, cameraTransform);

    m_game->m_culledCount = 0;
    for (int i = 0; i < MAX_SPRITES; i++) {
        auto texture = m_game->m_sprites[i].getTexture();
        if (texture) {
            thengine::Vector2 size(
                static_cast<float>(texture->getWidth()) * m_game->m_sprites[i].getScale().x,
                static_cast<float>(texture->getHeight()) * m_game->m_sprites[i].getScale().y
            );
            if (m_game->m_camera.isVisible(m_game->m_sprites[i].getPosition(), size, m_game->m_sprites[i].getRotation(), m_game->m_sprites[i].getOrigin(), cameraTransform, WINDOW_WIDTH, WINDOW_HEIGHT)) {
                m_game->m_sprites[i].render(*m_game->m_spriteBatch);
            } else {
                m_game->m_culledCount++;
            }
        } else {
            m_game->m_sprites[i].render(*m_game->m_spriteBatch);
        }
    }
    m_game->m_player.render(*m_game->m_spriteBatch);

    // Draw text above player head in world space
    if (m_game->m_debugFont) {
        m_game->m_spriteBatch->drawString(m_game->m_debugFont, "Pelaaja", m_game->m_player.getPosition() - thengine::Vector2(40.0f, 60.0f), thengine::Color(0, 0, 0, 255));
    }

    m_game->m_spriteBatch->end();
}
