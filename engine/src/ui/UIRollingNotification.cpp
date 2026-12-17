#include "thengine/ui/UIRollingNotification.h"

#include "thengine/Input.h"
#include "thengine/audio/AudioManager.h"
#include "thengine/graphics/VectorBatch.h"

#include <algorithm>
#include <cmath>
#include <format>

namespace thengine::ui {

namespace {

/** Soft dark navy fill; alpha applied per-row at draw time. */
constexpr Color kRowBackdropRgb(8, 12, 18, 255);

/** Vertical slot attenuation for maxRows==5 (index 0 = newest/bottom). */
constexpr float kSlotAlpha5[] = {1.00f, 0.75f, 0.52f, 0.30f, 0.12f};

} // namespace

UIRollingNotification::UIRollingNotification() {
  setBackgroundEnabled(false);
  setMaxRows(kDefaultMaxRows);
}

void UIRollingNotification::setPosition(float x, float y) {
  UIComponent::setPosition(x, y);
}

void UIRollingNotification::setMaxRows(int rows) {
  m_maxRows = std::max(1, rows);
  // +1 overflow slot for rows pushed beyond the visible stack.
  const int capacity = m_maxRows + 1;
  if (static_cast<int>(m_rows.size()) != capacity) {
    m_rows.assign(static_cast<size_t>(capacity), Row{});
  }
  if (m_activeCount > capacity) {
    m_activeCount = capacity;
  }
  for (int i = m_activeCount; i < capacity; ++i) {
    m_rows[static_cast<size_t>(i)] = Row{};
  }
}

void UIRollingNotification::setTextScale(float scale) noexcept {
  m_textScale = std::max(1.0f, scale);
}

void UIRollingNotification::setBackgroundAlpha(float alpha) noexcept {
  m_bgMaxAlpha = std::clamp(alpha, 0.0f, 1.0f);
}

void UIRollingNotification::setRowSpacing(float spacing) noexcept {
  m_rowSpacing = std::max(0.0f, spacing);
}

void UIRollingNotification::setLifetime(float seconds) noexcept {
  m_lifetime = std::max(0.2f, seconds);
}

void UIRollingNotification::setFadeDuration(float seconds) noexcept {
  m_fadeDuration = std::max(0.05f, seconds);
}

void UIRollingNotification::setVisibleHoldDuration(float seconds) noexcept {
  m_visibleHoldSec = std::max(0.0f, seconds);
}

void UIRollingNotification::setIdleFadeOutDuration(float seconds) noexcept {
  m_idleFadeOutSec = std::max(0.05f, seconds);
}

void UIRollingNotification::setPushFadeInDuration(float seconds) noexcept {
  m_pushFadeInSec = std::max(0.01f, seconds);
}

void UIRollingNotification::setMaxFeedWidth(float width) noexcept {
  m_maxFeedWidth = std::max(0.0f, width);
}

float UIRollingNotification::rowStep() const noexcept {
  // Match VectorBatch newline pitch (scale * 1.45) + gap.
  return m_textScale * 1.45f + m_rowSpacing + m_padY * 2.0f;
}

void UIRollingNotification::rebuildDisplayText(Row &row) {
  if (row.stackCount <= 1) {
    row.displayText = row.baseText;
  } else {
    row.displayText =
        std::format("{} x{}", row.baseText, row.stackCount);
  }
}

void UIRollingNotification::playSound(RollingNotificationSfx sound) {
  if (!m_audio) {
    return;
  }
  switch (sound) {
  case RollingNotificationSfx::TransferSuccess:
    m_audio->playTransferSuccess();
    break;
  case RollingNotificationSfx::Pop:
    m_audio->playPop(1.0f, 0.0f);
    break;
  case RollingNotificationSfx::TransferPulse:
  default:
    m_audio->playTransferPulse(0.0f);
    break;
  }
}

void UIRollingNotification::shiftRowsUp() {
  const int capacity = static_cast<int>(m_rows.size());
  if (capacity <= 0) {
    return;
  }
  // Move toward higher indices (older / higher on screen).
  for (int i = capacity - 1; i > 0; --i) {
    m_rows[static_cast<size_t>(i)] = std::move(m_rows[static_cast<size_t>(i - 1)]);
  }
  m_rows[0] = Row{};
  if (m_activeCount < capacity) {
    ++m_activeCount;
  }
  // Overflow slot (index == maxRows): force a short remaining life so it
  // fades out quickly once pushed past the visible stack.
  if (m_activeCount > m_maxRows) {
    Row &overflow = m_rows[static_cast<size_t>(m_maxRows)];
    if (overflow.active) {
      const float quick =
          std::min(overflow.life - overflow.age, m_fadeDuration * 0.85f);
      overflow.age = overflow.life - std::max(0.08f, quick);
    }
  }
}

void UIRollingNotification::bumpFeedVisible() {
  m_feedAlphaTarget = 1.0f;
  // Hold clock starts after fade-in completes (see updateFeedAlpha).
  m_visibleHoldRemaining = m_visibleHoldSec;
}

void UIRollingNotification::updateFeedAlpha(float dt) {
  if (dt <= 0.0f) {
    return;
  }

  // Fade in toward full visibility after a push.
  if (m_feedAlphaTarget >= 1.0f && m_feedAlpha < 0.999f) {
    const float step = dt / std::max(0.01f, m_pushFadeInSec);
    m_feedAlpha = std::min(1.0f, m_feedAlpha + step);
    if (m_feedAlpha >= 0.999f) {
      m_feedAlpha = 1.0f;
    }
    return;
  }

  if (m_feedAlphaTarget >= 1.0f && m_feedAlpha >= 0.999f) {
    m_feedAlpha = 1.0f;
    // Visible hold: stay at full alpha until timer expires, then idle fade.
    if (m_visibleHoldRemaining > 0.0f) {
      m_visibleHoldRemaining =
          std::max(0.0f, m_visibleHoldRemaining - dt);
      return;
    }
    m_feedAlphaTarget = 0.0f;
  }

  if (m_feedAlphaTarget <= 0.0f && m_feedAlpha > 0.0f) {
    const float step = dt / std::max(0.01f, m_idleFadeOutSec);
    m_feedAlpha = std::max(0.0f, m_feedAlpha - step);
  }
}

void UIRollingNotification::push(std::string_view text, Color color,
                                 std::optional<RollingNotificationSfx> sound,
                                 bool coalesceDuplicates) {
  if (text.empty()) {
    return;
  }
  if (m_rows.empty()) {
    setMaxRows(m_maxRows);
  }

  if (coalesceDuplicates && m_activeCount > 0) {
    Row &newest = m_rows[0];
    if (newest.active && newest.baseText == text &&
        newest.color.r == color.r && newest.color.g == color.g &&
        newest.color.b == color.b && newest.age <= kCoalesceWindowSec) {
      ++newest.stackCount;
      newest.age = 0.0f;
      newest.life = m_lifetime;
      rebuildDisplayText(newest);
      bumpFeedVisible();
      if (sound.has_value()) {
        playSound(*sound);
      }
      return;
    }
  }

  shiftRowsUp();
  Row &row = m_rows[0];
  row.baseText.assign(text.begin(), text.end());
  row.color = color;
  row.age = 0.0f;
  row.life = m_lifetime;
  row.stackCount = 1;
  row.active = true;
  // Enter slightly off the anchor, then lerp onto slot 0.
  row.visualSlot = -0.35f;
  rebuildDisplayText(row);
  bumpFeedVisible();

  if (sound.has_value()) {
    playSound(*sound);
  }
}

void UIRollingNotification::clear() {
  for (Row &row : m_rows) {
    row = Row{};
  }
  m_activeCount = 0;
  m_feedAlpha = 0.0f;
  m_feedAlphaTarget = 0.0f;
  m_visibleHoldRemaining = 0.0f;
}

Color UIRollingNotification::scaleAlpha(Color c, float a) noexcept {
  const float f = std::clamp(a, 0.0f, 1.0f);
  return Color(c.r, c.g, c.b,
               static_cast<uint8_t>(
                   std::clamp(static_cast<float>(c.a) * f, 0.0f, 255.0f)));
}

float UIRollingNotification::slotAttenuation(float visualSlot) const noexcept {
  if (visualSlot <= 0.0f) {
    return kSlotAlpha5[0];
  }
  const float maxIdx = static_cast<float>(std::max(1, m_maxRows) - 1);
  if (visualSlot >= maxIdx + 0.999f) {
    // Beyond visible stack — collapse toward 0.
    const float t = std::clamp(visualSlot - maxIdx, 0.0f, 1.0f);
    return kSlotAlpha5[4] * (1.0f - t);
  }

  // Interpolate across the 5-step curve remapped to [0, maxRows-1].
  const float tNorm = std::clamp(visualSlot / maxIdx, 0.0f, 1.0f);
  const float curvePos = tNorm * 4.0f;
  const int i0 = static_cast<int>(curvePos);
  const int i1 = std::min(4, i0 + 1);
  const float frac = curvePos - static_cast<float>(i0);
  return kSlotAlpha5[i0] + (kSlotAlpha5[i1] - kSlotAlpha5[i0]) * frac;
}

void UIRollingNotification::update(Input & /*input*/, float dt) {
  update(dt);
}

void UIRollingNotification::update(float dt) {
  if (dt > 0.0f && m_activeCount > 0) {
    const float step = rowStep();
    (void)step;
    int write = 0;
    for (int i = 0; i < m_activeCount; ++i) {
      Row &row = m_rows[static_cast<size_t>(i)];
      if (!row.active) {
        continue;
      }
      row.age += dt;
      const float targetSlot = static_cast<float>(i);
      const float lerpT = 1.0f - std::exp(-m_scrollLerp * dt);
      row.visualSlot += (targetSlot - row.visualSlot) * lerpT;

      if (row.age >= row.life) {
        row = Row{};
        continue;
      }
      if (write != i) {
        m_rows[static_cast<size_t>(write)] = std::move(row);
        m_rows[static_cast<size_t>(i)] = Row{};
      }
      ++write;
    }
    m_activeCount = write;
  }

  updateFeedAlpha(dt);
}

void UIRollingNotification::draw(VectorBatch &batch) {
  if (!isVisible() || m_activeCount <= 0 || m_feedAlpha <= 0.01f) {
    return;
  }

  const float step = rowStep();
  const float lineH = m_textScale * 1.45f;
  const float feedA = std::clamp(m_feedAlpha, 0.0f, 1.0f);

  for (int i = 0; i < m_activeCount; ++i) {
    const Row &row = m_rows[static_cast<size_t>(i)];
    if (!row.active || row.displayText.empty()) {
      continue;
    }

    const float remaining = row.life - row.age;
    float lifeFade = 1.0f;
    if (remaining < m_fadeDuration) {
      lifeFade = std::clamp(remaining / m_fadeDuration, 0.0f, 1.0f);
    }
    // Soft entrance while visualSlot climbs from below 0.
    float enterFade = 1.0f;
    if (row.visualSlot < 0.0f) {
      enterFade = std::clamp(1.0f + row.visualSlot / 0.35f, 0.0f, 1.0f);
    }

    const float slotAlpha = slotAttenuation(row.visualSlot);
    const float rowAlpha = slotAlpha * lifeFade * enterFade * feedA;
    if (rowAlpha <= 0.01f) {
      continue;
    }

    float textW =
        batch.getTextWidth(row.displayText, m_textScale, m_letterSpacing);
    if (m_maxFeedWidth > 0.0f) {
      textW = std::min(textW, m_maxFeedWidth);
    }
    float textX = m_x;
    if (m_align == RollingNotificationAlign::Center) {
      textX = m_x - textW * 0.5f;
    } else if (m_align == RollingNotificationAlign::Right) {
      textX = m_x - textW;
    }
    // Newest (slot 0) at m_y; stack direction chooses older-row travel.
    const float textY =
        (m_stack == RollingNotificationStack::NewestAtTop)
            ? (m_y + row.visualSlot * step)
            : (m_y - row.visualSlot * step);

    const float bgA = m_bgMaxAlpha * rowAlpha;
    if (bgA > 0.01f) {
      const Color bg = scaleAlpha(kRowBackdropRgb, bgA);
      batch.fillRect(Vector2(textX - m_padX, textY - m_padY),
                     Vector2(textX + textW + m_padX, textY + lineH + m_padY),
                     bg);
    }

    const Color textCol = scaleAlpha(row.color, rowAlpha);
    // Single-pass vector text — no glow multi-pass on feed lines.
    batch.drawVectorText(row.displayText, Vector2(textX, textY), m_textScale,
                         textCol, m_letterSpacing, false);
  }
}

} // namespace thengine::ui
