#include "thengine/ui/UIToastNotification.h"
#include "thengine/Input.h"
#include "thengine/Renderer.h"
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

/** Panel fill RGBA; alpha scaled by toast alpha in draw(). */
const Color kPanelFillBase(6, 12, 20, 215);

constexpr float kChamferPx = 10.0f;
constexpr float kFadeInSlidePx = 10.0f;
constexpr float kHeaderTagScaleFactor = 0.42f;
constexpr float kHeaderTagMinScale = 5.5f;
/** Outer glow polyline (~1–2px outside frame). */
constexpr float kOuterGlowPx = 1.5f;
constexpr float kOuterBorderThickness = 2.0f;
constexpr float kInnerBorderThickness = 1.75f;
constexpr float kBracketSize = 7.0f;
constexpr float kBracketThickness = 2.0f;

constexpr float kAutoHoldBaseSec = 1.2f;
constexpr float kAutoHoldPerWordSec = 0.35f;
constexpr float kAutoHoldMinSec = 1.5f;
constexpr float kAutoHoldMaxSec = 8.0f;

/** Match VectorBatch::drawVectorText newline pitch (scale * 1.45). */
constexpr float kDefaultLineHeightFactor = 1.45f;
/** Gap between header tag row and first body line. */
constexpr float kHeaderBodyGap = 6.0f;
/** Extra bottom inset so glow strokes stay inside the frame. */
constexpr float kBodyBottomGlowPad = 4.0f;

} // namespace

float computeAutoHoldDuration(std::string_view text) noexcept {
  int wordCount = 0;
  std::istringstream iss{std::string(text)};
  std::string w;
  while (iss >> w) {
    ++wordCount;
  }
  const float raw =
      kAutoHoldBaseSec +
      static_cast<float>(wordCount) * kAutoHoldPerWordSec;
  return std::clamp(raw, kAutoHoldMinSec, kAutoHoldMaxSec);
}

UIToastNotification::UIToastNotification() = default;

void UIToastNotification::setScreenSize(float width, float height) noexcept {
  m_screenW = width;
  m_screenH = height;
  if (m_state != ToastState::INACTIVE && !m_current.text.empty()) {
    layoutCurrentToast();
  }
}

bool UIToastNotification::hasActiveOrQueued() const noexcept {
  return m_state != ToastState::INACTIVE || !m_queue.empty();
}

void UIToastNotification::beginShowingIfIdle() {
  if (m_state == ToastState::INACTIVE && !m_queue.empty()) {
    startNextToast();
  }
}

void UIToastNotification::queueToast(std::string text, Color textColor,
                                     Color borderColor, float holdDuration) {
  ToastItem item;
  item.text = std::move(text);
  item.textColor = textColor;
  item.borderColor = borderColor;
  item.holdDuration = holdDuration;
  queueToastEx(std::move(item));
}

void UIToastNotification::queueToastEx(ToastItem item) {
  m_queue.push_back(std::move(item));
  beginShowingIfIdle();
}

void UIToastNotification::queuePriorityToast(std::string text, Color textColor,
                                             Color borderColor,
                                             float holdDuration,
                                             bool interruptCurrent) {
  ToastItem item;
  item.text = std::move(text);
  item.textColor = textColor;
  item.borderColor = borderColor;
  item.holdDuration = holdDuration;
  queuePriorityToastEx(std::move(item), interruptCurrent);
}

void UIToastNotification::queuePriorityToastEx(ToastItem item,
                                               bool interruptCurrent) {
  m_queue.push_front(std::move(item));

  if (interruptCurrent && m_state != ToastState::INACTIVE) {
    dismissCurrent();
    return;
  }
  beginShowingIfIdle();
}

void UIToastNotification::clearQueue() {
  m_queue.clear();
  m_state = ToastState::INACTIVE;
  m_stateTimer = 0.0f;
  m_currentAlpha = 0.0f;
  m_animTime = 0.0f;
  m_actualHoldDuration = 0.0f;
  m_current = {};
  m_formattedLines.clear();
  deactivate();
}

void UIToastNotification::dismissCurrent() {
  if (m_state == ToastState::INACTIVE) {
    return;
  }
  m_state = ToastState::FADE_OUT;
  m_stateTimer = 0.0f;
}

Color UIToastNotification::scaleColorAlpha(Color c, float factor) noexcept {
  const float f = std::clamp(factor, 0.0f, 1.0f);
  const uint8_t a =
      static_cast<uint8_t>(std::clamp(static_cast<float>(c.a) * f, 0.0f, 255.0f));
  return Color(c.r, c.g, c.b, a);
}

bool UIToastNotification::isWarningBorder(Color c) noexcept {
  return static_cast<float>(c.r) > static_cast<float>(c.g) + 45.0f &&
         static_cast<float>(c.r) > static_cast<float>(c.b) + 45.0f &&
         c.r > 140;
}

[[nodiscard]] bool isOrangeHazardBorder(Color c) noexcept {
  const float r = static_cast<float>(c.r);
  const float g = static_cast<float>(c.g);
  const float b = static_cast<float>(c.b);
  // Orange/amber warning — exclude gold rewards (high G near R, e.g. 255,215,0).
  return r > 170.0f && g > 80.0f && g < 170.0f && b < 130.0f && r > g - 30.0f &&
         r > b + 40.0f;
}

[[nodiscard]] bool isHazardBorder(Color c) noexcept {
  const bool redDominant =
      static_cast<float>(c.r) > static_cast<float>(c.g) + 45.0f &&
      static_cast<float>(c.r) > static_cast<float>(c.b) + 45.0f && c.r > 140;
  return redDominant || isOrangeHazardBorder(c);
}

/** Gold / warm reward borders (e.g. 255,215,0). Excludes pure yellow warnings. */
[[nodiscard]] bool isGoldRewardBorder(Color c) noexcept {
  const float r = static_cast<float>(c.r);
  const float g = static_cast<float>(c.g);
  const float b = static_cast<float>(c.b);
  return r > 180.0f && g > 150.0f && g < r * 0.95f && b < 110.0f &&
         g > r * 0.65f && r > b + 60.0f;
}

/** Green success / mission-progress borders (e.g. 0,255,0). */
[[nodiscard]] bool isGreenSuccessBorder(Color c) noexcept {
  const float r = static_cast<float>(c.r);
  const float g = static_cast<float>(c.g);
  const float b = static_cast<float>(c.b);
  return g > 160.0f && g > r + 40.0f && g > b + 40.0f;
}

/** Cyan / teal HUD borders (e.g. 0,255,255) — milestone accent with gold text. */
[[nodiscard]] bool isCyanAccentBorder(Color c) noexcept {
  const float r = static_cast<float>(c.r);
  const float g = static_cast<float>(c.g);
  const float b = static_cast<float>(c.b);
  return b > 180.0f && g > 180.0f && b > r + 60.0f && g > r + 40.0f;
}

const char *UIToastNotification::toastHeaderTag(std::string_view text,
                                                Color textColor,
                                                Color borderColor) noexcept {
  if (isHazardBorder(borderColor)) {
    return "/// HAZARD ALERT";
  }
  // Domain rank-up: gold fill + cyan frame + milestone copy.
  if (isCyanAccentBorder(borderColor) && isGoldRewardBorder(textColor) &&
      text.find("TIER ADVANCED") != std::string_view::npos) {
    return "/// RANK ADVANCEMENT";
  }
  if (isGoldRewardBorder(borderColor)) {
    return "/// REWARD";
  }
  if (isGreenSuccessBorder(borderColor)) {
    return "/// MISSION UPDATE";
  }
  return "/// COMM LINK";
}

std::vector<std::string>
UIToastNotification::wrapText(std::string_view text, float maxWidth) const {
  std::vector<std::string> lines;
  if (maxWidth <= 0.0f) {
    lines.emplace_back(std::string(text));
    return lines;
  }

  // Honor explicit newlines as hard breaks (milestone subtext, etc.), then
  // reuse NavigableMenu wrap for each paragraph (same advance as VectorBatch).
  size_t start = 0;
  while (start <= text.size()) {
    const size_t nl = text.find('\n', start);
    const std::string_view paragraph =
        (nl == std::string_view::npos) ? text.substr(start)
                                       : text.substr(start, nl - start);
    if (paragraph.empty()) {
      if (!lines.empty() || nl != std::string_view::npos) {
        lines.emplace_back();
      }
    } else {
      auto wrapped = NavigableMenu::wrapText(paragraph, maxWidth, m_textScale,
                                             m_letterSpacing);
      lines.insert(lines.end(), wrapped.begin(), wrapped.end());
    }
    if (nl == std::string_view::npos) {
      break;
    }
    start = nl + 1;
  }
  return lines;
}

void UIToastNotification::layoutCurrentToast() {
  m_formattedLines.clear();
  if (m_current.text.empty() || m_screenW <= 0.0f || m_screenH <= 0.0f) {
    return;
  }

  float contentMax = std::max(0.0f, m_maxContentWidth);
  const float screenContent =
      std::max(0.0f, m_screenW - m_paddingX * 2.0f);
  contentMax = std::min(contentMax, screenContent);

  m_formattedLines = wrapText(m_current.text, contentMax);
  if (m_formattedLines.empty()) {
    m_formattedLines.push_back(m_current.text);
  }

  float maxLineW = 0.0f;
  for (const std::string &ln : m_formattedLines) {
    maxLineW =
        std::max(maxLineW, NavigableMenu::measureTextWidth(ln, m_textScale,
                                                          m_letterSpacing));
  }

  const float tagScale =
      std::max(kHeaderTagMinScale, m_textScale * kHeaderTagScaleFactor);
  const auto resolveHeaderTag = [](const ToastItem &item) noexcept -> std::string_view {
    if (!item.headerTag.empty()) {
      return item.headerTag;
    }
    switch (item.category) {
    case ToastCategory::Hazard:
    case ToastCategory::Warning:
      return "/// HAZARD ALERT";
    case ToastCategory::Milestone:
      return "/// MILESTONE";
    case ToastCategory::Reward:
      return "/// REWARD";
    case ToastCategory::Success:
      return "/// UPDATE";
    case ToastCategory::Info:
      return "/// NOTICE";
    case ToastCategory::Auto:
    default:
      return toastHeaderTag(item.text, item.textColor, item.borderColor);
    }
  };
  const std::string_view tag = resolveHeaderTag(m_current);
  const float tagW =
      NavigableMenu::measureTextWidth(tag, tagScale, m_letterSpacing);
  maxLineW = std::max(maxLineW, tagW);

  const float lineH = m_fontLineHeight > 0.0f
                          ? m_fontLineHeight
                          : std::max(m_textScale * kDefaultLineHeightFactor,
                                     16.0f);
  const int nLines = static_cast<int>(m_formattedLines.size());
  // Auto-grow: one lineH per wrapped row + gaps between rows.
  const float bodyH = nLines > 0
                          ? static_cast<float>(nLines) * lineH +
                                static_cast<float>(std::max(0, nLines - 1)) *
                                    m_lineSpacing +
                                kBodyBottomGlowPad
                          : 0.0f;

  const float headerRowH = tagScale * 1.15f + 3.0f;

  m_w = maxLineW + m_paddingX * 2.0f;
  m_h = m_paddingY * 2.0f + headerRowH + kHeaderBodyGap + bodyH;

  m_x = (m_screenW - m_w) * 0.5f;
  if (m_anchor == ToastAnchor::TopCenter) {
    const float frac = std::clamp(m_topAnchorYFraction, 0.0f, 1.0f);
    m_y = m_screenH * frac;
  } else {
    m_y = std::max(0.0f, m_screenH - m_edgeMargin - m_h);
  }
}

void UIToastNotification::startNextToast() {
  if (m_queue.empty()) {
    m_state = ToastState::INACTIVE;
    m_stateTimer = 0.0f;
    m_currentAlpha = 0.0f;
    m_actualHoldDuration = 0.0f;
    m_current = {};
    m_formattedLines.clear();
    deactivate();
    return;
  }
  activate();
  m_current = std::move(m_queue.front());
  m_queue.pop_front();
  m_animTime = 0.0f;

  if (m_current.holdDuration > 0.0f) {
    m_actualHoldDuration = m_current.holdDuration;
  } else {
    m_actualHoldDuration = computeAutoHoldDuration(m_current.text);
  }

  layoutCurrentToast();
  m_state = ToastState::FADE_IN;
  m_stateTimer = 0.0f;
  m_currentAlpha = 0.0f;
}

void UIToastNotification::finishAndAdvance() {
  m_current = {};
  m_actualHoldDuration = 0.0f;
  m_formattedLines.clear();
  if (m_queue.empty()) {
    m_state = ToastState::INACTIVE;
    m_stateTimer = 0.0f;
    m_currentAlpha = 0.0f;
    deactivate();
  } else {
    startNextToast();
  }
}

void UIToastNotification::update(Input & /*input*/, float dt) {
  // Ignore UIComponent visible/enabled — see shouldUpdate().
  if (m_state == ToastState::INACTIVE && m_queue.empty()) {
    return;
  }
  stepToast(dt);
}

void UIToastNotification::update(float dt) {
  // Host may call via ActiveRenderObject only while isActive(); also allow
  // HudLayer to tick whenever there is something to expire.
  if (m_state == ToastState::INACTIVE && m_queue.empty()) {
    return;
  }
  stepToast(dt);
}

void UIToastNotification::stepToast(float dt) {
  const float t = std::max(0.0f, dt);
  m_animTime += t;
  switch (m_state) {
  case ToastState::INACTIVE:
    break;
  case ToastState::FADE_IN:
    m_stateTimer += t;
    m_currentAlpha =
        m_fadeInSec > 0.0f ? std::clamp(m_stateTimer / m_fadeInSec, 0.0f, 1.0f)
                           : 1.0f;
    if (m_stateTimer >= m_fadeInSec) {
      m_state = ToastState::HOLD;
      m_stateTimer = 0.0f;
      m_currentAlpha = 1.0f;
    }
    break;
  case ToastState::HOLD:
    m_stateTimer += t;
    if (m_stateTimer >= m_actualHoldDuration) {
      m_state = ToastState::FADE_OUT;
      m_stateTimer = 0.0f;
    }
    break;
  case ToastState::FADE_OUT:
    m_stateTimer += t;
    m_currentAlpha =
        m_fadeOutSec > 0.0f
            ? std::clamp(1.0f - m_stateTimer / m_fadeOutSec, 0.0f, 1.0f)
            : 0.0f;
    if (m_stateTimer >= m_fadeOutSec) {
      finishAndAdvance();
    }
    break;
  }
}

void UIToastNotification::render(Renderer * /*renderer*/) {
  // HUD submits vector glyphs via draw(VectorBatch&) in HudLayer.
}

void UIToastNotification::draw(VectorBatch &batch) {
  if (!isActive() || !isVisible() || m_state == ToastState::INACTIVE ||
      m_current.text.empty()) {
    return;
  }
  if (m_screenW <= 0.0f || m_screenH <= 0.0f) {
    return;
  }

  const float a = std::clamp(m_currentAlpha, 0.0f, 1.0f);
  if (a <= 0.0f) {
    return;
  }

  const float slide =
      (m_state == ToastState::FADE_IN) ? (1.0f - a) * kFadeInSlidePx : 0.0f;
  const float baseX = m_x;
  const float baseY = m_y - slide;

  const float C = std::min(kChamferPx, std::min(m_w, m_h) * 0.25f);
  const float x0 = baseX;
  const float y0 = baseY;

  const bool hazard =
      (m_current.category == ToastCategory::Hazard ||
       m_current.category == ToastCategory::Warning) ||
      (m_current.category == ToastCategory::Auto &&
       isHazardBorder(m_current.borderColor));
  const bool milestone =
      (m_current.category == ToastCategory::Milestone ||
       m_current.category == ToastCategory::Reward) ||
      (m_current.category == ToastCategory::Auto &&
       (isGoldRewardBorder(m_current.borderColor) ||
        (isCyanAccentBorder(m_current.borderColor) &&
         isGoldRewardBorder(m_current.textColor) &&
         m_current.text.find("TIER ADVANCED") != std::string::npos)));
  // Hazard: sharp red pulse. Milestone: slower golden/cyan breath.
  const float pulse =
      hazard ? (0.8f + 0.2f * std::sin(m_stateTimer * 10.0f))
             : (milestone ? (0.88f + 0.12f * std::sin(m_stateTimer * 5.0f))
                          : 1.0f);

  UIVectorFrame frame{};
  frame.x = x0;
  frame.y = y0;
  frame.w = m_w;
  frame.h = m_h;
  frame.chamfer = kChamferPx;
  frame.borderThickness = kInnerBorderThickness;
  frame.outerGlowPx = kOuterGlowPx;
  frame.outerGlowThickness = kOuterBorderThickness;
  frame.outerGlowColor = scaleColorAlpha(m_current.borderColor, a * 0.25f);
  frame.bracketSize = kBracketSize;
  frame.bracketThickness = kBracketThickness;
  frame.bracketInset =
      std::max(4.0f, std::min(m_paddingX, m_paddingY) * 0.35f + C * 0.2f);
  frame.drawBrackets = true;
  frame.fill = scaleColorAlpha(kPanelFillBase, a);
  frame.border = scaleColorAlpha(m_current.borderColor, a * pulse);
  frame.bracket = scaleColorAlpha(Color(210, 248, 255, 255), a * pulse);
  frame.draw(batch);

  const float tagScale =
      std::max(kHeaderTagMinScale, m_textScale * kHeaderTagScaleFactor);
  const float headerRowH = tagScale * 1.15f + 3.0f;
  const Color tagColor = scaleColorAlpha(
      Color(160, 210, 230, 255),
      a * 0.6f * ((hazard || milestone) ? pulse : 1.0f));

  const float tagInsetX = std::max(m_paddingX, C * 0.35f);
  std::string_view headerLabel = m_current.headerTag;
  if (headerLabel.empty()) {
    switch (m_current.category) {
    case ToastCategory::Hazard:
    case ToastCategory::Warning:
      headerLabel = "/// HAZARD ALERT";
      break;
    case ToastCategory::Milestone:
      headerLabel = "/// MILESTONE";
      break;
    case ToastCategory::Reward:
      headerLabel = "/// REWARD";
      break;
    case ToastCategory::Success:
      headerLabel = "/// UPDATE";
      break;
    case ToastCategory::Info:
      headerLabel = "/// NOTICE";
      break;
    case ToastCategory::Auto:
    default:
      headerLabel = toastHeaderTag(m_current.text, m_current.textColor,
                                   m_current.borderColor);
      break;
    }
  }
  // VectorBatch::drawVectorText uses the top-left of the unit glyph cell.
  batch.drawVectorText(
      headerLabel,
      Vector2(x0 + tagInsetX, y0 + m_paddingY), tagScale, tagColor,
      m_letterSpacing, false);

  const float lineH = m_fontLineHeight > 0.0f
                          ? m_fontLineHeight
                          : std::max(m_textScale * kDefaultLineHeightFactor,
                                     16.0f);
  const float glyphH = m_textScale; // unit glyph cell height matches scale
  const Color tc = scaleColorAlpha(m_current.textColor, a);

  // Top-align wrapped body under the header (height already auto-grows to fit).
  const float bodyTop = y0 + m_paddingY + headerRowH + kHeaderBodyGap;
  float y = bodyTop + (lineH - glyphH) * 0.5f;
  if (m_formattedLines.empty()) {
    const float textW =
        batch.getTextWidth(m_current.text, m_textScale, m_letterSpacing);
    const float textX = x0 + (m_w - textW) * 0.5f;
    batch.drawVectorText(m_current.text, Vector2(textX, y), m_textScale, tc,
                         m_letterSpacing, true);
    return;
  }

  for (const std::string &ln : m_formattedLines) {
    const float textW =
        batch.getTextWidth(ln, m_textScale, m_letterSpacing);
    const float textX = x0 + (m_w - textW) * 0.5f;
    batch.drawVectorText(ln, Vector2(textX, y), m_textScale, tc,
                         m_letterSpacing, true);
    y += lineH + m_lineSpacing;
  }
}

} // namespace thengine::ui
