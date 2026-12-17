#pragma once

#include "thengine/primitives/Vector2.h"
#include "thengine/ui/UIComponent.h"
#include "thengine/ui/UIFloatingCallout.h"
#include "thengine/view/Camera2D.h"

#include <string>
#include <vector>

namespace thengine {
class Input;
class VectorBatch;
} // namespace thengine

namespace thengine::ui {

/**
 * Reusable world-anchored instructional callout (tutorial tips, teaching cues).
 *
 * Non-blocking overlay: draw-only; never owns modal focus or pauses simulation.
 * Thin lifecycle wrapper around UIFloatingCallout — leader line, CAD frame, and
 * title/subtitle text anchored to a world position (+ optional perimeter radius).
 *
 * Typical use: dock teaching, salvage scan prompts, objective markers.
 */
class UIAnchoredCallout : public UIComponent {
public:
  using Theme = UIFloatingCallout::Theme;
  using ArmDirection = UIFloatingCallout::ArmDirection;

  UIAnchoredCallout();
  explicit UIAnchoredCallout(std::string title, std::string subtitle = "");
  ~UIAnchoredCallout() override = default;

  UIAnchoredCallout(const UIAnchoredCallout &) = delete;
  UIAnchoredCallout &operator=(const UIAnchoredCallout &) = delete;
  UIAnchoredCallout(UIAnchoredCallout &&) = delete;
  UIAnchoredCallout &operator=(UIAnchoredCallout &&) = delete;

  /** Show the callout (still non-blocking). */
  void open() noexcept;
  /** Hide the callout. */
  void close() noexcept;
  void setOpen(bool open) noexcept;
  [[nodiscard]] bool isOpen() const noexcept { return m_open; }

  [[nodiscard]] bool isVisible() const override {
    return UIComponent::isVisible() && m_open && m_callout.isVisible();
  }

  void setText(std::string title, std::string subtitle = "");
  void setText(std::string title, std::vector<std::string> bodyLines);
  void setTitle(std::string title);
  void setSubtitle(std::string subtitle);
  /** Multi-line body under the title (joined with '\n' into subtitle). */
  void setBodyLines(std::vector<std::string> lines);
  [[nodiscard]] const std::string &title() const noexcept;
  [[nodiscard]] const std::string &subtitle() const noexcept;
  [[nodiscard]] std::vector<std::string> bodyLines() const;

  /** World-space anchor (entity center) and on-screen perimeter offset. */
  void setAnchor(const Vector2 &worldPos, float perimeterRadius = 0.0f) noexcept;
  void setAnchorWorldPos(const Vector2 &pos) noexcept;
  void setPerimeterRadius(float radius) noexcept;
  [[nodiscard]] Vector2 anchorWorldPos() const noexcept;
  [[nodiscard]] float perimeterRadius() const noexcept;

  void setTheme(Theme theme) noexcept;
  void setThemeCyan() noexcept { setTheme(Theme::Cyan); }
  void setThemeAmber() noexcept { setTheme(Theme::Amber); }
  void setThemeGreen() noexcept { setTheme(Theme::Green); }

  void setArmDirection(ArmDirection dir) noexcept;
  void setAlpha(float alpha) noexcept;
  [[nodiscard]] float alpha() const noexcept;

  /** Direct access when a host needs floating-callout knobs. */
  [[nodiscard]] UIFloatingCallout &callout() noexcept { return m_callout; }
  [[nodiscard]] const UIFloatingCallout &callout() const noexcept {
    return m_callout;
  }

  void update(Input &input, float dt) override;
  void update(float dt);

  void draw(VectorBatch &batch, const Camera2D &camera, float screenW,
            float screenH);

  void draw() override {}

private:
  UIFloatingCallout m_callout;
  bool m_open = false;
};

} // namespace thengine::ui
