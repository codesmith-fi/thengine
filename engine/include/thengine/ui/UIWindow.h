#pragma once
#include "thengine/ui/UIWidget.h"
#include "thengine/primitives/Color.h"
#include <vector>
#include <memory>

namespace thengine {

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif

class UIWindow : public UIWidget {
public:
    UIWindow(float x, float y, float w, float h, const Color& bgColor = Color(40, 40, 40, 220));
    ~UIWindow() override;

    void prepare(Renderer* renderer) override;
    void render(Renderer* renderer, SpriteBatch* spriteBatch = nullptr) override;
    bool onMouseButtonPressed(float mx, float my) override;

    void addWidget(std::unique_ptr<UIWidget> widget);
    const std::vector<std::unique_ptr<UIWidget>>& getWidgets() const { return m_widgets; }

    void setBgColor(const Color& color) { m_bgColor = color; }

private:
    Color m_bgColor;
    std::vector<std::unique_ptr<UIWidget>> m_widgets;
};

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

} // namespace thengine
