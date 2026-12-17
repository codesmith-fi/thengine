#include "thengine/ui/UIProgressBar.h"

#include "thengine/Input.h"
#include "thengine/graphics/VectorBatch.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace thengine::ui {

UIProgressBar::UIProgressBar() {
  setBackgroundEnabled(false);
}

UIProgressBar::UIProgressBar(std::string title, float current, float max)
    : m_title(std::move(title)) {
  setBackgroundEnabled(false);
  setValue(current, max);
}

UIProgressBar::UIProgressBar(float x, float y, float w, float h, std::string title)
    : UIComponent(x, y, w, h), m_title(std::move(title)) {
  setBackgroundEnabled(false);
}

void UIProgressBar::setProgress(float fraction) noexcept {
  m_progress = std::clamp(fraction, 0.0f, 1.0f);
  if (!m_smooth) {
    m_visualProgress = m_progress;
  }
  m_current = m_min + (m_max - m_min) * m_progress;
}

void UIProgressBar::setValue(float current, float max, float min) noexcept {
  m_current = current;
  m_max = max;
  m_min = min;
  const float range = m_max - m_min;
  m_progress = range > 0.0f ? std::clamp((m_current - m_min) / range, 0.0f, 1.0f) : 0.0f;
  if (!m_smooth) {
    m_visualProgress = m_progress;
  }
}

void UIProgressBar::setSegmentCount(int count) noexcept {
  m_segmentCount = std::max(1, count);
}

void UIProgressBar::setColors(Color fill, Color track, Color frame, Color text) noexcept {
  m_fillColor = fill;
  m_trackColor = track;
  m_frameColor = frame;
  m_titleColor = text;
  m_valueColor = text;
}

float UIProgressBar::getPreferredHeight() const noexcept {
  if (m_orientation == Orientation::Vertical) {
    return (m_h > 0.0f) ? m_h : 100.0f;
  }

  float h = 0.0f;
  switch (m_labelLayout) {
  case LabelLayout::None:
    return m_showBar ? m_barThickness : 0.0f;
  case LabelLayout::Inline:
    return std::max(m_showBar ? m_barThickness : 0.0f,
                    std::max(m_titleScale, m_valueScale));
  case LabelLayout::Above:
    h = std::max(m_title.empty() ? 0.0f : m_titleScale,
                 m_valueDisplay == ValueDisplay::None ? 0.0f : m_valueScale);
    if (m_showBar) {
      h += (h > 0.0f ? 4.0f : 0.0f) + m_barThickness;
    }
    return h;
  case LabelLayout::Stacked:
    if (!m_title.empty()) h += m_titleScale + 3.0f;
    if (m_valueDisplay != ValueDisplay::None) h += m_valueScale + 3.0f;
    if (m_showBar) h += m_barThickness;
    return h;
  case LabelLayout::BarWithValue:
  default:
    if (!m_title.empty()) h += m_titleScale + 4.0f;
    h += m_showBar ? m_barThickness : m_valueScale;
    return h;
  }
}

std::string UIProgressBar::formatValueText() const {
  switch (m_valueDisplay) {
  case ValueDisplay::None:
    return "";
  case ValueDisplay::Custom:
    return m_customValueText;
  case ValueDisplay::Percentage: {
    const float p = (m_smooth ? m_visualProgress : m_progress) * 100.0f;
    const std::string &u = m_unit.empty() ? "%" : m_unit;
    if (m_decimals <= 0) {
      return std::format("{:.0f}{}", std::round(p), u);
    } else {
      return std::format("{:.{}f}{}", p, m_decimals, u);
    }
  }
  case ValueDisplay::CurrentMax: {
    const std::string u = (!m_unit.empty() && m_unit != "%") ? (" " + m_unit) : "";
    if (m_decimals <= 0) {
      return std::format("{:.0f} / {:.0f}{}", std::round(m_current), std::round(m_max), u);
    } else {
      return std::format("{:.{}f} / {:.{}f}{}", m_current, m_decimals, m_max, m_decimals, u);
    }
  }
  case ValueDisplay::CurrentOnly: {
    const std::string u = (!m_unit.empty() && m_unit != "%") ? (" " + m_unit) : "";
    if (m_decimals <= 0) {
      return std::format("{:.0f}{}", std::round(m_current), u);
    } else {
      return std::format("{:.{}f}{}", m_current, m_decimals, u);
    }
  }
  }
  return "";
}

Color UIProgressBar::resolveFillColor() const {
  if (m_blinkCritical && m_progress <= m_criticalThreshold) {
    if (std::fmod(m_blinkTimer, 0.30f) < 0.15f) {
      return Color(255, 60, 60, 255);
    } else {
      return Color(160, 20, 20, 180);
    }
  }

  if (m_autoColor) {
    const float p = m_smooth ? m_visualProgress : m_progress;
    if (p > 0.60f) {
      return Color(0, 220, 255, 255);
    } else if (p > 0.25f) {
      return Color(245, 185, 45, 255);
    } else {
      return Color(255, 65, 65, 255);
    }
  }

  return m_fillColor;
}

void UIProgressBar::update(Input &/*input*/, float dt) {
  if (!shouldUpdate()) {
    return;
  }

  if (m_smooth) {
    const float diff = m_progress - m_visualProgress;
    if (std::abs(diff) < 0.0005f) {
      m_visualProgress = m_progress;
    } else {
      m_visualProgress += diff * std::min(1.0f, m_smoothSpeed * dt);
    }
  } else {
    m_visualProgress = m_progress;
  }

  if (m_blinkCritical && m_progress <= m_criticalThreshold) {
    m_blinkTimer += dt;
  } else {
    m_blinkTimer = 0.0f;
  }
}

void UIProgressBar::drawBarHorizontal(VectorBatch &batch, float barX, float barY, float barW, float barH) {
  if (barW <= 0.0f || barH <= 0.0f) {
    return;
  }

  // 1. Frame / Brackets
  if (m_frameStyle == FrameStyle::Box) {
    batch.drawRect(Vector2(barX, barY), Vector2(barX + barW, barY + barH),
                   m_frameThickness, m_frameColor);
  } else if (m_frameStyle == FrameStyle::Brackets) {
    const float bracketArm = std::clamp(barH * 0.45f, 2.0f, 5.0f);
    // Left bracket '['
    batch.drawLine(Vector2(barX + bracketArm, barY), Vector2(barX, barY),
                   m_frameThickness, m_frameColor);
    batch.drawLine(Vector2(barX, barY), Vector2(barX, barY + barH),
                   m_frameThickness, m_frameColor);
    batch.drawLine(Vector2(barX, barY + barH), Vector2(barX + bracketArm, barY + barH),
                   m_frameThickness, m_frameColor);

    // Right bracket ']'
    batch.drawLine(Vector2(barX + barW - bracketArm, barY), Vector2(barX + barW, barY),
                   m_frameThickness, m_frameColor);
    batch.drawLine(Vector2(barX + barW, barY), Vector2(barX + barW, barY + barH),
                   m_frameThickness, m_frameColor);
    batch.drawLine(Vector2(barX + barW - bracketArm, barY + barH), Vector2(barX + barW, barY + barH),
                   m_frameThickness, m_frameColor);
  }

  // 2. Inner content (pips / continuous)
  const float padX = (m_frameStyle == FrameStyle::None) ? 0.0f : m_framePadding;
  const float padY = (m_frameStyle == FrameStyle::None) ? 0.0f : 1.5f;
  const float innerX = barX + padX;
  const float innerY = barY + padY;
  const float innerW = barW - padX * 2.0f;
  const float innerH = barH - padY * 2.0f;

  if (innerW <= 0.0f || innerH <= 0.0f) {
    return;
  }

  const float frac = std::clamp(m_smooth ? m_visualProgress : m_progress, 0.0f, 1.0f);
  const Color effectiveFill = resolveFillColor();

  if (m_barStyle == BarStyle::Continuous) {
    if (m_trackColor.a > 0) {
      batch.fillRect(Vector2(innerX, innerY), Vector2(innerX + innerW, innerY + innerH), m_trackColor);
    }
    const float fillW = innerW * frac;
    if (fillW > 0.0f) {
      const float fillX = m_inverted ? (innerX + innerW - fillW) : innerX;
      batch.fillRect(Vector2(fillX, innerY), Vector2(fillX + fillW, innerY + innerH), effectiveFill);
    }
  } else {
    // Segmented pips
    const int N = m_segmentCount;
    const float totalGaps = static_cast<float>(N - 1) * m_segmentGap;
    const float segW = (innerW - totalGaps) / static_cast<float>(N);
    if (segW <= 0.5f) {
      if (m_trackColor.a > 0) {
        batch.fillRect(Vector2(innerX, innerY), Vector2(innerX + innerW, innerY + innerH), m_trackColor);
      }
      const float fillW = innerW * frac;
      if (fillW > 0.0f) {
        batch.fillRect(Vector2(innerX, innerY), Vector2(innerX + fillW, innerY + innerH), effectiveFill);
      }
      return;
    }

    const int activeSegs = std::clamp(static_cast<int>(std::round(frac * static_cast<float>(N))), 0, N);
    for (int i = 0; i < N; ++i) {
      const float segX = m_inverted
                             ? (innerX + static_cast<float>(N - 1 - i) * (segW + m_segmentGap))
                             : (innerX + static_cast<float>(i) * (segW + m_segmentGap));
      if (i < activeSegs) {
        batch.fillRect(Vector2(segX, innerY), Vector2(segX + segW, innerY + innerH), effectiveFill);
      } else if (m_trackColor.a > 0) {
        batch.fillRect(Vector2(segX, innerY), Vector2(segX + segW, innerY + innerH), m_trackColor);
      }
    }
  }
}

void UIProgressBar::drawBarVertical(VectorBatch &batch, float barX, float barY, float barW, float barH) {
  if (barW <= 0.0f || barH <= 0.0f) {
    return;
  }

  // 1. Frame / Brackets
  if (m_frameStyle == FrameStyle::Box) {
    batch.drawRect(Vector2(barX, barY), Vector2(barX + barW, barY + barH),
                   m_frameThickness, m_frameColor);
  } else if (m_frameStyle == FrameStyle::Brackets) {
    const float bracketArm = std::clamp(barW * 0.45f, 2.0f, 5.0f);
    // Top bracket cap
    batch.drawLine(Vector2(barX, barY + bracketArm), Vector2(barX, barY),
                   m_frameThickness, m_frameColor);
    batch.drawLine(Vector2(barX, barY), Vector2(barX + barW, barY),
                   m_frameThickness, m_frameColor);
    batch.drawLine(Vector2(barX + barW, barY), Vector2(barX + barW, barY + bracketArm),
                   m_frameThickness, m_frameColor);

    // Bottom bracket cap
    batch.drawLine(Vector2(barX, barY + barH - bracketArm), Vector2(barX, barY + barH),
                   m_frameThickness, m_frameColor);
    batch.drawLine(Vector2(barX, barY + barH), Vector2(barX + barW, barY + barH),
                   m_frameThickness, m_frameColor);
    batch.drawLine(Vector2(barX + barW, barY + barH - bracketArm), Vector2(barX + barW, barY + barH),
                   m_frameThickness, m_frameColor);
  }

  // 2. Inner content (pips / continuous)
  const float padX = (m_frameStyle == FrameStyle::None) ? 0.0f : 1.5f;
  const float padY = (m_frameStyle == FrameStyle::None) ? 0.0f : m_framePadding;
  const float innerX = barX + padX;
  const float innerY = barY + padY;
  const float innerW = barW - padX * 2.0f;
  const float innerH = barH - padY * 2.0f;

  if (innerW <= 0.0f || innerH <= 0.0f) {
    return;
  }

  const float frac = std::clamp(m_smooth ? m_visualProgress : m_progress, 0.0f, 1.0f);
  const Color effectiveFill = resolveFillColor();

  if (m_barStyle == BarStyle::Continuous) {
    if (m_trackColor.a > 0) {
      batch.fillRect(Vector2(innerX, innerY), Vector2(innerX + innerW, innerY + innerH), m_trackColor);
    }
    const float fillH = innerH * frac;
    if (fillH > 0.0f) {
      const float fillY = m_inverted ? innerY : (innerY + innerH - fillH);
      batch.fillRect(Vector2(innerX, fillY), Vector2(innerX + innerW, fillY + fillH), effectiveFill);
    }
  } else {
    // Vertical segmented pips (bottom-to-top default)
    const int N = m_segmentCount;
    const float totalGaps = static_cast<float>(N - 1) * m_segmentGap;
    const float segH = (innerH - totalGaps) / static_cast<float>(N);
    if (segH <= 0.5f) {
      if (m_trackColor.a > 0) {
        batch.fillRect(Vector2(innerX, innerY), Vector2(innerX + innerW, innerY + innerH), m_trackColor);
      }
      const float fillH = innerH * frac;
      if (fillH > 0.0f) {
        const float fillY = m_inverted ? innerY : (innerY + innerH - fillH);
        batch.fillRect(Vector2(innerX, fillY), Vector2(innerX + innerW, fillY + fillH), effectiveFill);
      }
      return;
    }

    const int activeSegs = std::clamp(static_cast<int>(std::round(frac * static_cast<float>(N))), 0, N);
    for (int i = 0; i < N; ++i) {
      const float segY = m_inverted
                             ? (innerY + static_cast<float>(i) * (segH + m_segmentGap))
                             : (innerY + innerH - static_cast<float>(i + 1) * segH -
                                static_cast<float>(i) * m_segmentGap);
      if (i < activeSegs) {
        batch.fillRect(Vector2(innerX, segY), Vector2(innerX + innerW, segY + segH), effectiveFill);
      } else if (m_trackColor.a > 0) {
        batch.fillRect(Vector2(innerX, segY), Vector2(innerX + innerW, segY + segH), m_trackColor);
      }
    }
  }
}

void UIProgressBar::draw(VectorBatch &batch) {
  if (!m_visible) {
    return;
  }

  drawBackground(batch);

  const std::string valStr = formatValueText();
  const float totalW = (m_w > 0.0f) ? m_w : 140.0f;
  const float totalH = (m_h > 0.0f) ? m_h : 100.0f;

  if (m_orientation == Orientation::Vertical) {
    float curY = m_y;
    if (!m_title.empty()) {
      batch.drawVectorText(m_title, Vector2(m_x, curY), m_titleScale, m_titleColor, m_letterSpacing, m_glow);
      curY += m_titleScale + 4.0f;
    }

    float barBottomLimit = m_y + totalH;
    float valH = 0.0f;
    if (!valStr.empty()) {
      valH = m_valueScale + 4.0f;
      barBottomLimit -= valH;
    }

    const float barW = (m_w > 0.0f) ? std::min(m_w, m_barThickness) : m_barThickness;
    const float barH = std::max(10.0f, barBottomLimit - curY);

    if (m_showBar) {
      drawBarVertical(batch, m_x, curY, barW, barH);
      curY += barH + 4.0f;
    }

    if (!valStr.empty()) {
      batch.drawVectorText(valStr, Vector2(m_x, curY), m_valueScale, m_valueColor, m_letterSpacing, m_glow);
    }
    return;
  }

  // Horizontal layout
  switch (m_labelLayout) {
  case LabelLayout::None: {
    if (m_showBar) {
      drawBarHorizontal(batch, m_x, m_y, totalW, m_barThickness);
    }
    break;
  }

  case LabelLayout::Inline: {
    float curX = m_x;
    if (!m_title.empty()) {
      batch.drawVectorText(m_title, Vector2(curX, m_y), m_titleScale, m_titleColor, m_letterSpacing, m_glow);
      curX += batch.getTextWidth(m_title, m_titleScale, m_letterSpacing) + 8.0f;
    }

    const float valW = valStr.empty() ? 0.0f : batch.getTextWidth(valStr, m_valueScale, m_letterSpacing);
    const float valGap = valStr.empty() ? 0.0f : 8.0f;
    const float barW = std::max(20.0f, (m_x + totalW) - curX - valW - valGap);

    if (m_showBar) {
      const float barY = m_y + (std::max(m_titleScale, m_valueScale) - m_barThickness) * 0.5f;
      drawBarHorizontal(batch, curX, barY, barW, m_barThickness);
      curX += barW + valGap;
    }

    if (!valStr.empty()) {
      batch.drawVectorText(valStr, Vector2(curX, m_y), m_valueScale, m_valueColor, m_letterSpacing, m_glow);
    }
    break;
  }

  case LabelLayout::Above: {
    if (!m_title.empty()) {
      batch.drawVectorText(m_title, Vector2(m_x, m_y), m_titleScale, m_titleColor, m_letterSpacing, m_glow);
    }
    if (!valStr.empty()) {
      const float valW = batch.getTextWidth(valStr, m_valueScale, m_letterSpacing);
      batch.drawVectorText(valStr, Vector2(m_x + totalW - valW, m_y), m_valueScale, m_valueColor, m_letterSpacing, m_glow);
    }
    if (m_showBar) {
      const float barY = m_y + std::max(m_titleScale, m_valueScale) + 4.0f;
      drawBarHorizontal(batch, m_x, barY, totalW, m_barThickness);
    }
    break;
  }

  case LabelLayout::Stacked: {
    float curY = m_y;
    if (!m_title.empty()) {
      batch.drawVectorText(m_title, Vector2(m_x, curY), m_titleScale, m_titleColor, m_letterSpacing, m_glow);
      curY += m_titleScale + 4.0f;
    }
    if (!valStr.empty()) {
      batch.drawVectorText(valStr, Vector2(m_x, curY), m_valueScale, m_valueColor, m_letterSpacing, m_glow);
      curY += m_valueScale + 4.0f;
    }
    if (m_showBar) {
      drawBarHorizontal(batch, m_x, curY, totalW, m_barThickness);
    }
    break;
  }

  case LabelLayout::BarWithValue:
  default: {
    float contentY = m_y;
    if (!m_title.empty()) {
      batch.drawVectorText(m_title, Vector2(m_x, contentY), m_titleScale, m_titleColor, m_letterSpacing, m_glow);
      contentY += m_titleScale + 4.0f;
    }

    if (!m_showBar) {
      if (!valStr.empty()) {
        batch.drawVectorText(valStr, Vector2(m_x, contentY), m_valueScale, m_valueColor, m_letterSpacing, m_glow);
      }
    } else {
      float barW = totalW;
      if (!valStr.empty()) {
        const float valW = batch.getTextWidth(valStr, m_valueScale, m_letterSpacing);
        constexpr float gap = 8.0f;
        const float reservedW = (m_fixedValueWidth > 0.0f) ? m_fixedValueWidth : valW;
        barW = std::max(20.0f, totalW - reservedW - gap);
        const float valX = (m_fixedValueWidth > 0.0f) ? (m_x + totalW - valW) : (m_x + barW + gap);
        const float valY = contentY + (m_barThickness - m_valueScale) * 0.5f;
        batch.drawVectorText(valStr, Vector2(valX, valY), m_valueScale, m_valueColor, m_letterSpacing, m_glow);
      }
      drawBarHorizontal(batch, m_x, contentY, barW, m_barThickness);
    }
    break;
  }
  }
}

} // namespace thengine::ui
