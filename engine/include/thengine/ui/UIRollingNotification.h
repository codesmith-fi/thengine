#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/ui/UIComponent.h"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace thengine {
class Input;
class VectorBatch;
namespace audio {
class AudioManager;
}
} // namespace thengine

namespace thengine::ui {

/**
 * Optional SFX for rolling feed pushes (adapted SoundId).
 * Maps to AudioManager procedural tones when audio is bound.
 */
enum class RollingNotificationSfx : uint8_t {
  TransferPulse = 0,
  TransferSuccess,
  Pop,
};

enum class RollingNotificationAlign : uint8_t {
  Left = 0,
  Center,
  Right,
};

/** Vertical stack direction relative to setPosition() anchor. */
enum class RollingNotificationStack : uint8_t {
  /** Newest at anchor; older rows move upward (negative Y). */
  NewestAtBottom = 0,
  /** Newest at anchor; older rows move downward (positive Y) — top-center feeds. */
  NewestAtTop,
};

/**
 * Frameless multi-row HUD feed with progressive fade away from the newest row.
 * Pure View — no CombatLayer / simulation deps.
 *
 * Overall feed alpha: on push, fades in quickly to full visibility, holds ~5s,
 * then fades out slowly unless another push resets the cycle. Per-row backdrop
 * uses backgroundAlpha (default 0.25) × feedAlpha × rowAlpha.
 *
 * Row storage is pre-allocated in setMaxRows(); update/draw avoid vector churn.
 * Text draws single-pass (glow=false).
 */
class UIRollingNotification : public UIComponent {
public:
  static constexpr int kDefaultMaxRows = 5;
  static constexpr float kDefaultLifetime = 4.0f;
  static constexpr float kDefaultFadeDuration = 0.55f;
  static constexpr float kDefaultBgMaxAlpha = 0.25f;
  static constexpr float kDefaultTextScale = 9.0f;
  static constexpr float kDefaultRowSpacing = 3.0f;
  static constexpr float kCoalesceWindowSec = 1.5f;
  /** Full-visibility hold after push fade-in before idle fade-out. */
  static constexpr float kDefaultVisibleHoldSec = 5.0f;
  /** Slow whole-feed fade to transparent after the hold expires. */
  static constexpr float kDefaultIdleFadeOutSec = 2.0f;
  /** Fast whole-feed fade-in when a message is pushed. */
  static constexpr float kDefaultPushFadeInSec = 0.22f;

  UIRollingNotification();

  /** Bind AudioManager for optional push() SFX; null = silent. */
  void setAudio(audio::AudioManager *audio) noexcept { m_audio = audio; }
  [[nodiscard]] audio::AudioManager *audio() const noexcept { return m_audio; }

  /**
   * Anchor for the newest row (slot 0). Alignment decides whether this is
   * the left edge, center, or right edge of that row's text.
   */
  void setPosition(float x, float y);
  void setPosition(const Vector2 &pos) { setPosition(pos.x, pos.y); }

  void setMaxRows(int rows);
  [[nodiscard]] int maxRows() const noexcept { return m_maxRows; }

  void setTextScale(float scale) noexcept;
  [[nodiscard]] float textScale() const noexcept { return m_textScale; }

  void setLetterSpacing(float spacing) noexcept { m_letterSpacing = spacing; }
  [[nodiscard]] float letterSpacing() const noexcept { return m_letterSpacing; }

  /** Max per-row backdrop alpha (multiplied by rowAlpha × feedAlpha). Default 0.25. */
  void setBackgroundAlpha(float alpha) noexcept;
  [[nodiscard]] float backgroundAlpha() const noexcept { return m_bgMaxAlpha; }

  void setRowSpacing(float spacing) noexcept;
  [[nodiscard]] float rowSpacing() const noexcept { return m_rowSpacing; }

  void setLifetime(float seconds) noexcept;
  [[nodiscard]] float lifetime() const noexcept { return m_lifetime; }

  void setFadeDuration(float seconds) noexcept;
  [[nodiscard]] float fadeDuration() const noexcept { return m_fadeDuration; }

  /**
   * Seconds at full visibility after push fade-in completes, before idle
   * fade-out. Another push during hold or fade resets this timer.
   */
  void setVisibleHoldDuration(float seconds) noexcept;
  [[nodiscard]] float visibleHoldDuration() const noexcept {
    return m_visibleHoldSec;
  }

  /** Seconds for whole-feed fade-out after the visible hold expires. */
  void setIdleFadeOutDuration(float seconds) noexcept;
  [[nodiscard]] float idleFadeOutDuration() const noexcept {
    return m_idleFadeOutSec;
  }

  /** Seconds for whole-feed fade-in when a message is pushed. */
  void setPushFadeInDuration(float seconds) noexcept;
  [[nodiscard]] float pushFadeInDuration() const noexcept {
    return m_pushFadeInSec;
  }

  /** Current overall feed visibility 0..1 (multiplies row / backdrop alpha). */
  [[nodiscard]] float feedAlpha() const noexcept { return m_feedAlpha; }

  void setAlign(RollingNotificationAlign align) noexcept { m_align = align; }
  [[nodiscard]] RollingNotificationAlign align() const noexcept {
    return m_align;
  }

  void setStack(RollingNotificationStack stack) noexcept { m_stack = stack; }
  [[nodiscard]] RollingNotificationStack stack() const noexcept {
    return m_stack;
  }

  /**
   * Effective feed column width (0 = unconstrained). Used as a soft layout
   * bound for centered top feeds (e.g. 0.65 * screenW); row backdrops stay
   * tight to text but are clamped to this width.
   */
  void setMaxFeedWidth(float width) noexcept;
  [[nodiscard]] float maxFeedWidth() const noexcept { return m_maxFeedWidth; }

  /** Vertical pitch between row slots (text line + spacing + pad). */
  [[nodiscard]] float rowStep() const noexcept;

  /**
   * Push a feed line. Optional SFX plays when audio is bound.
   * When coalesceDuplicates is true and the newest row matches base text+color
   * within kCoalesceWindowSec, stack as "<text> xN" and refresh its timer.
   * Triggers a fast whole-feed fade-in to full visibility.
   */
  void push(std::string_view text, Color color,
            std::optional<RollingNotificationSfx> sound = std::nullopt,
            bool coalesceDuplicates = true);

  void clear();

  [[nodiscard]] bool empty() const noexcept { return m_activeCount == 0; }
  [[nodiscard]] int activeCount() const noexcept { return m_activeCount; }

  void update(Input &input, float dt) override;
  /** Shadows UIComponent::update(float); call via UIRollingNotification& from HudLayer. */
  void update(float dt);
  [[nodiscard]] bool shouldUpdate() const override { return true; }

  using UIComponent::draw;
  void draw(VectorBatch &batch);

private:
  struct Row {
    std::string baseText;
    std::string displayText;
    Color color{255, 255, 255, 255};
    float age = 0.0f;
    float life = kDefaultLifetime;
    int stackCount = 1;
    bool active = false;
    /** Visual slot index; lerps toward logical index for push-up motion. */
    float visualSlot = 0.0f;
  };

  void playSound(RollingNotificationSfx sound);
  void rebuildDisplayText(Row &row);
  void shiftRowsUp();
  void bumpFeedVisible();
  void updateFeedAlpha(float dt);
  [[nodiscard]] float slotAttenuation(float visualSlot) const noexcept;
  [[nodiscard]] static Color scaleAlpha(Color c, float a) noexcept;

  audio::AudioManager *m_audio = nullptr;
  std::vector<Row> m_rows; // capacity = maxRows + 1 (overflow fade slot)
  int m_maxRows = kDefaultMaxRows;
  int m_activeCount = 0;

  float m_textScale = kDefaultTextScale;
  float m_letterSpacing = 1.30f;
  float m_bgMaxAlpha = kDefaultBgMaxAlpha;
  float m_rowSpacing = kDefaultRowSpacing;
  float m_lifetime = kDefaultLifetime;
  float m_fadeDuration = kDefaultFadeDuration;
  float m_maxFeedWidth = 0.0f;
  float m_padX = 6.0f;
  float m_padY = 3.0f;
  float m_scrollLerp = 14.0f;
  float m_visibleHoldSec = kDefaultVisibleHoldSec;
  float m_idleFadeOutSec = kDefaultIdleFadeOutSec;
  float m_pushFadeInSec = kDefaultPushFadeInSec;
  /** Overall feed visibility; push → 1 fast, hold, then idle → 0 slow. */
  float m_feedAlpha = 0.0f;
  float m_feedAlphaTarget = 0.0f;
  /** Remaining full-visibility hold after fade-in; >0 blocks idle fade-out. */
  float m_visibleHoldRemaining = 0.0f;
  RollingNotificationAlign m_align = RollingNotificationAlign::Left;
  RollingNotificationStack m_stack = RollingNotificationStack::NewestAtBottom;
};

} // namespace thengine::ui
