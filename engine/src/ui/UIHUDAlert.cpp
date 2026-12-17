#include "thengine/ui/UIHUDAlert.h"
#include "thengine/Input.h"
#include "thengine/audio/AudioManager.h"
#include "thengine/graphics/VectorBatch.h"
#include "thengine/primitives/Vector2.h"

#include <algorithm>
#include <cmath>
#include <string_view>
#include <vector>

namespace thengine::ui {

namespace {

constexpr float kChamferPx = 8.0f;
constexpr float kTopY = 72.0f;
constexpr float kBorderThickness = 1.85f;
constexpr float kBracketSize = 6.0f;
constexpr float kBracketThickness = 1.75f;

const Color kPanelFill(10, 8, 6, 230);

[[nodiscard]] int alertPriority(HUDAlertSeverity severity) noexcept {
  switch (severity) {
  case HUDAlertSeverity::Critical:
    return 2;
  case HUDAlertSeverity::Warning:
    return 1;
  case HUDAlertSeverity::ActionDenied:
  default:
    return 0;
  }
}

} // namespace

UIHUDAlert::UIHUDAlert() {
  setBackgroundEnabled(false);
}

void UIHUDAlert::setScreenSize(float width, float height) noexcept {
  m_screenW = std::max(0.0f, width);
  m_screenH = std::max(0.0f, height);
  if (m_phase != Phase::Inactive) {
    layout();
  }
}

Color UIHUDAlert::textColorFor(HUDAlertSeverity severity) noexcept {
  switch (severity) {
  case HUDAlertSeverity::Critical:
    return Color(255, 70, 55, 255);
  case HUDAlertSeverity::Warning:
    return Color(255, 175, 70, 255);
  case HUDAlertSeverity::ActionDenied:
  default:
    return Color(255, 210, 90, 255);
  }
}

Color UIHUDAlert::borderColorFor(HUDAlertSeverity severity) noexcept {
  switch (severity) {
  case HUDAlertSeverity::Critical:
    return Color(255, 40, 40, 255);
  case HUDAlertSeverity::Warning:
    return Color(255, 140, 50, 255);
  case HUDAlertSeverity::ActionDenied:
  default:
    return Color(255, 190, 60, 255);
  }
}

Color UIHUDAlert::scaleAlpha(Color c, float a) noexcept {
  const float f = std::clamp(a, 0.0f, 1.0f);
  return Color(c.r, c.g, c.b,
               static_cast<uint8_t>(
                   std::clamp(static_cast<float>(c.a) * f, 0.0f, 255.0f)));
}

void UIHUDAlert::playAlertSound(HUDAlertSeverity severity) {
  if (!m_audio) {
    return;
  }
  const int prio = alertPriority(severity);
  // Single-slot HUD bus: always clear prior HUD-alert SFX on overwrite.
  if (m_lastAudioPriority >= 0) {
    m_audio->stopHudAlert();
  }
  switch (severity) {
  case HUDAlertSeverity::Critical:
    m_audio->playHudAlertCritical();
    break;
  case HUDAlertSeverity::Warning:
    m_audio->playHudAlertWarning();
    break;
  case HUDAlertSeverity::ActionDenied:
  default:
    m_audio->playHudAlertActionDenied();
    break;
  }
  m_lastAudioPriority = prio;
}

void UIHUDAlert::show(std::string text, HUDAlertSeverity severity,
                      float duration) {
  m_text = std::move(text);
  m_severity = severity;
  const float total = duration > 0.0f ? duration : kDefaultDuration;
  m_holdSec = std::max(0.05f, total - kFadeOutSec);
  m_timer = 0.0f;
  m_alpha = 1.0f;
  m_phase = Phase::Hold;
  setVisible(true);
  layout();
  // Frame-0 SFX — must run here, never deferred to update().
  playAlertSound(severity);
}

bool UIHUDAlert::coalesce(std::string_view keyPrefix, std::string text,
                          HUDAlertSeverity severity, float duration) {
  if (m_phase == Phase::Inactive || keyPrefix.empty() ||
      !std::string_view(m_text).starts_with(keyPrefix)) {
    return false;
  }
  m_text = std::move(text);
  m_severity = severity;
  const float total = duration > 0.0f ? duration : kDefaultDuration;
  m_holdSec = std::max(0.05f, total - kFadeOutSec);
  m_timer = 0.0f;
  m_alpha = 1.0f;
  m_phase = Phase::Hold;
  setVisible(true);
  layout();
  // Coalesce: visual refresh only — no SFX replay on rapid counter updates.
  return true;
}

void UIHUDAlert::clear() {
  m_phase = Phase::Inactive;
  m_timer = 0.0f;
  m_alpha = 0.0f;
  m_text.clear();
  if (m_audio && m_lastAudioPriority >= 0) {
    m_audio->stopHudAlert();
    m_lastAudioPriority = -1;
  }
}

bool UIHUDAlert::clearIfPrefix(std::string_view keyPrefix) {
  if (m_phase == Phase::Inactive || keyPrefix.empty() ||
      !std::string_view(m_text).starts_with(keyPrefix)) {
    return false;
  }
  clear();
  return true;
}

void UIHUDAlert::layout() {
  if (m_screenW <= 0.0f || m_text.empty()) {
    return;
  }
  // Approximate width; refine in draw with VectorBatch metrics.
  const float approxChar = m_textScale * 0.62f * m_letterSpacing;
  const float contentW =
      std::min(m_screenW * 0.72f,
               std::max(180.0f, static_cast<float>(m_text.size()) * approxChar));
  m_w = contentW + m_paddingX * 2.0f;
  m_h = m_textScale + m_paddingY * 2.0f + 4.0f;
  m_x = (m_screenW - m_w) * 0.5f;
  m_y = kTopY;
}

void UIHUDAlert::update(Input & /*input*/, float dt) { update(dt); }

void UIHUDAlert::update(float dt) {
  if (m_phase == Phase::Inactive) {
    return;
  }
  const float t = std::max(0.0f, dt);
  m_timer += t;
  switch (m_phase) {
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
      m_phase = Phase::Inactive;
      m_alpha = 0.0f;
      m_text.clear();
      m_lastAudioPriority = -1;
    }
    break;
  case Phase::Inactive:
    break;
  }
}

void UIHUDAlert::draw(VectorBatch &batch) {
  if (m_phase == Phase::Inactive || m_text.empty() || m_alpha <= 0.0f ||
      m_screenW <= 0.0f) {
    return;
  }

  const float textW =
      batch.getTextWidth(m_text, m_textScale, m_letterSpacing);
  m_w = textW + m_paddingX * 2.0f;
  m_h = m_textScale + m_paddingY * 2.0f + 4.0f;
  m_x = (m_screenW - m_w) * 0.5f;
  m_y = kTopY;

  const float a = m_alpha;
  const float C = std::min(kChamferPx, std::min(m_w, m_h) * 0.25f);
  const float x0 = m_x;
  const float y0 = m_y;
  const float x1 = m_x + m_w;
  const float y1 = m_y + m_h;

  const float pulse =
      (m_severity == HUDAlertSeverity::Critical)
          ? (0.75f + 0.25f * std::sin(m_timer * 14.0f))
          : (m_severity == HUDAlertSeverity::Warning)
                ? (0.85f + 0.15f * std::sin(m_timer * 10.0f))
                : 1.0f;

  std::vector<Vector2> outline;
  outline.reserve(6);
  outline.emplace_back(x0 + C, y0);
  outline.emplace_back(x1, y0);
  outline.emplace_back(x1, y1 - C);
  outline.emplace_back(x1 - C, y1);
  outline.emplace_back(x0, y1);
  outline.emplace_back(x0, y0 + C);

  batch.fillPolygon(outline, scaleAlpha(kPanelFill, a));

  const Color border = scaleAlpha(borderColorFor(m_severity), a * pulse);
  batch.drawPolyline(outline, kBorderThickness, border, true);

  const Color bracket = scaleAlpha(Color(255, 230, 200, 255), a * pulse);
  const float inset = std::max(4.0f, m_paddingY * 0.45f + C * 0.15f);
  const float b = kBracketSize;
  batch.drawLine(Vector2(x0 + inset, y0 + inset),
                 Vector2(x0 + inset + b, y0 + inset), kBracketThickness, bracket);
  batch.drawLine(Vector2(x0 + inset, y0 + inset),
                 Vector2(x0 + inset, y0 + inset + b), kBracketThickness, bracket);
  batch.drawLine(Vector2(x1 - inset - b, y0 + inset),
                 Vector2(x1 - inset, y0 + inset), kBracketThickness, bracket);
  batch.drawLine(Vector2(x1 - inset, y0 + inset),
                 Vector2(x1 - inset, y0 + inset + b), kBracketThickness, bracket);
  batch.drawLine(Vector2(x0 + inset, y1 - inset - b),
                 Vector2(x0 + inset, y1 - inset), kBracketThickness, bracket);
  batch.drawLine(Vector2(x0 + inset, y1 - inset),
                 Vector2(x0 + inset + b, y1 - inset), kBracketThickness, bracket);
  batch.drawLine(Vector2(x1 - inset, y1 - inset - b),
                 Vector2(x1 - inset, y1 - inset), kBracketThickness, bracket);
  batch.drawLine(Vector2(x1 - inset - b, y1 - inset),
                 Vector2(x1 - inset, y1 - inset), kBracketThickness, bracket);

  const Color tc = scaleAlpha(textColorFor(m_severity), a);
  const float textX = x0 + (m_w - textW) * 0.5f;
  const float textY = y0 + (m_h - m_textScale) * 0.5f;
  batch.drawVectorText(m_text, Vector2(textX, textY), m_textScale, tc,
                       m_letterSpacing, true);
}

} // namespace thengine::ui
