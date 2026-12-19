#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/ui/UIComponent.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace thengine {
class VectorBatch;
} // namespace thengine

namespace thengine::ui {

/**
 * Centered, non-focus timed HUD/comm panel (fade in → hold → fade out).
 * Does not steal input or suspend combat — same lifetime model as
 * UIToastNotification / UIHUDAlert (host ticks via HudLayer).
 *
 * Multi-line body: explicit `\n` splits; long lines wrap to maxContentWidth.
 * Default hold ~5s; pass a positive `duration` to override.
 */
class UIModalTimedNotification : public UIComponent {
public:
  static constexpr float kDefaultDuration = 5.0f;
  static constexpr float kFadeInSec = 0.22f;
  static constexpr float kFadeOutSec = 0.35f;

  UIModalTimedNotification();

  /**
   * Show (or replace) a centered notification.
   * @param duration Total visible time including fades when >0; otherwise
   *     kDefaultDuration.
   */
  void show(std::string text, float duration = kDefaultDuration,
            Color textColor = Color{220, 235, 245, 255},
            Color borderColor = Color{80, 200, 220, 255});

  void clear();

  void setScreenSize(float width, float height) noexcept;

  [[nodiscard]] bool isShowing() const noexcept {
    return m_phase != Phase::Inactive;
  }

  void update(Input &input, float dt) override;
  void update(float dt);
  [[nodiscard]] bool shouldUpdate() const override { return true; }

  using UIComponent::draw;
  void draw(VectorBatch &batch);

  void setTextScale(float scale) noexcept {
    if (m_textScale != scale) {
      m_textScale = scale;
      m_layoutDirty = true;
    }
  }
  [[nodiscard]] float textScale() const noexcept { return m_textScale; }

  void setMaxContentWidth(float width) noexcept {
    if (m_maxContentWidth != width) {
      m_maxContentWidth = width;
      m_layoutDirty = true;
    }
  }
  [[nodiscard]] float maxContentWidth() const noexcept {
    return m_maxContentWidth;
  }

private:
  enum class Phase : uint8_t { Inactive, FadeIn, Hold, FadeOut };

  void layout();
  void step(float dt);
  [[nodiscard]] static Color scaleAlpha(Color c, float a) noexcept;
  [[nodiscard]] std::vector<std::string>
  splitAndWrap(std::string_view text, float maxWidth) const;

  std::string m_text;
  std::vector<std::string> m_lines;
  Color m_textColor{220, 235, 245, 255};
  Color m_borderColor{80, 200, 220, 255};
  Phase m_phase = Phase::Inactive;
  float m_holdSec = kDefaultDuration;
  float m_timer = 0.0f;
  float m_alpha = 0.0f;
  float m_screenW = 0.0f;
  float m_screenH = 0.0f;
  float m_textScale = 12.0f;
  float m_letterSpacing = 1.28f;
  bool m_layoutDirty = true;
  float m_lineSpacing = 4.0f;
  float m_paddingX = 28.0f;
  float m_paddingY = 20.0f;
  float m_maxContentWidth = 520.0f;
};

} // namespace thengine::ui
