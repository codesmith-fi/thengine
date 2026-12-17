#include "thengine/ui/UIComponent.h"

#include "thengine/Input.h"
#include "thengine/graphics/VectorBatch.h"

namespace thengine::ui {

void UIComponent::update(float dt) { update(Input::handle(), dt); }

void UIComponent::drawBackground(VectorBatch &batch) {
  if (!m_backgroundEnabled || !m_visible || m_w <= 0.0f || m_h <= 0.0f) {
    return;
  }
  if (m_backgroundColor.a == 0) {
    return;
  }
  batch.fillRect(Vector2(m_x, m_y), Vector2(m_x + m_w, m_y + m_h),
                 m_backgroundColor);
}

} // namespace thengine::ui
