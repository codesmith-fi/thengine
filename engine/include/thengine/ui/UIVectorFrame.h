#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"

#include <array>
#include <cstddef>

namespace thengine {
class VectorBatch;
}

namespace thengine::ui {

/**
 * Shared vector chrome for HUD panels / notifications (chamfered hex outline).
 * Zero heap allocation — outline vertices live on the stack.
 */
struct UIVectorFrame {
  static constexpr float kDefaultChamfer = 10.0f;
  static constexpr float kDefaultBorder = 2.0f;
  static constexpr float kDefaultBracket = 10.0f;
  static constexpr float kDefaultBracketThickness = 1.6f;

  float x = 0.0f;
  float y = 0.0f;
  float w = 0.0f;
  float h = 0.0f;
  float chamfer = kDefaultChamfer;
  float borderThickness = kDefaultBorder;
  float bracketSize = kDefaultBracket;
  float bracketThickness = kDefaultBracketThickness;
  float bracketInset = -1.0f; ///< <0 uses default max(4, chamfer * 0.35).
  float outerGlowPx = 0.0f;   ///< >0 draws an expanded outer glow polyline.
  float outerGlowThickness = 0.0f;
  bool drawFill = true;
  bool drawBrackets = true;

  Color fill{10, 16, 28, 210};
  Color border{0, 255, 255, 230};
  Color outerGlowColor{0, 0, 0, 0};
  Color bracket{255, 230, 200, 220};

  /** Build the 6-point chamfered outline into `out` (exactly 6 verts). */
  void buildOutline(std::array<Vector2, 6> &out) const noexcept;

  void draw(VectorBatch &batch) const;
};

} // namespace thengine::ui
