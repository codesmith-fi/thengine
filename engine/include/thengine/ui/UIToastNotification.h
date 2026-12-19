#pragma once

#include "thengine/core/ActiveRenderObject.h"
#include "thengine/primitives/Color.h"
#include "thengine/ui/UIComponent.h"

#include <deque>
#include <string>
#include <string_view>
#include <vector>

namespace thengine {
class Input;
class Renderer;
class VectorBatch;
} // namespace thengine

namespace thengine::ui {

/** Sentinel for `holdDuration`: compute reading time from word count (see below). */
inline constexpr float DEFAULT_AUTO_DURATION = -1.0f;

/** Same formula as toast auto hold: clamp(1.2 + 0.35 * wordCount, 1.5, 8). */
[[nodiscard]] float computeAutoHoldDuration(std::string_view text) noexcept;

enum class ToastCategory : uint8_t {
  Auto = 0, ///< Legacy: infer tag & pulse from border/text colors.
  Info,
  Warning,
  Hazard,
  Reward,
  Success,
  Milestone,
};

struct ToastItem {
  std::string text;
  /** Default bright white (struct Color has no named constants). */
  Color textColor{255, 255, 255, 255};
  Color borderColor{0, 255, 255, 255};
  /** >0 = explicit seconds; ≤0 = use UIToastNotification auto reading time. */
  float holdDuration = DEFAULT_AUTO_DURATION;
  /** Explicit semantic category (Auto preserves legacy color-based inference). */
  ToastCategory category = ToastCategory::Auto;
  /** Optional custom header tag (empty = derive from category / legacy auto). */
  std::string headerTag;
};

enum class ToastState { INACTIVE, FADE_IN, HOLD, FADE_OUT };

enum class ToastAnchor { TopCenter, BottomCenter };

/**
 * Non-modal HUD strip: buffered toasts (fade in, hold, fade out, next in queue).
 * Unlike modal `NavigableMenu` UIs, this never owns focus or reads input—the
 * `Input&` in `update(Input&, float)` is ignored. Games tick lifetime from
 * their HUD layer update every frame (including while dialogs are open) and
 * draw via `draw(VectorBatch&)`; `render(Renderer*)` stays a no-op.
 *
 * Hold time:
 * - Omitted or `DEFAULT_AUTO_DURATION` (-1): clamp(1.2 + 0.35 * wordCount, 1.5, 8) seconds.
 * - Positive `holdDuration`: fixed hold in seconds (overrides auto).
 *
 * Priority toasts (`queuePriorityToast`): inserted at the **front** of the queue
 * without clearing waiting items. With `interruptCurrent == true`, a visible
 * toast is forced to `FADE_OUT` so the priority entry runs next; with `false`,
 * the current toast runs to completion, then priority plays before older queue
 * entries.
 *
 * Usage (project `Color` has no named statics; use braces or literals):
 * @code
 * // Auto from word count (~1.5 s for two words, ~4.5 s for ten words):
 * m_toast->queueToast("+1 SCRAP");
 * m_toast->queueToast("MINING CONTRACT COMPLETED. RETURN TO STATION TO CLAIM REWARD.");
 *
 * // Explicit 5 s hold:
 * m_toast->queueToast("WARNING: SYSTEM CRITICAL!", Color{255, 0, 0, 255},
 *                     Color{255, 0, 0, 255}, 5.0f);
 * @endcode
 */
class UIToastNotification : public UIComponent, public ActiveRenderObject {
public:
  UIToastNotification();

  void queueToast(std::string text,
                  Color textColor = Color{255, 255, 255, 255},
                  Color borderColor = Color{0, 255, 255, 255},
                  float holdDuration = DEFAULT_AUTO_DURATION);

  /** Additive overload supporting explicit ToastCategory and custom headerTag. */
  void queueToastEx(ToastItem item);

  /**
   * Jump ahead of queued toasts (prepends `m_queue`; does not clear it).
   * @param interruptCurrent If true and a toast is visible (FADE_IN/HOLD), begin
   *     FADE_OUT immediately so priority shows next; the interrupted toast is not
   *     re-queued. If false, wait until the current toast finishes, then this item
   *     runs before any older queued toasts.
   */
  void queuePriorityToast(std::string text,
                          Color textColor = Color{255, 0, 0, 255},
                          Color borderColor = Color{255, 0, 0, 255},
                          float holdDuration = 3.0f, bool interruptCurrent = true);

  /** Additive priority overload supporting explicit ToastCategory and headerTag. */
  void queuePriorityToastEx(ToastItem item, bool interruptCurrent = true);

  void clearQueue();
  void dismissCurrent();

  void setScreenSize(float width, float height) noexcept;
  void setAnchor(ToastAnchor anchor) noexcept { m_anchor = anchor; }
  [[nodiscard]] ToastAnchor anchor() const noexcept { return m_anchor; }

  /** Distance from top or bottom edge to the toast panel (anchor-dependent). */
  void setEdgeMargin(float margin) noexcept { m_edgeMargin = margin; }
  [[nodiscard]] float edgeMargin() const noexcept { return m_edgeMargin; }

  void setTextScale(float scale) noexcept { m_textScale = scale; }
  [[nodiscard]] float textScale() const noexcept { return m_textScale; }

  void setLetterSpacing(float spacing) noexcept { m_letterSpacing = spacing; }
  [[nodiscard]] float letterSpacing() const noexcept { return m_letterSpacing; }

  void setMaxContentWidth(float width) noexcept { m_maxContentWidth = width; }
  [[nodiscard]] float maxContentWidth() const noexcept {
    return m_maxContentWidth;
  }

  void setLineSpacing(float spacing) noexcept { m_lineSpacing = spacing; }
  [[nodiscard]] float lineSpacing() const noexcept { return m_lineSpacing; }

  /** Row height for wrapped lines (~vector baseline pitch; default from scale). */
  void setFontLineHeight(float height) noexcept { m_fontLineHeight = height; }
  [[nodiscard]] float fontLineHeight() const noexcept { return m_fontLineHeight; }

  /**
   * TopCenter only: vertical position of the panel top as a fraction of screen
   * height (default 0.15). BottomCenter continues to use edgeMargin from the
   * bottom edge.
   */
  void setTopAnchorYFraction(float fraction) noexcept {
    m_topAnchorYFraction = fraction;
  }
  [[nodiscard]] float topAnchorYFraction() const noexcept {
    return m_topAnchorYFraction;
  }

  [[nodiscard]] ToastState toastState() const noexcept { return m_state; }
  [[nodiscard]] bool hasActiveOrQueued() const noexcept;

  void update(Input &input, float dt) override;
  void update(float dt) override;

  /**
   * Toast lifetime must always advance while the host ticks this object.
   * Do not gate on UIComponent visible/enabled — otherwise a muted/hidden
   * strip can freeze a toast mid-HOLD and leave it stuck when shown again.
   */
  [[nodiscard]] bool shouldUpdate() const override { return true; }

  using UIComponent::draw;

  /** Between VectorBatch::begin/end. No-op when inactive, INACTIVE, or hidden. */
  void draw(VectorBatch &batch);

  /**
   * Toasts use VectorBatch in HudLayer, not Renderer immediate draws.
   * Keep for ActiveRenderObject completeness.
   */
  void render(Renderer *renderer) override;

private:
  void beginShowingIfIdle();
  void startNextToast();
  void layoutCurrentToast();
  void finishAndAdvance();
  void stepToast(float dt);
  static Color scaleColorAlpha(Color c, float factor) noexcept;
  /** Red-dominant border (critical / heat-style). */
  [[nodiscard]] static bool isWarningBorder(Color c) noexcept;
  [[nodiscard]] static const char *
  toastHeaderTag(std::string_view text, Color textColor,
                 Color borderColor) noexcept;

  /** Word-wrap using the same advance model as NavigableMenu / VectorBatch. */
  [[nodiscard]] std::vector<std::string> wrapText(std::string_view text,
                                                  float maxWidth) const;

  std::deque<ToastItem> m_queue;
  ToastItem m_current;
  ToastState m_state = ToastState::INACTIVE;

  float m_fadeInSec = 0.25f;
  float m_fadeOutSec = 0.4f;
  float m_stateTimer = 0.0f;
  float m_currentAlpha = 0.0f;
  /** Accumulated time (animation hooks / future use). */
  float m_animTime = 0.0f;

  float m_actualHoldDuration = 0.0f;

  float m_paddingX = 28.0f;
  float m_paddingY = 18.0f;

  /** Inner wrap width before side padding (long story transmissions). */
  float m_maxContentWidth = 580.0f;
  float m_lineSpacing = 5.0f;
  /** 0 = derive from textScale in layout (max(scale*1.45, 16); matches VectorBatch). */
  float m_fontLineHeight = 0.0f;
  std::vector<std::string> m_formattedLines;

  float m_screenW = 0.0f;
  float m_screenH = 0.0f;
  float m_edgeMargin = 72.0f;
  float m_topAnchorYFraction = 0.15f;
  ToastAnchor m_anchor = ToastAnchor::TopCenter;

  float m_textScale = 13.0f;
  float m_letterSpacing = 1.35f;
};

} // namespace thengine::ui
