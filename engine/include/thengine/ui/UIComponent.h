#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"

namespace thengine {
class Input;
class VectorBatch;
} // namespace thengine

namespace thengine::ui {

/**
 * Base for engine-provided UI components (menus, panels, …).
 *
 * Distinct from the older thengine::UIWidget / UIManager path (SpriteBatch
 * chrome). New interactive UI should inherit UIComponent.
 *
 * Public headers stay SDL-free. `update` takes Input for an instance-shaped
 * API; today Input is a static facade — pass any Input reference (see
 * Input::handle()) or call the float-only overload.
 *
 * Background: by default `drawBackground(VectorBatch&)` fills the component
 * bounds with `m_backgroundColor` (dark navy panel). Subclasses override for
 * chamfered fills, custom chrome, or no fill (`setBackgroundEnabled(false)`).
 */
class UIComponent {
public:
  /** Default opaque dark panel fill shared by dialog / menu chrome. */
  inline static const Color kDefaultBackgroundColor{4, 8, 14, 245};

  UIComponent() = default;
  explicit UIComponent(float x, float y, float w = 0.0f, float h = 0.0f)
      : m_x(x), m_y(y), m_w(w), m_h(h) {}
  virtual ~UIComponent() = default;

  UIComponent(const UIComponent &) = delete;
  UIComponent &operator=(const UIComponent &) = delete;
  UIComponent(UIComponent &&) = delete;
  UIComponent &operator=(UIComponent &&) = delete;

  /**
   * Poll input and advance timers. Skips work when not visible or not enabled
   * unless a subclass overrides shouldUpdateWhenHidden().
   */
  virtual void update(Input &input, float dt) = 0;

  /** Convenience — uses Input::handle(). */
  void update(float dt);

  /**
   * Optional visual pass. Default no-op when the host draws chrome itself.
   * Engine menus that own labels should draw via VectorBatch vector text
   * (see NavigableMenu::draw).
   */
  virtual void draw() {}

  /**
   * Fill panel background into an active VectorBatch. Default: axis-aligned
   * rect using `backgroundColor()` when `backgroundEnabled()`. Override for
   * chamfers / transparency / custom chrome; call from subclass `draw`.
   */
  virtual void drawBackground(VectorBatch &batch);

  virtual void setVisible(bool visible) { m_visible = visible; }
  [[nodiscard]] virtual bool isVisible() const { return m_visible; }

  virtual void setEnabled(bool enabled) { m_enabled = enabled; }
  [[nodiscard]] virtual bool isEnabled() const { return m_enabled; }

  virtual void setFocused(bool focused) { m_focused = focused; }
  [[nodiscard]] virtual bool isFocused() const { return m_focused; }

  virtual void setBackgroundColor(Color color) noexcept {
    m_backgroundColor = color;
  }
  [[nodiscard]] Color backgroundColor() const noexcept {
    return m_backgroundColor;
  }

  /** When false, default/base `drawBackground` is a no-op. */
  void setBackgroundEnabled(bool enabled) noexcept {
    m_backgroundEnabled = enabled;
  }
  [[nodiscard]] bool backgroundEnabled() const noexcept {
    return m_backgroundEnabled;
  }

  void setPosition(float x, float y) {
    m_x = x;
    m_y = y;
  }
  void setPosition(const Vector2 &pos) { setPosition(pos.x, pos.y); }
  void setSize(float w, float h) {
    m_w = w;
    m_h = h;
  }
  void setBounds(float x, float y, float w, float h) {
    m_x = x;
    m_y = y;
    m_w = w;
    m_h = h;
  }

  [[nodiscard]] float x() const { return m_x; }
  [[nodiscard]] float y() const { return m_y; }
  [[nodiscard]] float width() const { return m_w; }
  [[nodiscard]] float height() const { return m_h; }
  [[nodiscard]] Vector2 position() const { return Vector2(m_x, m_y); }

protected:
  /** When false, the float/Input update entry points no-op. */
  [[nodiscard]] virtual bool shouldUpdate() const {
    return m_visible && m_enabled;
  }

  float m_x = 0.0f;
  float m_y = 0.0f;
  float m_w = 0.0f;
  float m_h = 0.0f;
  bool m_visible = true;
  bool m_enabled = true;
  bool m_focused = true;
  Color m_backgroundColor = kDefaultBackgroundColor;
  bool m_backgroundEnabled = true;
};

} // namespace thengine::ui
