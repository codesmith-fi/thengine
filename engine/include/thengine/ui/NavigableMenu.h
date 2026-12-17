#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/ui/UIComponent.h"

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace thengine {
class Input;
class VectorBatch;
} // namespace thengine

namespace thengine::ui {

/**
 * Optional detail pane content for the selected row when chrome is
 * TwoColumnDialog. Empty fields are skipped while drawing.
 */
struct MenuItemDetail {
  /** e.g. "BOUNTY HUNT" — drawn as "TYPE: …". */
  std::string type;
  std::string description;
  /** e.g. "0 / 3 m2" — drawn as "OBJECTIVE: …". */
  std::string objective;
  /** e.g. "622 CR" — drawn as "REWARD: …" with gold emphasis. */
  std::string reward;
  /** e.g. "[ENTER / A] ACCEPT CONTRACT" or "[ACCEPTED]". */
  std::string actionLabel;

  [[nodiscard]] bool empty() const noexcept {
    return type.empty() && description.empty() && objective.empty() &&
           reward.empty() && actionLabel.empty();
  }
};

/**
 * Extra text cell drawn at a fixed pixel X within a list row.
 * X is relative to the list content text origin (row left + text pad), so
 * every row that shares the same column.x aligns on screen regardless of
 * label length. Optional caret is drawn one glyph left of column.x — it must
 * not be baked into `text` or the menu-level selector prefix.
 */
struct MenuItemColumn {
  std::string text;
  float x = 0.0f;
  bool showCaret = false;
};

/** One row in a NavigableMenu. */
struct MenuItem {
  std::string label;
  int id = 0;
  bool enabled = true;
  /**
   * Optional status under the title in two-column list rows
   * (e.g. "[AVAILABLE]", "[ACTIVE]"). Ignored in ListOnly chrome.
   */
  std::string status;
  /** When non-empty, selected row fills the right-hand briefing panel. */
  MenuItemDetail detail;
  /**
   * When non-empty, `label` is drawn at the left and each column at its
   * absolute `x`. Skips whole-line auto-scale so column X stays stable.
   */
  std::vector<MenuItemColumn> columns;

  MenuItem() = default;
  MenuItem(std::string label_, int id_, bool enabled_ = true,
           std::string status_ = {})
      : label(std::move(label_)), id(id_), enabled(enabled_),
        status(std::move(status_)) {}
};

/** Visual shell around the navigable list. */
enum class NavigableMenuChrome {
  /** Rows only at component position (Settings / pause host-drawn panels). */
  None,
  /** Chamfered frame + opaque fill + header + list + footer. */
  Dialog,
  /** Dialog with left mission list + right detail pane for selection. */
  TwoColumnDialog,
};

/**
 * Keyboard / gamepad / mouse navigable list (Voidroid-style), drawn with
 * VectorBatch vector glyphs — not SpriteFont.
 *
 * Vertical (moves selection; scrollOffset follows so the row stays visible):
 *   UP:    DPad up / Left-stick up / Key Up / W
 *   DOWN:  DPad down / Left-stick down / Key Down / S
 *
 * Horizontal (edge flags for host option-cycling via consumeLeft/Right —
 * e.g. Settings display mode / volume; does not change selectedIndex):
 *   LEFT:  DPad left / Left-stick X / Right-stick X / Key Left / A
 *   RIGHT: DPad right / Left-stick X / Right-stick X / Key Right / D
 *
 * Activate selected row:
 *   CONFIRM: Gamepad A / Enter / Space / LMB on row
 *   CANCEL:  Gamepad B / Esc
 *
 * Mouse: hover updates selection only when the cursor moves (so keyboard /
 * gamepad are not fought by a parked mouse); blip only when index changes.
 * Wheel over the list: if the list is windowed (more items than max visible),
 * it scrolls the window without changing selection; if all rows fit, wheel
 * moves the selection up/down. Scrollbar thumb/track drag scrolls when windowed.
 *
 * Digital edges use justPressed. Analog sticks use an extra deadzone plus a
 * repeat cooldown so held tilt does not race through items.
 *
 * When maxVisibleItems > 0 and the list is longer, only a window of rows is
 * drawn; scrollOffset tracks the first visible index. Keyboard/gamepad
 * selection changes keep the highlight in view. Scrollbar + ▲/▼ chevrons
 * appear when scrollable.
 *
 * Chrome modes Dialog / TwoColumnDialog draw a toast-style chamfered frame with
 * near-opaque fill, header, optional detail pane, and footer around the list.
 * None (default) preserves host-drawn panel behavior (e.g. Settings / pause).
 *
 * Call `draw(VectorBatch&)` inside an active VectorBatch begin/end. Selected
 * rows use neon glow; others render dimmer.
 */
class NavigableMenu : public UIComponent {
public:
  using SoundCallback = std::function<void()>;

  NavigableMenu();
  ~NavigableMenu() override;

  void clearItems();
  void setItems(std::vector<MenuItem> items);
  void addItem(MenuItem item);

  void setItemEnabled(int index, bool enabled);
  void setItemLabel(int index, std::string label);
  void setItemStatus(int index, std::string status);
  void setItemDetail(int index, MenuItemDetail detail);

  [[nodiscard]] int itemCount() const noexcept;
  [[nodiscard]] const MenuItem &item(int index) const;
  [[nodiscard]] const std::vector<MenuItem> &items() const noexcept;

  [[nodiscard]] int selectedIndex() const noexcept;
  /** Clamps into range; prefers an enabled row when possible. */
  void setSelectedIndex(int index);
  [[nodiscard]] int selectedId() const noexcept;

  /** Wrap move by delta (±1 typical). Skips disabled rows when any are enabled. */
  void moveSelection(int delta);

  void update(Input &input, float dt) override;

  using UIComponent::draw;

  /**
   * Draw labels with VectorBatch::drawVectorText. Layout uses component
   * position as the first-row origin (top-left of row 0, or center-x when
   * centerAligned) when chrome is None. With Dialog / TwoColumnDialog, position
   * is the frame top-left and width comes from dialogWidth().
   * Must be called between VectorBatch::begin/end.
   * Caches per-row hit rects in screen space for the next update().
   */
  void draw(VectorBatch &batch) const;

  /** Edge flags — each returns true at most once per press. */
  [[nodiscard]] bool consumeConfirm() noexcept;
  [[nodiscard]] bool consumeCancel() noexcept;
  [[nodiscard]] bool consumeLeft() noexcept;
  [[nodiscard]] bool consumeRight() noexcept;
  /** True once after selection index changes (nav, hover, or setSelectedIndex). */
  [[nodiscard]] bool consumeSelectionChanged() noexcept;

  void setStickDeadzone(float deadzone) noexcept;
  [[nodiscard]] float stickDeadzone() const noexcept;
  void setStickCooldown(float seconds) noexcept;
  [[nodiscard]] float stickCooldown() const noexcept;
  void setGamepadIndex(int index) noexcept;

  void setNavigateSound(SoundCallback cb);
  void setConfirmSound(SoundCallback cb);
  void setCancelSound(SoundCallback cb);

  /** Vertical pitch between row baselines (default 34). */
  void setItemHeight(float height) noexcept;
  [[nodiscard]] float itemHeight() const noexcept;

  void setTextScale(float scale) noexcept;
  [[nodiscard]] float textScale() const noexcept;
  void setLetterSpacing(float spacing) noexcept;
  [[nodiscard]] float letterSpacing() const noexcept;
  void setCenterAligned(bool center) noexcept;
  /** Prefix selected row with "> " (default true). */
  void setShowSelectorPrefix(bool show) noexcept;
  /** Semi-transparent cyan selection bar behind the selected list row. */
  void setShowSelectionBar(bool show) noexcept;
  [[nodiscard]] bool showSelectionBar() const noexcept;

  void setSelectedColor(Color color) noexcept;
  void setDimColor(Color color) noexcept;
  void setDisabledColor(Color color) noexcept;
  void setAccentColor(Color color) noexcept;
  void setRewardColor(Color color) noexcept;
  void setBorderColor(Color color) noexcept;
  /** Optional blink phase (radians-ish seconds) pulses selected alpha/glow. */
  void setBlinkPhase(float phase) noexcept;

  /**
   * Cap visible rows (0 = show all). When itemCount exceeds this, the list
   * scrolls and draws scrollbar / chevron chrome.
   */
  void setMaxVisibleItems(int count) noexcept;
  [[nodiscard]] int maxVisibleItems() const noexcept;

  [[nodiscard]] int scrollOffset() const noexcept;
  void setScrollOffset(int offset) noexcept;
  /** Clamp scroll so selectedIndex stays inside the visible window. */
  void ensureSelectionVisible() noexcept;

  /** Rows currently shown (min(itemCount, maxVisible) or itemCount if uncapped). */
  [[nodiscard]] int visibleCount() const noexcept;
  [[nodiscard]] bool isScrollable() const noexcept;

  /**
   * Vertical space owned by the list: optional ▲ band + visible rows +
   * optional ▼ band. Use when sizing a surrounding panel.
   */
  [[nodiscard]] float layoutHeight() const noexcept;

  /**
   * Content / hit-strip width in screen px. When > 0, row hit-tests and the
   * scrollbar use this width (centered on m_x if centerAligned). Callers
   * typically set this to the computed panel inner width before draw().
   */
  void setLayoutWidth(float width) noexcept;
  [[nodiscard]] float layoutWidth() const noexcept;

  void setChrome(NavigableMenuChrome chrome) noexcept;
  [[nodiscard]] NavigableMenuChrome chrome() const noexcept;

  /** Header line inside Dialog / TwoColumnDialog frames. */
  void setHeaderText(std::string text);
  [[nodiscard]] const std::string &headerText() const noexcept;

  /**
   * Footer help text. Empty string uses the default
   * "[ARROWS/STICK] NAVIGATE   [A/ENTER] SELECT   [B/ESC] BACK".
   * Explicit newlines are honored. Long single-line footers wrap at control
   * groups (3+ spaces) so hints stay inside Dialog / TwoColumnDialog width.
   */
  void setFooterText(std::string text);
  [[nodiscard]] const std::string &footerText() const noexcept;

  /** Outer frame width for Dialog / TwoColumnDialog (default 720). */
  void setDialogWidth(float width) noexcept;
  [[nodiscard]] float dialogWidth() const noexcept;

  void setListColumnWidth(float width) noexcept;
  [[nodiscard]] float listColumnWidth() const noexcept;

  void setDetailColumnWidth(float width) noexcept;
  [[nodiscard]] float detailColumnWidth() const noexcept;

  /**
   * Full Dialog / TwoColumnDialog frame height for the current items / header /
   * footer (footer band grows when hints wrap to multiple lines).
   * TwoColumnDialog uses list height plus a fixed reserved detail area
   * (not selected-item text length). Returns layoutHeight() when chrome is None.
   */
  [[nodiscard]] float dialogHeight() const noexcept;

  /**
   * Center a Dialog / TwoColumnDialog frame on screen and set component bounds.
   * No-op when chrome is None.
   */
  void layoutCenteredOnScreen(float screenW, float screenH) noexcept;

  /** Same advance rules as VectorBatch::getTextWidth (no batch required). */
  [[nodiscard]] static float measureTextWidth(std::string_view text, float scale,
                                              float letterSpacing = 1.35f) noexcept;

  /**
   * Longest item label width, always measured with an optional "> " prefix so
   * selection does not change preferred panel width.
   */
  [[nodiscard]] float measureMaxItemWidth() const noexcept;

  /**
   * panelWidth = min(maxLineWidth + paddingX*2, screenWidth * clampFrac).
   * Pass the longest of title / subtitle / items / hints as maxLineWidth.
   */
  [[nodiscard]] static float clampPanelWidth(float maxLineWidth, float paddingX,
                                             float screenWidth,
                                             float clampFrac = 0.85f) noexcept;

  /** Word-wrap using NavigableMenu / VectorBatch advance rules. */
  [[nodiscard]] static std::vector<std::string>
  wrapText(std::string_view text, float maxWidth, float scale,
           float letterSpacing = 1.35f);

private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;
};

} // namespace thengine::ui
