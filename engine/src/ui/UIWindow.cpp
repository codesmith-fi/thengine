#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma warning(disable : 4996)
#endif

#include "thengine/ui/UIWindow.h"
#include "thengine/ui/UIManager.h"
#include "thengine/Renderer.h"
#include "thengine/graphics/SpriteBatch.h"
#include <algorithm>

namespace thengine {

UIWindow::UIWindow(float x, float y, float w, float h, const Color& bgColor)
    : UIWidget(x, y, w, h), m_bgColor(bgColor) {
    UIManager::getInstance().registerWindow(this);
}

UIWindow::~UIWindow() {
    UIManager::getInstance().unregisterWindow(this);
}

void UIWindow::prepare(Renderer* renderer) {
    if (!m_isVisible) return;
    for (const auto& widget : m_widgets) {
        if (widget && widget->isVisible()) {
            widget->prepare(renderer);
        }
    }
}

void UIWindow::render(Renderer* renderer, SpriteBatch* spriteBatch) {
    if (!m_isVisible) return;

    if (spriteBatch && renderer) {
        auto pixelTex = renderer->getTexture("assets/Primitives/pixel_1x1.png");
        if (pixelTex) {
            spriteBatch->draw(pixelTex, Vector2(m_x, m_y), Vector2(m_w, m_h), 0.0f, Vector2(0.0f, 0.0f), m_bgColor);
        }
    } else if (renderer) {
        renderer->fillRect(Vector2(m_x, m_y), Vector2(m_w, m_h), m_bgColor);
    }

    for (const auto& widget : m_widgets) {
        if (widget && widget->isVisible()) {
            float ox = widget->getX();
            float oy = widget->getY();
            widget->setPosition(m_x + ox, m_y + oy);
            widget->render(renderer, spriteBatch);
            widget->setPosition(ox, oy);
        }
    }
}

bool UIWindow::onMouseButtonPressed(float mx, float my) {
    if (!m_isVisible) return false;

    if (mx >= m_x && mx <= m_x + m_w && my >= m_y && my <= m_y + m_h) {
        for (const auto& widget : m_widgets) {
            if (widget && widget->isVisible()) {
                float ox = widget->getX();
                float oy = widget->getY();
                widget->setPosition(m_x + ox, m_y + oy);
                bool consumed = widget->onMouseButtonPressed(mx, my);
                widget->setPosition(ox, oy);
                if (consumed) {
                    return true;
                }
            }
        }
        return true;
    }

    return false;
}

void UIWindow::addWidget(std::unique_ptr<UIWidget> widget) {
    if (widget) {
        m_widgets.push_back(std::move(widget));
    }
}

} // namespace thengine
