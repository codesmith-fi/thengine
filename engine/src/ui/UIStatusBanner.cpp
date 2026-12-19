#include "thengine/ui/UIStatusBanner.h"

#include "thengine/graphics/VectorBatch.h"

#include <algorithm>
#include <cstring>

namespace thengine::ui {

UIStatusBanner::UIStatusBanner() {
  setVisible(false);
  m_text[0] = '\0';
  m_frame.fill = Color(8, 18, 36, 210);
  m_frame.border = Color(90, 210, 255, 230);
  m_frame.bracket = Color(200, 235, 255, 200);
  m_frame.chamfer = 10.0f;
  m_frame.borderThickness = 1.8f;
  m_frame.drawBrackets = true;
}

void UIStatusBanner::setScreenSize(float width, float height) noexcept {
  m_screenW = std::max(0.0f, width);
  m_screenH = std::max(0.0f, height);
  rebuildLayout();
}

void UIStatusBanner::setColors(Color text, Color border, Color fill) noexcept {
  m_textColor = text;
  m_frame.border = border;
  m_frame.fill = fill;
}

void UIStatusBanner::setText(std::string_view text) noexcept {
  if (text.empty()) {
    clear();
    return;
  }
  const size_t n = std::min(text.size(), kMaxTextChars - 1u);
  std::memcpy(m_text.data(), text.data(), n);
  m_text[n] = '\0';
  setVisible(true);
  rebuildLayout();
}

void UIStatusBanner::clear() noexcept {
  m_text[0] = '\0';
  m_wrapped.count = 0;
  setVisible(false);
  m_w = 0.0f;
  m_h = 0.0f;
}

void UIStatusBanner::rebuildLayout() noexcept {
  if (!UIComponent::isVisible() || m_text[0] == '\0' || m_screenW <= 0.0f) {
    return;
  }

  const float contentMax =
      std::min(m_maxContentWidth, std::max(120.0f, m_screenW * 0.72f - m_paddingX * 2.0f));
  m_wrapped = UITextLayout::wrapFixed(m_text.data(), contentMax, m_textScale, m_letterSpacing);
  if (m_wrapped.count == 0) {
    setVisible(false);
    return;
  }

  float maxLineW = 0.0f;
  for (size_t i = 0; i < m_wrapped.count; ++i) {
    maxLineW = std::max(maxLineW,
                        UITextLayout::measureWidth(m_wrapped.line(i), m_textScale, m_letterSpacing));
  }

  m_w = maxLineW + m_paddingX * 2.0f;
  m_h = m_paddingY * 2.0f +
        static_cast<float>(m_wrapped.count) * m_textScale +
        static_cast<float>(m_wrapped.count > 0 ? m_wrapped.count - 1u : 0u) * m_lineGap;
  m_x = (m_screenW - m_w) * 0.5f;
  m_y = m_topY;

  m_frame.x = m_x;
  m_frame.y = m_y;
  m_frame.w = m_w;
  m_frame.h = m_h;
}

void UIStatusBanner::update(Input & /*input*/, float dt) { update(dt); }

void UIStatusBanner::update(float /*dt*/) {
  // Sticky — no lifetime fade.
}

void UIStatusBanner::draw(VectorBatch &batch) {
  if (!UIComponent::isVisible() || m_wrapped.count == 0 || m_screenW <= 0.0f) {
    return;
  }

  // Refine widths with exact VectorBatch metrics when available.
  float maxLineW = 0.0f;
  for (size_t i = 0; i < m_wrapped.count; ++i) {
    maxLineW = std::max(
        maxLineW, batch.getTextWidth(m_wrapped.line(i), m_textScale, m_letterSpacing));
  }
  m_w = maxLineW + m_paddingX * 2.0f;
  m_x = (m_screenW - m_w) * 0.5f;
  m_frame.x = m_x;
  m_frame.y = m_y;
  m_frame.w = m_w;
  m_frame.h = m_h;
  m_frame.draw(batch);

  float textY = m_y + m_paddingY;
  for (size_t i = 0; i < m_wrapped.count; ++i) {
    const std::string_view line = m_wrapped.line(i);
    const float tw = batch.getTextWidth(line, m_textScale, m_letterSpacing);
    const float textX = m_x + (m_w - tw) * 0.5f;
    batch.drawVectorText(line, Vector2(textX, textY), m_textScale, m_textColor,
                         m_letterSpacing, true);
    textY += m_textScale + m_lineGap;
  }
}

} // namespace thengine::ui
