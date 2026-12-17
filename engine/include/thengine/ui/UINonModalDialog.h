#pragma once

#include "thengine/Input.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/ui/UIComponent.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace thengine {
class VectorBatch;
} // namespace thengine

namespace thengine::ui {

/** Screen placement for non-modal dialog panels. */
enum class DialogAnchor {
  TopLeft,
  Center,
  /** Use setCustomOffset() as the panel top-left. */
  Custom,
};

/**
 * One content row inside a UINonModalDialog. Headers use accent color when
 * drawn; body rows use `color` (or the dialog default text color).
 *
 * When `value` is non-empty, label (`text`) and value are drawn as two columns
 * sharing a dialog-wide value X (label column width + gap). `indent` shifts
 * only the label; values stay on the shared column.
 */
struct DialogLine {
  std::string text;
  std::string value;
  Color color{180, 220, 240, 255};
  Color valueColor{210, 235, 245, 255};
  float scale = 12.0f;
  float indent = 0.0f;
  bool header = false;
  bool separator = false;
};

/**
 * Non-modal chamfered panel (toast / NavigableMenu Dialog chrome language).
 * Does not own focus or suspend the game loop — host polls update while flying.
 *
 * Default toggle: keyboard `I` and/or gamepad Back (Select/View). When open,
 * Esc and gamepad B dismiss (closeOnCancel). Hosts that also bind Esc to pause
 * should ignore pause on the frame the dialog self-dismisses.
 */
class UINonModalDialog : public UIComponent {
public:
  inline static const Color kDefaultBorderColor{0, 220, 255, 255};
  inline static const Color kDefaultAccentColor{210, 248, 255, 255};
  inline static const Color kAlertBorderColor{255, 70, 70, 255};
  inline static const Color kDefaultFooterColor{110, 140, 160, 200};

  explicit UINonModalDialog(
      Vector2 minSize = Vector2(420.0f, 280.0f),
      Color borderColor = kDefaultBorderColor,
      Color backgroundColor = UIComponent::kDefaultBackgroundColor);

  void setBorderColor(const Color &color) noexcept { m_borderColor = color; }
  void setBackgroundColor(Color color) noexcept override {
    UIComponent::setBackgroundColor(color);
  }
  void setAccentColor(const Color &color) noexcept { m_accentColor = color; }
  [[nodiscard]] Color borderColor() const noexcept { return m_borderColor; }
  [[nodiscard]] Color accentColor() const noexcept { return m_accentColor; }

  void setMinSize(Vector2 size) noexcept { m_minSize = size; }
  [[nodiscard]] Vector2 minSize() const noexcept { return m_minSize; }
  [[nodiscard]] Vector2 actualSize() const noexcept { return m_actualSize; }

  void setPadding(float padding) noexcept { m_padding = padding; }
  [[nodiscard]] float padding() const noexcept { return m_padding; }

  void setLineSpacing(float spacing) noexcept { m_lineSpacing = spacing; }
  [[nodiscard]] float lineSpacing() const noexcept { return m_lineSpacing; }

  void setLetterSpacing(float spacing) noexcept { m_letterSpacing = spacing; }
  [[nodiscard]] float letterSpacing() const noexcept { return m_letterSpacing; }

  /**
   * Gap between the widest label and the shared value column. Label column
   * width is measured from two-column rows unless overridden.
   */
  void setLabelColumnGap(float gap) noexcept { m_labelColumnGap = gap; }
  [[nodiscard]] float labelColumnGap() const noexcept {
    return m_labelColumnGap;
  }
  void setLabelColumnWidth(std::optional<float> width) noexcept {
    m_labelColumnWidthOverride = width;
  }
  [[nodiscard]] float labelColumnWidth() const noexcept {
    return m_labelColumnWidth;
  }

  void setScreenSize(float width, float height) noexcept;
  [[nodiscard]] float screenWidth() const noexcept { return m_screenW; }
  [[nodiscard]] float screenHeight() const noexcept { return m_screenH; }

  void setAnchor(DialogAnchor anchor) noexcept { m_anchor = anchor; }
  [[nodiscard]] DialogAnchor anchor() const noexcept { return m_anchor; }
  void setCustomOffset(Vector2 offset) noexcept { m_customOffset = offset; }
  [[nodiscard]] Vector2 customOffset() const noexcept { return m_customOffset; }
  /** Inset from screen edges for TopLeft / Center placement. */
  void setEdgeMargin(float margin) noexcept { m_edgeMargin = margin; }
  [[nodiscard]] float edgeMargin() const noexcept { return m_edgeMargin; }

  void setOpen(bool open) noexcept;
  void open() noexcept { setOpen(true); }
  void close() noexcept { setOpen(false); }
  void toggle() noexcept { setOpen(!m_isOpen); }
  [[nodiscard]] bool isOpen() const noexcept { return m_isOpen; }

  /**
   * When true, toggle key / gamepad Select toggle open.
   * Host should clear this while modal menus steal input.
   */
  void setToggleEnabled(bool enabled) noexcept { m_toggleEnabled = enabled; }
  [[nodiscard]] bool toggleEnabled() const noexcept { return m_toggleEnabled; }

  /** Keyboard toggle (default `I`). Pass Key::Unknown to disable keyboard. */
  void setToggleKey(Key key) noexcept { m_toggleKey = key; }
  [[nodiscard]] Key toggleKey() const noexcept { return m_toggleKey; }

  /**
   * Gamepad Select/View toggle (default Back). nullopt disables pad toggle.
   */
  void setToggleGamepadButton(std::optional<GamepadButton> button) noexcept {
    m_togglePadButton = button;
  }
  [[nodiscard]] std::optional<GamepadButton> toggleGamepadButton() const noexcept {
    return m_togglePadButton;
  }

  /**
   * When open, Esc and gamepad B close the dialog (default true). Does not
   * open — only dismisses.
   */
  void setCloseOnCancel(bool enabled) noexcept { m_closeOnCancel = enabled; }
  [[nodiscard]] bool closeOnCancel() const noexcept { return m_closeOnCancel; }

  void clearLines();
  void addLine(DialogLine line);
  void addLine(std::string text, Color color = Color(180, 220, 240, 255),
               float scale = 12.0f);
  void addStat(std::string label, std::string value,
               Color labelColor = Color(180, 220, 240, 255),
               Color valueColor = Color(210, 235, 245, 255),
               float scale = 12.0f, float indent = 0.0f);
  void addHeader(std::string text, float scale = 11.0f);
  void addBlank(float scale = 8.0f);
  void addSeparator(float scale = 6.0f);
  [[nodiscard]] const std::vector<DialogLine> &lines() const noexcept {
    return m_lines;
  }

  /**
   * Persistent footer hint below a horizontal rule. Survives clearLines().
   * Empty footer skips the rule and reserved band.
   */
  void setFooter(std::string text, float scale = 9.0f,
                 Color color = kDefaultFooterColor);
  void clearFooter() noexcept;
  [[nodiscard]] const std::string &footerText() const noexcept {
    return m_footerText;
  }
  [[nodiscard]] float footerBlockHeight() const noexcept;

  /**
   * Measure content from lines, clamp to minSize, apply anchor position.
   * Call after rebuilding content (or when screen/anchor changes).
   */
  void recalculateLayout();

  void update(Input &input, float dt) override;
  using UIComponent::update;
  using UIComponent::draw;

  /** Between VectorBatch::begin/end. No-op when closed or hidden. */
  void draw(VectorBatch &batch);

protected:
  /** Host may override to rebuild lines each frame before layout/draw. */
  virtual void refreshContent() {}

  /**
   * Chamfered panel fill (toast / Dialog chrome). Uses UIComponent
   * `backgroundColor()`; skips when background disabled.
   */
  void drawBackground(VectorBatch &batch) override;

  /**
   * Optional post-chrome content. Default draws m_lines. Subclasses that fully
   * own drawing can clear lines and override this instead.
   */
  virtual void drawContent(VectorBatch &batch, float contentLeft,
                           float contentTop);

  [[nodiscard]] static Color scaleColorAlpha(Color c, float factor) noexcept;

  Color m_borderColor = kDefaultBorderColor;
  Color m_accentColor = kDefaultAccentColor;

  Vector2 m_minSize{420.0f, 280.0f};
  Vector2 m_actualSize{420.0f, 280.0f};
  float m_padding = 28.0f;
  bool m_isOpen = false;

private:
  void pollToggleInput();
  void pollDismissInput();
  void applyAnchorPosition();
  void drawChrome(VectorBatch &batch);
  void drawFooter(VectorBatch &batch, float contentLeft, float contentRight,
                  float contentBottom);
  /** Line advance including optional extra gap after section headers. */
  [[nodiscard]] float lineStepAfter(size_t index) const noexcept;

  std::vector<DialogLine> m_lines;
  float m_lineSpacing = 4.0f;
  float m_letterSpacing = 1.35f;
  float m_labelColumnGap = 18.0f;
  float m_labelColumnWidth = 0.0f;
  std::optional<float> m_labelColumnWidthOverride;
  float m_screenW = 0.0f;
  float m_screenH = 0.0f;
  DialogAnchor m_anchor = DialogAnchor::Center;
  Vector2 m_customOffset{0.0f, 0.0f};
  float m_edgeMargin = 48.0f;
  bool m_toggleEnabled = true;
  Key m_toggleKey = Key::I;
  std::optional<GamepadButton> m_togglePadButton = GamepadButton::Back;
  bool m_closeOnCancel = true;
  std::string m_footerText;
  float m_footerScale = 9.0f;
  Color m_footerColor = kDefaultFooterColor;
};

} // namespace thengine::ui
