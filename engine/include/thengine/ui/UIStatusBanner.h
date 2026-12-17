#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/ui/UIComponent.h"
#include "thengine/ui/UITextLayout.h"
#include "thengine/ui/UIVectorFrame.h"

#include <array>
#include <cstdint>
#include <string_view>

namespace thengine {
class VectorBatch;
}

namespace thengine::ui {

/**
 * Sticky, non-queued HUD status strip (vector chrome + optional word-wrap).
 * Unlike UIHUDAlert / UIToastNotification this stays visible until cleared or
 * text is replaced — ideal for persistent docking / autopilot prompts.
 * Zero heap allocation: fixed text + wrap buffers.
 */
class UIStatusBanner : public UIComponent {
public:
  static constexpr size_t kMaxTextChars = 160;

  UIStatusBanner();

  void setScreenSize(float width, float height) noexcept;
  void setTopY(float y) noexcept { m_topY = y; }
  void setTextScale(float scale) noexcept { m_textScale = scale; }
  void setLetterSpacing(float spacing) noexcept { m_letterSpacing = spacing; }
  void setMaxContentWidth(float width) noexcept { m_maxContentWidth = width; }

  void setColors(Color text, Color border, Color fill) noexcept;

  /** Copy `text` into the fixed buffer and rebuild wrap/layout. Empty clears. */
  void setText(std::string_view text) noexcept;
  void clear() noexcept;

  [[nodiscard]] bool isVisible() const noexcept { return m_visible; }
  [[nodiscard]] const char *text() const noexcept { return m_text.data(); }

  void update(Input &input, float dt) override;
  void update(float dt);
  [[nodiscard]] bool shouldUpdate() const override { return true; }

  using UIComponent::draw;
  void draw(VectorBatch &batch);

private:
  void rebuildLayout() noexcept;

  std::array<char, kMaxTextChars> m_text{};
  UITextLayout::WrappedLines m_wrapped{};
  UIVectorFrame m_frame{};
  bool m_visible = false;
  float m_screenW = 0.0f;
  float m_screenH = 0.0f;
  float m_topY = 72.0f;
  float m_textScale = 11.0f;
  float m_letterSpacing = 1.30f;
  float m_maxContentWidth = 520.0f;
  float m_paddingX = 22.0f;
  float m_paddingY = 10.0f;
  float m_lineGap = 4.0f;
  Color m_textColor{210, 240, 255, 255};
};

} // namespace thengine::ui
