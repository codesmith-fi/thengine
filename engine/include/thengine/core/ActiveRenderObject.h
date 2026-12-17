#pragma once

namespace thengine {

class Renderer; // forward

/**
 * Optional simulation/draw participant: when `isActive()`, the owning game state
 * runs `update` / `render` each frame. Implementations should be **non-modal**
 * by default—do not consume input or set combat-suspend flags unless the type
 * explicitly documents modal behavior (contrast `NavigableMenu` overlays).
 */
class ActiveRenderObject {
public:
  virtual ~ActiveRenderObject() = default;
  virtual void activate() { m_isActive = true; }
  virtual void deactivate() { m_isActive = false; }
  [[nodiscard]] bool isActive() const { return m_isActive; }
  virtual void update(float dt) = 0;
  virtual void render(Renderer *renderer) = 0;

protected:
  bool m_isActive = false;
};

} // namespace thengine
