#include "thengine/ui/UIButton.h"
#include "thengine/Renderer.h"
#include "thengine/graphics/SpriteBatch.h"
#include "thengine/graphics/SpriteFont.h"
#include "thengine/graphics/Texture.h"
#include "thengine/ui/UICommandEvent.h"
#include "thengine/DebugLogger.h"

namespace thengine {

void UIButton::prepare(Renderer* renderer) {
    if (!m_isVisible) return;
    if (m_font && !m_label.empty() && (m_isTextureDirty || !m_cachedTextTexture)) {
        updateTextTexture(renderer);
        m_isTextureDirty = false;
    }
}

void UIButton::updateTextTexture(Renderer* renderer) {
    if (!renderer || m_label.empty() || !m_font) {
        m_cachedTextTexture.reset();
        return;
    }

    float padX = 40.0f;
    float padY = 40.0f;
    int texW = static_cast<int>(m_w + padX);
    int texH = static_cast<int>(m_h + padY);

    // Allocate render target (the std::shared_ptr and thengine::Texture destructor automatically destroys previously cached texture via SDL_ReleaseGPUTexture)
    m_cachedTextTexture = Texture::createRenderTarget(*renderer, texW, texH);
    if (!m_cachedTextTexture) return;

    renderer->setRenderTarget(m_cachedTextTexture);
    renderer->clear(0, 0, 0, 0); // Transparent black

    Vector2 textSize = m_font->measureString(m_label) * m_fontScale;

    SpriteBatch tempBatch(*renderer);
    tempBatch.begin();
    float textX = 15.0f + padX * 0.5f;
    float textY = (m_h - textSize.y) * 0.5f + padY * 0.5f + m_font->getSize() * m_fontScale * 0.78f;
    tempBatch.drawString(m_font, m_label, Vector2(textX, textY), m_textColor, 0.0f, Vector2(0.0f, 0.0f), Vector2(m_fontScale, m_fontScale));
    tempBatch.end();

    renderer->setRenderTarget(nullptr);
}

void UIButton::render(Renderer* renderer, SpriteBatch* spriteBatch) {
    if (!m_isVisible) return;

    if (m_hasTexture && spriteBatch) {
        spriteBatch->draw(m_region, Vector2(m_x, m_y), Vector2(m_w / static_cast<float>(m_region.width), m_h / static_cast<float>(m_region.height)), 0.0f, Vector2(0.0f, 0.0f), m_bgColor);
    } else if (spriteBatch && renderer) {
        auto pixelTex = renderer->getTexture("assets/Primitives/pixel_1x1.png");
        if (pixelTex) {
            spriteBatch->draw(pixelTex, Vector2(m_x, m_y), Vector2(m_w, m_h), 0.0f, Vector2(0.0f, 0.0f), m_bgColor);
        }
    } else if (renderer) {
        renderer->fillRect(Vector2(m_x, m_y), Vector2(m_w, m_h), m_bgColor);
    }

    if (m_cachedTextTexture && spriteBatch) {
        float padX = 40.0f;
        float padY = 40.0f;
        spriteBatch->draw(m_cachedTextTexture, Vector2(m_x - padX * 0.5f, m_y - padY * 0.5f), Vector2(1.0f, 1.0f), 0.0f, Vector2(0.0f, 0.0f), m_textColor);
    }
}

bool UIButton::onMouseButtonPressed(float mx, float my) {
    if (!m_isVisible) return false;

    if (mx >= m_x && mx <= m_x + m_w && my >= m_y && my <= m_y + m_h) {
        LOG_INFO() << "[UI] Button clicked: " << m_commandId;
        UICommandEvent::getInstance().invoke(m_commandId);
        return true;
    }

    return false;
}

} // namespace thengine
