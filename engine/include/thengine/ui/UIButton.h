#pragma once
#include "thengine/ui/UIWidget.h"
#include "thengine/primitives/Color.h"
#include "thengine/graphics/TextureRegion.h"
#include "thengine/primitives/Vector2.h"
#include <string>
#include <memory>

namespace thengine {

class SpriteFont;
class Texture;

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#elif defined(_MSC_VER)
#pragma warning(push)
#pragma warning(disable : 4996)
#endif

class UIButton : public UIWidget {
public:
    UIButton(float x, float y, float w, float h, const std::string& label, const std::string& commandId)
        : UIWidget(x, y, w, h), m_label(label), m_commandId(commandId),
          m_bgColor(80, 80, 80, 255), m_textColor(255, 255, 255, 255), m_hasTexture(false),
          m_fontScale(1.0f) {}

    UIButton(float x, float y, float w, float h, const TextureRegion& region, const std::string& commandId)
        : UIWidget(x, y, w, h), m_region(region), m_commandId(commandId),
          m_bgColor(255, 255, 255, 255), m_textColor(255, 255, 255, 255), m_hasTexture(true),
          m_fontScale(1.0f) {}

    ~UIButton() override = default;

    void prepare(Renderer* renderer) override;
    void render(Renderer* renderer, SpriteBatch* spriteBatch = nullptr) override;
    bool onMouseButtonPressed(float mx, float my) override;

    void setBgColor(const Color& color) { m_bgColor = color; }
    void setTextColor(const Color& color) { m_textColor = color; }
    void setFont(std::shared_ptr<SpriteFont> font) {
        if (m_font != font) {
            m_font = font;
            m_isTextureDirty = true;
        }
    }

    void setLabel(const std::string& label) {
        if (m_label != label) {
            m_label = label;
            m_isTextureDirty = true;
        }
    }

    void setFontScale(float scale) {
        if (m_fontScale != scale) {
            m_fontScale = scale;
            m_isTextureDirty = true;
        }
    }

    const std::string& getLabel() const { return m_label; }
    const std::string& getCommandId() const { return m_commandId; }

private:
    std::string m_label;
    TextureRegion m_region;
    std::string m_commandId;
    Color m_bgColor;
    Color m_textColor;
    std::shared_ptr<SpriteFont> m_font;
    bool m_hasTexture;
    float m_fontScale;

    std::shared_ptr<Texture> m_cachedTextTexture;
    bool m_isTextureDirty = true;
    void updateTextTexture(Renderer* renderer);
};

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#elif defined(_MSC_VER)
#pragma warning(pop)
#endif

} // namespace thengine
