#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/ui/UIComponent.h"

#include <string>
#include <string_view>

namespace thengine {
class Input;
class VectorBatch;
} // namespace thengine

namespace thengine::ui {

/**
 * Reusable vector UI progress bar component supporting horizontal/vertical
 * orientations, discrete segmented pips or continuous fill, retro CAD brackets,
 * configurable labels, and optional smooth animation.
 */
class UIProgressBar : public UIComponent {
public:
  enum class Orientation {
    Horizontal,
    Vertical
  };

  enum class BarStyle {
    Segmented,  ///< Discrete pips / segments ("[||||||||||||||||]")
    Continuous  ///< Solid continuous filled bar
  };

  enum class FrameStyle {
    None,      ///< No frame
    Box,       ///< Full thin rectangular border
    Brackets   ///< Retro sci-fi terminal brackets '[' and ']'
  };

  enum class LabelLayout {
    None,         ///< No text rendered (bar only)
    Inline,       ///< Title, Bar, and Value in a single row
    Above,        ///< Title (left) and Value (right) placed above the bar
    Stacked,      ///< Title line 1, Value line 2, Bar line 3
    BarWithValue  ///< Title line 1, Bar + Value line 2 (e.g. "[|||||] 100%")
  };

  enum class ValueDisplay {
    None,         ///< No value string
    Percentage,   ///< E.g. "100%"
    CurrentMax,   ///< E.g. "250 / 250"
    CurrentOnly,  ///< E.g. "250"
    Custom        ///< Displays custom string set by setCustomValueText()
  };

  UIProgressBar();
  explicit UIProgressBar(std::string title, float current = 1.0f, float max = 1.0f);
  UIProgressBar(float x, float y, float w, float h, std::string title = "");
  ~UIProgressBar() override = default;

  // -- Progress & Value setters/getters --
  void setProgress(float fraction) noexcept;
  void setValue(float current, float max, float min = 0.0f) noexcept;

  [[nodiscard]] float progress() const noexcept { return m_progress; }
  [[nodiscard]] float visualProgress() const noexcept { return m_visualProgress; }
  [[nodiscard]] float current() const noexcept { return m_current; }
  [[nodiscard]] float max() const noexcept { return m_max; }
  [[nodiscard]] float min() const noexcept { return m_min; }

  // -- Layout and Orientation --
  void setOrientation(Orientation orientation) noexcept { m_orientation = orientation; }
  [[nodiscard]] Orientation orientation() const noexcept { return m_orientation; }

  void setInverted(bool inverted) noexcept { m_inverted = inverted; }
  [[nodiscard]] bool isInverted() const noexcept { return m_inverted; }

  void setShowBar(bool show) noexcept { m_showBar = show; }
  [[nodiscard]] bool showBar() const noexcept { return m_showBar; }

  void setBarStyle(BarStyle style) noexcept { m_barStyle = style; }
  [[nodiscard]] BarStyle barStyle() const noexcept { return m_barStyle; }

  void setFrameStyle(FrameStyle style) noexcept { m_frameStyle = style; }
  [[nodiscard]] FrameStyle frameStyle() const noexcept { return m_frameStyle; }

  void setLabelLayout(LabelLayout layout) noexcept { m_labelLayout = layout; }
  [[nodiscard]] LabelLayout labelLayout() const noexcept { return m_labelLayout; }

  void setValueDisplay(ValueDisplay display) noexcept { m_valueDisplay = display; }
  [[nodiscard]] ValueDisplay valueDisplay() const noexcept { return m_valueDisplay; }

  // -- Geometry & styling --
  void setSegmentCount(int count) noexcept;
  [[nodiscard]] int segmentCount() const noexcept { return m_segmentCount; }

  void setSegmentGap(float gap) noexcept { m_segmentGap = gap; }
  [[nodiscard]] float segmentGap() const noexcept { return m_segmentGap; }

  void setBarThickness(float thickness) noexcept { m_barThickness = thickness; }
  [[nodiscard]] float barThickness() const noexcept { return m_barThickness; }

  void setFrameThickness(float thickness) noexcept { m_frameThickness = thickness; }
  [[nodiscard]] float frameThickness() const noexcept { return m_frameThickness; }

  void setFramePadding(float padding) noexcept { m_framePadding = padding; }
  [[nodiscard]] float framePadding() const noexcept { return m_framePadding; }

  // -- Text & Formatting --
  void setTitle(std::string title) { m_title = std::move(title); }
  [[nodiscard]] const std::string &title() const noexcept { return m_title; }

  void setCustomValueText(std::string text) {
    m_customValueText = std::move(text);
    m_valueDisplay = ValueDisplay::Custom;
  }
  [[nodiscard]] const std::string &customValueText() const noexcept { return m_customValueText; }

  void setUnit(std::string unit) { m_unit = std::move(unit); }
  [[nodiscard]] const std::string &unit() const noexcept { return m_unit; }

  void setDecimalPlaces(int places) noexcept { m_decimals = places; }
  [[nodiscard]] int decimalPlaces() const noexcept { return m_decimals; }

  void setTitleScale(float scale) noexcept { m_titleScale = scale; }
  [[nodiscard]] float titleScale() const noexcept { return m_titleScale; }

  void setValueScale(float scale) noexcept { m_valueScale = scale; }
  [[nodiscard]] float valueScale() const noexcept { return m_valueScale; }

  void setFixedValueWidth(float width) noexcept { m_fixedValueWidth = width; }
  [[nodiscard]] float fixedValueWidth() const noexcept { return m_fixedValueWidth; }

  void setLetterSpacing(float spacing) noexcept { m_letterSpacing = spacing; }
  [[nodiscard]] float letterSpacing() const noexcept { return m_letterSpacing; }

  void setGlow(bool glow) noexcept { m_glow = glow; }
  [[nodiscard]] bool glow() const noexcept { return m_glow; }

  // -- Colors --
  void setFillColor(Color c) noexcept { m_fillColor = c; }
  [[nodiscard]] Color fillColor() const noexcept { return m_fillColor; }

  void setTrackColor(Color c) noexcept { m_trackColor = c; }
  [[nodiscard]] Color trackColor() const noexcept { return m_trackColor; }

  void setFrameColor(Color c) noexcept { m_frameColor = c; }
  [[nodiscard]] Color frameColor() const noexcept { return m_frameColor; }

  void setTitleColor(Color c) noexcept { m_titleColor = c; }
  [[nodiscard]] Color titleColor() const noexcept { return m_titleColor; }

  void setValueColor(Color c) noexcept { m_valueColor = c; }
  [[nodiscard]] Color valueColor() const noexcept { return m_valueColor; }

  void setColors(Color fill, Color track, Color frame = Color(0, 180, 220, 200),
                 Color text = Color(255, 255, 255, 255)) noexcept;

  // -- Dynamic Health Shading & Alerts --
  void setAutoColorByProgress(bool enable) noexcept { m_autoColor = enable; }
  [[nodiscard]] bool autoColorByProgress() const noexcept { return m_autoColor; }

  void setBlinkWhenCritical(bool blink, float threshold = 0.20f) noexcept {
    m_blinkCritical = blink;
    m_criticalThreshold = threshold;
  }

  // -- Animation / Smooth lerp --
  void setSmooth(bool smooth, float speed = 8.0f) noexcept {
    m_smooth = smooth;
    m_smoothSpeed = speed;
  }
  [[nodiscard]] bool isSmooth() const noexcept { return m_smooth; }

  // -- Size query helpers --
  [[nodiscard]] float getPreferredHeight() const noexcept;

  // -- UIComponent interface --
  using UIComponent::update;
  using UIComponent::draw;
  void update(Input &input, float dt) override;
  void draw(VectorBatch &batch);

private:
  std::string formatValueText() const;
  Color resolveFillColor() const;

  void drawBarHorizontal(VectorBatch &batch, float x, float y, float w, float h);
  void drawBarVertical(VectorBatch &batch, float x, float y, float w, float h);

  // Values
  float m_current = 1.0f;
  float m_max = 1.0f;
  float m_min = 0.0f;
  float m_progress = 1.0f;
  float m_visualProgress = 1.0f;

  // Animation & Alerts
  bool m_smooth = false;
  float m_smoothSpeed = 8.0f;
  bool m_autoColor = false;
  bool m_blinkCritical = false;
  float m_criticalThreshold = 0.20f;
  float m_blinkTimer = 0.0f;

  // Geometry
  Orientation m_orientation = Orientation::Horizontal;
  BarStyle m_barStyle = BarStyle::Segmented;
  FrameStyle m_frameStyle = FrameStyle::Brackets;
  LabelLayout m_labelLayout = LabelLayout::BarWithValue;
  ValueDisplay m_valueDisplay = ValueDisplay::Percentage;

  bool m_inverted = false;
  bool m_showBar = true;
  int m_segmentCount = 16;
  float m_segmentGap = 2.0f;
  float m_barThickness = 7.0f;
  float m_frameThickness = 1.0f;
  float m_framePadding = 2.5f;

  // Text
  std::string m_title;
  std::string m_customValueText;
  std::string m_unit = "%";
  int m_decimals = 0;
  float m_titleScale = 9.0f;
  float m_valueScale = 8.5f;
  float m_fixedValueWidth = 0.0f;
  float m_letterSpacing = 1.30f;
  bool m_glow = false;

  // Colors
  Color m_fillColor{0, 220, 255, 255};
  Color m_trackColor{20, 45, 65, 140};
  Color m_frameColor{0, 180, 220, 200};
  Color m_titleColor{0, 220, 255, 255};
  Color m_valueColor{240, 250, 255, 255};
};

} // namespace thengine::ui
