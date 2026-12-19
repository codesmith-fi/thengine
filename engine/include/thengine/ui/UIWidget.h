#pragma once
#include "thengine/primitives/Vector2.h"
#include <memory>

namespace thengine {

class Renderer;
class SpriteBatch;

struct MouseButtonEvent {
    float x;
    float y;
    bool handled = false;
};

class [[deprecated("Use thengine::ui::UIComponent instead")]] UIWidget {
public:
    UIWidget(float x, float y, float w, float h)
        : m_x(x), m_y(y), m_w(w), m_h(h), m_isVisible(true) {}
    virtual ~UIWidget() = default;

    virtual void prepare([[maybe_unused]]Renderer*  renderer) {}
    virtual void render(Renderer* renderer, SpriteBatch* spriteBatch = nullptr) = 0;
    virtual bool onMouseButtonPressed(float mx, float my) = 0;

    float getX() const { return m_x; }
    float getY() const { return m_y; }
    float getWidth() const { return m_w; }
    float getHeight() const { return m_h; }
    bool isVisible() const { return m_isVisible; }

    void setPosition(float x, float y) { m_x = x; m_y = y; }
    void setSize(float w, float h) { m_w = w; m_h = h; }
    void setVisible(bool visible) { m_isVisible = visible; }

protected:
    float m_x;
    float m_y;
    float m_w;
    float m_h;
    bool m_isVisible;
};

} // namespace thengine
