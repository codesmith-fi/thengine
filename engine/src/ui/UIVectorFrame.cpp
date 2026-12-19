#include "thengine/ui/UIVectorFrame.h"

#include "thengine/graphics/VectorBatch.h"

#include <algorithm>

namespace thengine::ui {

void UIVectorFrame::buildOutline(std::array<Vector2, 6> &out) const noexcept {
  const float C = std::min(chamfer, std::min(w, h) * 0.25f);
  const float x0 = x;
  const float y0 = y;
  const float x1 = x + w;
  const float y1 = y + h;
  out[0] = Vector2(x0 + C, y0);
  out[1] = Vector2(x1, y0);
  out[2] = Vector2(x1, y1 - C);
  out[3] = Vector2(x1 - C, y1);
  out[4] = Vector2(x0, y1);
  out[5] = Vector2(x0, y0 + C);
}

void UIVectorFrame::draw(VectorBatch &batch) const {
  if (w <= 1.0f || h <= 1.0f) {
    return;
  }

  const float C = std::min(chamfer, std::min(w, h) * 0.25f);
  std::array<Vector2, 6> outline{};
  buildOutline(outline);

  if (drawFill) {
    batch.fillPolygon(outline.data(), outline.size(), fill);
  }

  if (outerGlowPx > 0.0f && outerGlowThickness > 0.0f && outerGlowColor.a > 0) {
    const float g = outerGlowPx;
    const float x0 = x;
    const float y0 = y;
    const float x1 = x + w;
    const float y1 = y + h;
    const std::array<Vector2, 6> glowOutline = {{
        Vector2(x0 + C - g, y0 - g),
        Vector2(x1 + g, y0 - g),
        Vector2(x1 + g, y1 - C + g),
        Vector2(x1 - C + g, y1 + g),
        Vector2(x0 - g, y1 + g),
        Vector2(x0 - g, y0 + C - g),
    }};
    batch.drawPolyline(glowOutline.data(), glowOutline.size(),
                       outerGlowThickness, outerGlowColor, true);
  }

  batch.drawPolyline(outline.data(), outline.size(), borderThickness, border, true);

  if (!drawBrackets) {
    return;
  }

  const float inset = (bracketInset >= 0.0f) ? bracketInset : std::max(4.0f, C * 0.35f);
  const float b = bracketSize;
  const float x0 = x;
  const float y0 = y;
  const float x1 = x + w;
  const float y1 = y + h;
  const float t = bracketThickness;

  batch.drawLine(Vector2(x0 + inset, y0 + inset),
                 Vector2(x0 + inset + b, y0 + inset), t, bracket);
  batch.drawLine(Vector2(x0 + inset, y0 + inset),
                 Vector2(x0 + inset, y0 + inset + b), t, bracket);
  batch.drawLine(Vector2(x1 - inset - b, y0 + inset),
                 Vector2(x1 - inset, y0 + inset), t, bracket);
  batch.drawLine(Vector2(x1 - inset, y0 + inset),
                 Vector2(x1 - inset, y0 + inset + b), t, bracket);
  batch.drawLine(Vector2(x0 + inset, y1 - inset - b),
                 Vector2(x0 + inset, y1 - inset), t, bracket);
  batch.drawLine(Vector2(x0 + inset, y1 - inset),
                 Vector2(x0 + inset + b, y1 - inset), t, bracket);
  batch.drawLine(Vector2(x1 - inset, y1 - inset - b),
                 Vector2(x1 - inset, y1 - inset), t, bracket);
  batch.drawLine(Vector2(x1 - inset - b, y1 - inset),
                 Vector2(x1 - inset, y1 - inset), t, bracket);
}

} // namespace thengine::ui
