#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/ui/UIComponent.h"
#include "thengine/view/Camera2D.h"

#include <string>
#include <string_view>
#include <vector>

namespace thengine {
class VectorBatch;
} // namespace thengine

namespace thengine::ui {

/**
 * Tactical CAD Floating Vector Callout.
 *
 * Anchored to a 2D world position or screen coordinates, drawing an angled
 * leader line (with anchor dot and elbow), horizontal shelf line, and CAD-framed
 * text box with primary (action / label) and secondary (detail / name) vector text.
 *
 * Supports distance-based smooth fade-in/fade-out, dynamic auto-expansion for long
 * strings, edge auto-flipping, and sci-fi theme color presets (Cyan, Amber, Red, Green).
 *
 * Common usage scenarios:
 * - Docking prompt: "[F] / [A]  DOCK FACILITY" // "RIGEL-39 ORBITAL RELAY"
 * - Salvage / Debris: "[E] SCAN DEBRIS // CARGO DETECTED"
 * - Target Lock: "PIRATE CORVETTE // SHIELDS: 40% // BOUNTY ACTIVE"
 * - Navigation: "[J] ALIGN WARP // TRANSIT TO VEGA-9"
 * - Distress Beacon: "[COMM] DISTRESS SIGNAL // FREIGHTER OLYMPUS"
 */
class UIFloatingCallout : public UIComponent {
public:
  enum class Theme {
    Cyan,   ///< Tactical CAD / docking cyan theme (default)
    Amber,  ///< Salvage / cargo / caution amber theme
    Red,    ///< Hostile / combat / target lock red theme
    Green,  ///< Friendly / allied / transit green theme
    Custom  ///< User-defined color scheme
  };

  enum class ArmDirection {
    TopRight,
    TopLeft,
    BottomRight,
    BottomLeft
  };

  UIFloatingCallout();
  explicit UIFloatingCallout(std::string title, std::string subtitle = "");
  ~UIFloatingCallout() override = default;

  UIFloatingCallout(const UIFloatingCallout &) = delete;
  UIFloatingCallout &operator=(const UIFloatingCallout &) = delete;
  UIFloatingCallout(UIFloatingCallout &&) = default;
  UIFloatingCallout &operator=(UIFloatingCallout &&) = default;

  // --- Content & Text ---
  /**
   * Zero-Allocation title setter for hot paths (nameplates). Copies into a
   * pre-reserved buffer; safe for per-frame updates with short C strings.
   */
  void setTitleCStr(const char *title) noexcept;
  void setSubtitleCStr(const char *subtitle) noexcept;

  void setTitle(std::string title);
  [[nodiscard]] const std::string &title() const noexcept { return m_title; }

  void setSubtitle(std::string subtitle);
  [[nodiscard]] const std::string &subtitle() const noexcept { return m_subtitle; }

  /**
   * Multi-line body under the title (joined with '\n'). Empty clears the
   * subtitle. VectorBatch already wraps newlines in width/draw.
   */
  void setBodyLines(std::vector<std::string> lines);
  [[nodiscard]] std::vector<std::string> bodyLines() const;

  void setSubtitleAlpha(float a) noexcept { m_subtitleAlpha = std::clamp(a, 0.0f, 1.0f); }
  [[nodiscard]] float subtitleAlpha() const noexcept { return m_subtitleAlpha; }

  void setText(std::string title, std::string subtitle = "") {
    m_title = std::move(title);
    m_subtitle = std::move(subtitle);
  }

  void setText(std::string title, std::vector<std::string> bodyLines) {
    m_title = std::move(title);
    setBodyLines(std::move(bodyLines));
  }

  /**
   * Parse a combined string (e.g. "[E] SCAN DEBRIS // CARGO DETECTED") into
   * title (before delimiter) and subtitle (after delimiter).
   */
  void setTextWithDelimiter(std::string_view combined,
                            std::string_view delimiter = " // ");

  // --- World Anchoring ---
  void setAnchorWorldPos(const Vector2 &pos) noexcept { m_worldAnchor = pos; }
  [[nodiscard]] Vector2 anchorWorldPos() const noexcept { return m_worldAnchor; }

  void setAnchorRadius(float radius) noexcept { m_anchorRadius = radius; }
  [[nodiscard]] float anchorRadius() const noexcept { return m_anchorRadius; }

  void setPerimeterRadius(float radius) noexcept { m_perimeterRadius = std::max(0.0f, radius); }
  [[nodiscard]] float perimeterRadius() const noexcept { return m_perimeterRadius; }

  void setDrawAnchorDot(bool draw) noexcept { m_drawAnchorDot = draw; }
  [[nodiscard]] bool drawAnchorDot() const noexcept { return m_drawAnchorDot; }

  // --- Geometry & Layout ---
  void setArmLength(float length) noexcept { m_armLength = length; }
  [[nodiscard]] float armLength() const noexcept { return m_armLength; }

  void setArmDirection(ArmDirection dir) noexcept { m_armDirection = dir; }
  [[nodiscard]] ArmDirection armDirection() const noexcept { return m_armDirection; }

  void setShelfExtension(float ext) noexcept { m_shelfExtension = ext; }
  [[nodiscard]] float shelfExtension() const noexcept { return m_shelfExtension; }

  void setBoxSize(float width, float height) noexcept {
    m_boxWidth = width;
    m_boxHeight = height;
    m_dualRowHeight = height;
  }
  [[nodiscard]] float boxWidth() const noexcept { return m_boxWidth; }
  [[nodiscard]] float boxHeight() const noexcept { return m_boxHeight; }

  void setSingleRowHeight(float h) noexcept { m_singleRowHeight = h; }
  [[nodiscard]] float singleRowHeight() const noexcept { return m_singleRowHeight; }

  void setDualRowHeight(float h) noexcept { m_dualRowHeight = h; }
  [[nodiscard]] float dualRowHeight() const noexcept { return m_dualRowHeight; }

  void setAutoWidth(bool autoWidth) noexcept { m_autoWidth = autoWidth; }
  [[nodiscard]] bool autoWidth() const noexcept { return m_autoWidth; }

  void setAutoFlip(bool autoFlip) noexcept { m_autoFlip = autoFlip; }
  [[nodiscard]] bool autoFlip() const noexcept { return m_autoFlip; }

  void setLineThickness(float thickness) noexcept { m_lineThickness = thickness; }
  [[nodiscard]] float lineThickness() const noexcept { return m_lineThickness; }

  void setTitleScale(float scale) noexcept { m_titleScale = scale; }
  [[nodiscard]] float titleScale() const noexcept { return m_titleScale; }

  void setSubtitleScale(float scale) noexcept { m_subtitleScale = scale; }
  [[nodiscard]] float subtitleScale() const noexcept { return m_subtitleScale; }

  void setLetterSpacing(float spacing) noexcept { m_letterSpacing = spacing; }
  [[nodiscard]] float letterSpacing() const noexcept { return m_letterSpacing; }

  void setGlow(bool glow) noexcept { m_glow = glow; }
  [[nodiscard]] bool glow() const noexcept { return m_glow; }

  using UIComponent::drawBackground;
  void setDrawBackground(bool draw) noexcept { m_drawBackground = draw; }
  [[nodiscard]] bool drawBackground() const noexcept { return m_drawBackground; }

  // --- Distance & Alpha Fading ---
  /**
   * Set alpha via distance. Uses a smoothstep proximity curve so the callout
   * eases in/out instead of popping opaque at the range boundary.
   * If playerDistance >= maxRange, alpha is 0. Default multiplier 2.0 keeps
   * near-field callouts (dock prompts) fully readable inside ~half range —
   * pass 1.0 for a full-range soft fade (nameplates).
   */
  void setDistanceFade(float playerDistance, float maxRange,
                       float multiplier = 2.0f) noexcept;

  /**
   * Pure distance→alpha mapping (no heap). Smoothstep ease; 0 beyond maxRange.
   * Same curve as setDistanceFade.
   */
  [[nodiscard]] static float distanceAlpha(float playerDistance, float maxRange,
                                           float multiplier = 2.0f) noexcept;

  /**
   * Screen-space cull used by draw() — true when the projected anchor is near
   * enough to the viewport to warrant drawing.
   */
  [[nodiscard]] static bool isScreenAnchorVisible(const Vector2 &originScreen,
                                                  float screenW, float screenH,
                                                  float margin = 300.0f) noexcept;

  /**
   * Sets displayed alpha immediately (and syncs the smooth target).
   * Used by UIAnchoredCallout open/close — remains instant so tutorials
   * and overlays do not lag.
   */
  void setAlpha(float alpha) noexcept;

  /**
   * Target alpha for optional temporal smoothing (see setAlphaSmoothRate).
   * Does not change displayed alpha until update() when rate > 0.
   */
  void setAlphaTarget(float alpha) noexcept;

  [[nodiscard]] float alpha() const noexcept { return m_alpha; }
  [[nodiscard]] float alphaTarget() const noexcept { return m_alphaTarget; }

  /**
   * Exponential smooth toward alphaTarget in update(). 0 = snap (default,
   * preserves instant body-callout behaviour). Nameplates enable
   * a modest rate so distance changes ease instead of hard-stepping.
   */
  void setAlphaSmoothRate(float ratePerSec) noexcept;
  [[nodiscard]] float alphaSmoothRate() const noexcept { return m_alphaSmoothRate; }

  [[nodiscard]] bool isVisible() const override {
    return UIComponent::isVisible() && m_alpha > 0.001f;
  }

  /** Compact single-line nameplate preset (remote pilots, target tags). */
  void applyNameplateStyle() noexcept;

  // --- Theming & Styling ---
  void setTheme(Theme theme) noexcept;
  void setThemeCyan() noexcept { setTheme(Theme::Cyan); }
  void setThemeAmber() noexcept { setTheme(Theme::Amber); }
  void setThemeRed() noexcept { setTheme(Theme::Red); }
  void setThemeGreen() noexcept { setTheme(Theme::Green); }

  void setColors(Color line, Color accent, Color subtitle, Color bg) noexcept;

  void setLineColor(Color c) noexcept { m_baseLineColor = c; m_theme = Theme::Custom; }
  [[nodiscard]] Color lineColor() const noexcept { return m_baseLineColor; }

  void setAccentColor(Color c) noexcept { m_baseAccentColor = c; m_theme = Theme::Custom; }
  [[nodiscard]] Color accentColor() const noexcept { return m_baseAccentColor; }

  void setSubtitleColor(Color c) noexcept { m_baseSubtitleColor = c; m_theme = Theme::Custom; }
  [[nodiscard]] Color subtitleColor() const noexcept { return m_baseSubtitleColor; }

  void setBackgroundColor(Color c) noexcept override {
    m_baseBackgroundColor = c;
    UIComponent::setBackgroundColor(c);
  }

  // --- Animation & Rendering ---
  void update(Input &input, float dt) override;
  void update(float dt);

  /**
   * Render into an active VectorBatch using a world-space Camera2D projection.
   */
  void draw(VectorBatch &batch, const Camera2D &camera, float screenW,
            float screenH);

  /**
   * Render into an active VectorBatch using an explicit screen origin anchor.
   */
  void draw(VectorBatch &batch, const Vector2 &screenOrigin,
            float screenW = 0.0f, float screenH = 0.0f);

  void draw() override {}

private:
  Vector2 m_worldAnchor{0.0f, 0.0f};
  std::string m_title;
  std::string m_subtitle;

  Theme m_theme = Theme::Cyan;
  ArmDirection m_armDirection = ArmDirection::TopRight;

  float m_armLength = 40.0f;
  float m_shelfExtension = 18.0f;
  float m_boxWidth = 140.0f;
  float m_boxHeight = 28.0f;
  float m_singleRowHeight = 28.0f;
  float m_dualRowHeight = 48.0f;
  float m_anchorRadius = 3.5f;
  float m_perimeterRadius = 0.0f;
  float m_lineThickness = 1.3f;

  bool m_autoWidth = true;
  bool m_autoFlip = true;
  bool m_drawAnchorDot = true;
  bool m_drawBackground = true;
  bool m_glow = true;

  float m_titleScale = 10.0f;
  float m_subtitleScale = 8.5f;
  float m_letterSpacing = 1.25f;
  float m_alpha = 1.0f;
  float m_alphaTarget = 1.0f;
  float m_alphaSmoothRate = 0.0f; // 0 = instantaneous (safe default)
  float m_subtitleAlpha = 1.0f;
  float m_pulseTimer = 0.0f;

  Color m_baseLineColor{51, 230, 255, 217};
  Color m_baseAccentColor{76, 255, 255, 255};
  Color m_baseSubtitleColor{153, 204, 230, 178};
  Color m_baseBackgroundColor{6, 12, 20, 190};
};

// --- Standalone Helper Functions ---

/**
 * Free function for one-line tactical callout rendering.
 */
void renderFloatingCallout(VectorBatch &batch, const Camera2D &camera,
                           float screenW, float screenH,
                           const Vector2 &worldAnchor,
                           const std::string &title,
                           const std::string &subtitle,
                           float playerDistance, float maxRange,
                           UIFloatingCallout::Theme theme = UIFloatingCallout::Theme::Cyan);

/**
 * Zero-Allocation screen-anchored nameplate draw (3D→2D projected origins).
 * Reuses `callout` storage; applies soft full-range distance fade (multiplier
 * 1.0) + nameplate style. Call callout.update(dt) each frame when using
 * alpha smoothing so fade-in/out eases across frames.
 */
void drawAnchoredNameplate(VectorBatch &batch, UIFloatingCallout &callout,
                           const Vector2 &screenOrigin, float screenW,
                           float screenH, const char *name, float playerDistance,
                           float maxRange,
                           UIFloatingCallout::Theme theme =
                               UIFloatingCallout::Theme::Green);

/**
 * Reference implementation helper for floating docking prompt callout.
 */
void renderFloatingDockPrompt(VectorBatch &batch, const Camera2D &camera,
                              float screenW, float screenH,
                              const Vector2 &stationWorldPos,
                              const std::string &stationName,
                              float playerDistance, float maxDockRange);

} // namespace thengine::ui
