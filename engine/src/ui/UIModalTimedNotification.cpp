#include "thengine/ui/UIModalTimedNotification.h"
#include "thengine/Input.h"
#include "thengine/graphics/VectorBatch.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/ui/NavigableMenu.h"
#include "thengine/ui/UIVectorFrame.h"

#include <algorithm>
#include <cmath>
#include <sstream>
#include <string_view>

namespace thengine::ui {

namespace {

const Color kPanelFill(8, 14, 22, 230);
constexpr float kChamferPx = 10.0f;
constexpr float kBorderThickness = 1.85f;
constexpr float kBracketSize = 7.0f;
constexpr float kBracketThickness = 1.85f;
constexpr float kLineHeightFactor = 1.45f;

} // namespace

UIModalTimedNotification::UIModalTimedNotification() {
  setBackgroundEnabled(false);
}

void UIModalTimedNotification::setScreenSize(float width,
                                             float height) noexcept {
  const float w = std::max(0.0f, width);
  const float h = std::max(0.0f, height);
  if (w == m_screenW && h == m_screenH) {
    return;
  }
  m_screenW = w;
  m_screenH = h;
  m_layoutDirty = true;
  if (m_phase != Phase::Inactive) {
    layout();
  }
}

Color UIModalTimedNotification::scaleAlpha(Color c, float a) noexcept {
  const float f = std::clamp(a, 0.0f, 1.0f);
  return Color(c.r, c.g, c.b,
               static_cast<uint8_t>(
                   std::clamp(static_cast<float>(c.a) * f, 0.0f, 255.0f)));
}

std::vector<std::string>
UIModalTimedNotification::splitAndWrap(std::string_view text,
                                       float maxWidth) const {
  std::vector<std::string> out;
  if (text.empty()) {
    return out;
  }

  std::string paragraph;
  auto flushParagraph = [&]() {
    if (paragraph.empty()) {
      out.emplace_back();
      return;
    }
    std::istringstream iss(paragraph);
    std::string word;
    std::string line;
    while (iss >> word) {
      const std::string candidate = line.empty() ? word : line + " " + word;
      const float w =
          NavigableMenu::measureTextWidth(candidate, m_textScale, m_letterSpacing);
      if (!line.empty() && w > maxWidth) {
        out.push_back(line);
        line = word;
      } else {
        line = candidate;
      }
    }
    if (!line.empty()) {
      out.push_back(line);
    }
    paragraph.clear();
  };

  for (char ch : text) {
    if (ch == '\n') {
      flushParagraph();
    } else {
      paragraph.push_back(ch);
    }
  }
  flushParagraph();
  return out;
}

void UIModalTimedNotification::layout() {
  m_lines.clear();
  if (m_screenW <= 0.0f || m_text.empty()) {
    return;
  }
  const float screenContent = std::max(0.0f, m_screenW - m_paddingX * 2.0f);
  const float contentMax = std::min(m_maxContentWidth, screenContent);
  m_lines = splitAndWrap(m_text, contentMax);
  if (m_lines.empty()) {
    m_lines.push_back(m_text);
  }

  float maxLineW = 0.0f;
  for (const std::string &ln : m_lines) {
    maxLineW = std::max(
        maxLineW,
        NavigableMenu::measureTextWidth(ln, m_textScale, m_letterSpacing));
  }

  const float lineH = std::max(m_textScale * kLineHeightFactor, 16.0f);
  const int n = static_cast<int>(m_lines.size());
  const float bodyH =
      n > 0 ? static_cast<float>(n) * lineH +
                  static_cast<float>(std::max(0, n - 1)) * m_lineSpacing
            : 0.0f;

  m_w = maxLineW + m_paddingX * 2.0f;
  m_h = bodyH + m_paddingY * 2.0f;
  m_x = (m_screenW - m_w) * 0.5f;
  m_y = (m_screenH - m_h) * 0.5f;
  m_layoutDirty = false;
}

void UIModalTimedNotification::show(std::string text, float duration,
                                    Color textColor, Color borderColor) {
  m_text = std::move(text);
  m_textColor = textColor;
  m_borderColor = borderColor;
  const float total = duration > 0.0f ? duration : kDefaultDuration;
  m_holdSec = std::max(0.05f, total - kFadeInSec - kFadeOutSec);
  m_timer = 0.0f;
  m_alpha = 0.0f;
  m_phase = Phase::FadeIn;
  setVisible(true);
  layout();
}

void UIModalTimedNotification::clear() {
  m_phase = Phase::Inactive;
  m_timer = 0.0f;
  m_alpha = 0.0f;
  m_text.clear();
  m_lines.clear();
}

void UIModalTimedNotification::update(Input & /*input*/, float dt) {
  update(dt);
}

void UIModalTimedNotification::update(float dt) {
  if (m_phase == Phase::Inactive) {
    return;
  }
  step(std::max(0.0f, dt));
}

void UIModalTimedNotification::step(float dt) {
  m_timer += dt;
  switch (m_phase) {
  case Phase::FadeIn:
    m_alpha =
        kFadeInSec > 0.0f ? std::clamp(m_timer / kFadeInSec, 0.0f, 1.0f) : 1.0f;
    if (m_timer >= kFadeInSec) {
      m_phase = Phase::Hold;
      m_timer = 0.0f;
      m_alpha = 1.0f;
    }
    break;
  case Phase::Hold:
    m_alpha = 1.0f;
    if (m_timer >= m_holdSec) {
      m_phase = Phase::FadeOut;
      m_timer = 0.0f;
    }
    break;
  case Phase::FadeOut:
    m_alpha = kFadeOutSec > 0.0f
                  ? std::clamp(1.0f - m_timer / kFadeOutSec, 0.0f, 1.0f)
                  : 0.0f;
    if (m_timer >= kFadeOutSec) {
      clear();
    }
    break;
  case Phase::Inactive:
    break;
  }
}

void UIModalTimedNotification::draw(VectorBatch &batch) {
  if (m_phase == Phase::Inactive || m_text.empty() || m_alpha <= 0.0f ||
      m_screenW <= 0.0f) {
    return;
  }

  if (m_layoutDirty) {
    layout();
  }
  if (m_lines.empty()) {
    return;
  }

  const float a = m_alpha;
  const float C = std::min(kChamferPx, std::min(m_w, m_h) * 0.25f);
  const float x0 = m_x;
  const float y0 = m_y;

  UIVectorFrame frame{};
  frame.x = m_x;
  frame.y = m_y;
  frame.w = m_w;
  frame.h = m_h;
  frame.chamfer = kChamferPx;
  frame.borderThickness = kBorderThickness;
  frame.bracketSize = kBracketSize;
  frame.bracketThickness = kBracketThickness;
  frame.bracketInset = std::max(4.0f, m_paddingY * 0.4f + C * 0.15f);
  frame.drawBrackets = true;
  frame.fill = scaleAlpha(kPanelFill, a);
  frame.border = scaleAlpha(m_borderColor, a);
  frame.bracket = scaleAlpha(Color(200, 240, 255, 255), a);
  frame.draw(batch);

  const float lineH = std::max(m_textScale * kLineHeightFactor, 16.0f);
  const Color tc = scaleAlpha(m_textColor, a);
  float y = y0 + m_paddingY + (lineH - m_textScale) * 0.5f;
  for (const std::string &ln : m_lines) {
    const float textW = batch.getTextWidth(ln, m_textScale, m_letterSpacing);
    const float textX = x0 + (m_w - textW) * 0.5f;
    batch.drawVectorText(ln, Vector2(textX, y), m_textScale, tc,
                         m_letterSpacing, true);
    y += lineH + m_lineSpacing;
  }
}

} // namespace thengine::ui
