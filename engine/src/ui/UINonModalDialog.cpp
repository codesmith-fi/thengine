#include "thengine/ui/UINonModalDialog.h"

#include "thengine/Input.h"
#include "thengine/graphics/VectorBatch.h"
#include "thengine/ui/NavigableMenu.h"

#include <algorithm>
#include <cmath>

namespace thengine::ui {
namespace {

constexpr float kChamferPx = 10.0f;
constexpr float kOuterGlowPx = 1.5f;
constexpr float kOuterBorderThickness = 2.0f;
constexpr float kInnerBorderThickness = 1.75f;
constexpr float kBracketSize = 7.0f;
constexpr float kBracketThickness = 2.0f;
constexpr float kFooterSepGap = 8.0f;
constexpr float kFooterAfterSep = 6.0f;
/** Lift footer hint above the content bottom / frame inset. */
constexpr float kFooterBottomLift = 10.0f;
constexpr float kSeparatorThickness = 1.2f;
/** Match VectorBatch newline / NavigableMenu row step (unit glyph ≈ scale). */
constexpr float kLineHeightFactor = 1.45f;
/** Extra gap after a section header before the next data row. */
constexpr float kAfterHeaderGapFactor = 1.2f;

[[nodiscard]] bool anyGamepadButtonJustPressed(GamepadButton button) {
  for (int i = 0; i < Input::MaxGamepads; ++i) {
    if (!Input::isGamepadConnected(i)) {
      continue;
    }
    if (Input::isGamepadButtonJustPressed(button, i)) {
      return true;
    }
  }
  return false;
}

} // namespace

UINonModalDialog::UINonModalDialog(Vector2 minSize, Color borderColor,
                                   Color backgroundColor)
    : m_borderColor(borderColor),
      m_accentColor(Color(
          static_cast<uint8_t>(std::min(255, static_cast<int>(borderColor.r) + 40)),
          static_cast<uint8_t>(std::min(255, static_cast<int>(borderColor.g) + 28)),
          static_cast<uint8_t>(std::min(255, static_cast<int>(borderColor.b) + 10)),
          255)),
      m_minSize(minSize), m_actualSize(minSize) {
  UIComponent::setBackgroundColor(backgroundColor);
  m_w = minSize.x;
  m_h = minSize.y;
}

void UINonModalDialog::setScreenSize(float width, float height) noexcept {
  m_screenW = width;
  m_screenH = height;
}

void UINonModalDialog::setOpen(bool open) noexcept {
  m_isOpen = open;
  setVisible(open);
}

void UINonModalDialog::clearLines() { m_lines.clear(); }

void UINonModalDialog::addLine(DialogLine line) {
  m_lines.push_back(std::move(line));
}

void UINonModalDialog::addLine(std::string text, Color color, float scale) {
  DialogLine line;
  line.text = std::move(text);
  line.color = color;
  line.valueColor = color;
  line.scale = scale;
  line.header = false;
  m_lines.push_back(std::move(line));
}

void UINonModalDialog::addStat(std::string label, std::string value,
                               Color labelColor, Color valueColor, float scale,
                               float indent) {
  DialogLine line;
  line.text = std::move(label);
  line.value = std::move(value);
  line.color = labelColor;
  line.valueColor = valueColor;
  line.scale = scale;
  line.indent = indent;
  line.header = false;
  m_lines.push_back(std::move(line));
}

void UINonModalDialog::addHeader(std::string text, float scale) {
  DialogLine line;
  line.text = std::move(text);
  line.color = m_accentColor;
  line.valueColor = m_accentColor;
  line.scale = scale;
  line.header = true;
  m_lines.push_back(std::move(line));
}

void UINonModalDialog::addBlank(float scale) {
  DialogLine line;
  line.text.clear();
  line.scale = scale;
  line.header = false;
  m_lines.push_back(std::move(line));
}

void UINonModalDialog::addSeparator(float scale) {
  DialogLine line;
  line.separator = true;
  line.scale = scale;
  m_lines.push_back(std::move(line));
}

void UINonModalDialog::setFooter(std::string text, float scale, Color color) {
  m_footerText = std::move(text);
  m_footerScale = std::max(1.0f, scale);
  m_footerColor = color;
}

void UINonModalDialog::clearFooter() noexcept {
  m_footerText.clear();
}

Color UINonModalDialog::scaleColorAlpha(Color c, float factor) noexcept {
  const float f = std::clamp(factor, 0.0f, 1.0f);
  return Color(c.r, c.g, c.b,
               static_cast<uint8_t>(
                   std::clamp(static_cast<float>(c.a) * f, 0.0f, 255.0f)));
}

float UINonModalDialog::footerBlockHeight() const noexcept {
  if (m_footerText.empty()) {
    return 0.0f;
  }
  const float scale = std::max(1.0f, m_footerScale);
  return kFooterSepGap + kSeparatorThickness + kFooterAfterSep +
         scale * kLineHeightFactor + kFooterBottomLift;
}

float UINonModalDialog::lineStepAfter(size_t index) const noexcept {
  if (index + 1 >= m_lines.size()) {
    return 0.0f;
  }
  const DialogLine &ln = m_lines[index];
  const float scale = std::max(1.0f, ln.scale);
  const float lineH =
      ln.separator ? std::max(scale, 4.0f) : scale * kLineHeightFactor;
  float step = lineH + m_lineSpacing;
  // Clear gap under section headers so the next data row never collides.
  if (ln.header && !m_lines[index + 1].header &&
      !m_lines[index + 1].separator) {
    step += lineH * kAfterHeaderGapFactor;
  }
  return step;
}

void UINonModalDialog::recalculateLayout() {
  float maxLabelW = 0.0f;
  for (const DialogLine &ln : m_lines) {
    if (ln.value.empty() || ln.separator) {
      continue;
    }
    const float scale = std::max(1.0f, ln.scale);
    const float labelW =
        NavigableMenu::measureTextWidth(ln.text, scale, m_letterSpacing) +
        std::max(0.0f, ln.indent);
    maxLabelW = std::max(maxLabelW, labelW);
  }
  m_labelColumnWidth =
      m_labelColumnWidthOverride.value_or(maxLabelW + m_labelColumnGap);

  float contentWidth = 0.0f;
  float contentHeight = 0.0f;

  for (size_t i = 0; i < m_lines.size(); ++i) {
    const DialogLine &ln = m_lines[i];
    const float scale = std::max(1.0f, ln.scale);
    if (!ln.separator) {
      if (!ln.value.empty()) {
        const float valueW =
            NavigableMenu::measureTextWidth(ln.value, scale, m_letterSpacing);
        contentWidth =
            std::max(contentWidth, m_labelColumnWidth + valueW);
      } else if (!ln.text.empty()) {
        contentWidth = std::max(
            contentWidth,
            NavigableMenu::measureTextWidth(ln.text, scale, m_letterSpacing) +
                std::max(0.0f, ln.indent));
      }
    }
    if (i + 1 < m_lines.size()) {
      contentHeight += lineStepAfter(i);
    } else {
      const float lineH =
          ln.separator ? std::max(scale, 4.0f) : scale * kLineHeightFactor;
      contentHeight += lineH;
    }
  }

  if (!m_footerText.empty()) {
    contentWidth = std::max(
        contentWidth, NavigableMenu::measureTextWidth(
                          m_footerText, std::max(1.0f, m_footerScale),
                          m_letterSpacing));
    contentHeight += footerBlockHeight();
  }

  m_actualSize.x = std::max(m_minSize.x, contentWidth + m_padding * 2.0f);
  m_actualSize.y = std::max(m_minSize.y, contentHeight + m_padding * 2.0f);
  m_w = m_actualSize.x;
  m_h = m_actualSize.y;
  applyAnchorPosition();
}

void UINonModalDialog::applyAnchorPosition() {
  if (m_screenW <= 0.0f || m_screenH <= 0.0f) {
    return;
  }
  switch (m_anchor) {
  case DialogAnchor::TopLeft:
    m_x = m_edgeMargin;
    m_y = m_edgeMargin;
    break;
  case DialogAnchor::Custom:
    m_x = m_customOffset.x;
    m_y = m_customOffset.y;
    break;
  case DialogAnchor::Center:
  default:
    m_x = (m_screenW - m_actualSize.x) * 0.5f;
    m_y = (m_screenH - m_actualSize.y) * 0.5f;
    break;
  }
}

void UINonModalDialog::pollToggleInput() {
  if (!m_toggleEnabled) {
    return;
  }

  const bool keyToggle = m_toggleKey != Key::Unknown &&
                         Input::isKeyJustPressed(m_toggleKey);
  bool padSelect = false;
  if (m_togglePadButton.has_value()) {
    padSelect = anyGamepadButtonJustPressed(*m_togglePadButton);
  }

  if (keyToggle || padSelect) {
    toggle();
  }
}

void UINonModalDialog::pollDismissInput() {
  if (!m_isOpen || !m_closeOnCancel) {
    return;
  }
  if (Input::isKeyJustPressed(Key::Escape) ||
      anyGamepadButtonJustPressed(GamepadButton::B)) {
    close();
  }
}

void UINonModalDialog::update(Input & /*input*/, float /*dt*/) {
  pollToggleInput();
  pollDismissInput();
  if (!m_isOpen || !isVisible()) {
    return;
  }
  refreshContent();
  recalculateLayout();
}

void UINonModalDialog::drawBackground(VectorBatch &batch) {
  if (!backgroundEnabled() || !isVisible() || m_w <= 0.0f || m_h <= 0.0f) {
    return;
  }
  const Color fill = backgroundColor();
  if (fill.a == 0) {
    return;
  }

  const float C = std::min(kChamferPx, std::min(m_w, m_h) * 0.25f);
  const float x0 = m_x;
  const float y0 = m_y;
  const float x1 = m_x + m_w;
  const float y1 = m_y + m_h;

  std::vector<Vector2> outline;
  outline.reserve(6);
  outline.emplace_back(x0 + C, y0);
  outline.emplace_back(x1, y0);
  outline.emplace_back(x1, y1 - C);
  outline.emplace_back(x1 - C, y1);
  outline.emplace_back(x0, y1);
  outline.emplace_back(x0, y0 + C);

  // Guarantee 100% opaque chamfered panel fill so underlying stars/scene never bleed through
  batch.fillPolygon(outline, Color(fill.r, fill.g, fill.b, 255));
}

void UINonModalDialog::drawChrome(VectorBatch &batch) {
  const float C = std::min(kChamferPx, std::min(m_w, m_h) * 0.25f);
  const float x0 = m_x;
  const float y0 = m_y;
  const float x1 = m_x + m_w;
  const float y1 = m_y + m_h;

  drawBackground(batch);

  std::vector<Vector2> outline;
  outline.reserve(6);
  outline.emplace_back(x0 + C, y0);
  outline.emplace_back(x1, y0);
  outline.emplace_back(x1, y1 - C);
  outline.emplace_back(x1 - C, y1);
  outline.emplace_back(x0, y1);
  outline.emplace_back(x0, y0 + C);

  std::vector<Vector2> glowOutline;
  glowOutline.reserve(6);
  const float g = kOuterGlowPx;
  glowOutline.emplace_back(x0 + C - g, y0 - g);
  glowOutline.emplace_back(x1 + g, y0 - g);
  glowOutline.emplace_back(x1 + g, y1 - C + g);
  glowOutline.emplace_back(x1 - C + g, y1 + g);
  glowOutline.emplace_back(x0 - g, y1 + g);
  glowOutline.emplace_back(x0 - g, y0 + C - g);
  batch.drawPolyline(glowOutline, kOuterBorderThickness,
                     scaleColorAlpha(m_borderColor, 0.25f), true);
  batch.drawPolyline(outline, kInnerBorderThickness, m_borderColor, true);

  const Color bracketCol = scaleColorAlpha(m_accentColor, 0.9f);
  const float bracket = kBracketSize;
  const float inset = std::max(4.0f, C * 0.55f + 3.0f);
  batch.drawLine(Vector2(x0 + inset, y0 + inset),
                 Vector2(x0 + inset + bracket, y0 + inset), kBracketThickness,
                 bracketCol);
  batch.drawLine(Vector2(x0 + inset, y0 + inset),
                 Vector2(x0 + inset, y0 + inset + bracket), kBracketThickness,
                 bracketCol);
  batch.drawLine(Vector2(x1 - inset - bracket, y0 + inset),
                 Vector2(x1 - inset, y0 + inset), kBracketThickness, bracketCol);
  batch.drawLine(Vector2(x1 - inset, y0 + inset),
                 Vector2(x1 - inset, y0 + inset + bracket), kBracketThickness,
                 bracketCol);
  batch.drawLine(Vector2(x0 + inset, y1 - inset - bracket),
                 Vector2(x0 + inset, y1 - inset), kBracketThickness, bracketCol);
  batch.drawLine(Vector2(x0 + inset, y1 - inset),
                 Vector2(x0 + inset + bracket, y1 - inset), kBracketThickness,
                 bracketCol);
  batch.drawLine(Vector2(x1 - inset, y1 - inset - bracket),
                 Vector2(x1 - inset, y1 - inset), kBracketThickness, bracketCol);
  batch.drawLine(Vector2(x1 - inset - bracket, y1 - inset),
                 Vector2(x1 - inset, y1 - inset), kBracketThickness, bracketCol);
}

void UINonModalDialog::drawContent(VectorBatch &batch, float contentLeft,
                                   float contentTop) {
  float y = contentTop;
  const float contentRight = m_x + m_w - m_padding;
  for (size_t i = 0; i < m_lines.size(); ++i) {
    const DialogLine &ln = m_lines[i];
    const float scale = std::max(1.0f, ln.scale);
    const float lineH =
        ln.separator ? std::max(scale, 4.0f) : scale * kLineHeightFactor;
    if (ln.separator) {
      const float sepY = y + lineH * 0.5f;
      batch.drawLine(Vector2(contentLeft, sepY), Vector2(contentRight, sepY),
                     kSeparatorThickness, scaleColorAlpha(m_borderColor, 0.35f));
    } else if (!ln.value.empty()) {
      const float labelX = contentLeft + std::max(0.0f, ln.indent);
      const float valueX = contentLeft + m_labelColumnWidth;
      batch.drawVectorText(ln.text, Vector2(labelX, y), scale, ln.color,
                           m_letterSpacing, true);
      batch.drawVectorText(ln.value, Vector2(valueX, y), scale, ln.valueColor,
                           m_letterSpacing, true);
    } else if (!ln.text.empty()) {
      const Color col = ln.header ? m_accentColor : ln.color;
      const float textX = contentLeft + std::max(0.0f, ln.indent);
      batch.drawVectorText(ln.text, Vector2(textX, y), scale, col,
                           m_letterSpacing, true);
    }
    if (i + 1 < m_lines.size()) {
      y += lineStepAfter(i);
    }
  }
}

void UINonModalDialog::drawFooter(VectorBatch &batch, float contentLeft,
                                  float contentRight, float contentBottom) {
  if (m_footerText.empty()) {
    return;
  }
  const float scale = std::max(1.0f, m_footerScale);
  const float textH = scale * kLineHeightFactor;
  const float textY = contentBottom - textH - kFooterBottomLift;
  const float sepY = textY - kFooterAfterSep - kSeparatorThickness * 0.5f;
  batch.drawLine(Vector2(contentLeft, sepY), Vector2(contentRight, sepY),
                 kSeparatorThickness, scaleColorAlpha(m_borderColor, 0.4f));
  batch.drawVectorText(m_footerText, Vector2(contentLeft, textY), scale,
                       m_footerColor, m_letterSpacing, false);
}

void UINonModalDialog::draw(VectorBatch &batch) {
  if (!m_isOpen || !isVisible()) {
    return;
  }
  if (m_screenW <= 0.0f || m_screenH <= 0.0f) {
    return;
  }

  drawChrome(batch);
  const float contentLeft = m_x + m_padding;
  const float contentRight = m_x + m_w - m_padding;
  const float contentTop = m_y + m_padding;
  const float contentBottom = m_y + m_h - m_padding;
  drawContent(batch, contentLeft, contentTop);
  drawFooter(batch, contentLeft, contentRight, contentBottom);
}

} // namespace thengine::ui
