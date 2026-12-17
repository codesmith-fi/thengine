#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/view/Camera2D.h"

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

namespace thengine {

class Renderer;

class VectorBatch {
public:
  explicit VectorBatch(Renderer &renderer);
  ~VectorBatch();

  VectorBatch(const VectorBatch &) = delete;
  VectorBatch &operator=(const VectorBatch &) = delete;

  void begin(const Camera2D &camera);
  void end();

  void drawLine(Vector2 p1, Vector2 p2, float thickness, Color color);
  void drawPolyline(const Vector2 *points, size_t count, float thickness,
                    Color color, bool closed = false);
  void drawPolyline(const std::vector<Vector2> &points, float thickness,
                    Color color, bool closed = false);
  void drawCircle(Vector2 center, float radius, float thickness, Color color,
                  int segments = 32);

  /** Tiny axis-aligned quad (1×1 / 2×2) for dense point sprites. */
  void drawPoint(Vector2 pos, Color color);
  /** Centered axis-aligned square of side `size` (2 triangles, no trig). */
  void drawParticle(Vector2 pos, float size, Color color);
  /** Open arc polyline from startAngle→endAngle (radians, +x / CCW). */
  void drawArc(Vector2 center, float radius, float startAngle, float endAngle,
               float thickness, Color color, int segments = 16);
  /** Filled pie wedge / sector triangle fan (alpha blend). */
  void fillPieSector(Vector2 center, float radius, float startAngle,
                     float endAngle, Color color, int segments = 16);
  void fillCircle(Vector2 center, float radius, Color color, int segments = 24);
  /** Axis-aligned outline via four thickened edges. */
  void drawRect(Vector2 min, Vector2 max, float thickness, Color color);
  /** Axis-aligned filled quad (2 triangles). */
  void fillRect(Vector2 min, Vector2 max, Color color);

  /** Filled triangle via the untextured colored vertex pipeline (alpha blend). */
  void drawTriangle(Vector2 a, Vector2 b, Vector2 c, Color color);

  /**
   * Convex (or fan-triangulable) filled polygon. Triangulates as a fan from
   * points[0]. Color alpha is respected for translucent Glenz facets.
   */
  void fillPolygon(const Vector2 *points, size_t count, Color color);
  void fillPolygon(const std::vector<Vector2> &points, Color color);

  /**
   * Voidroid-style unit glyph (A–Z, 0–9, common punctuation). Lowercase maps
   * to uppercase; unknown characters draw a short dash. glow=true draws a
   * multi-pass neon stroke (bright core for Bloom).
   */
  void drawVectorGlyph(char c, const Vector2 &pos, float scale, Color color,
                       bool glow = true);

  /** Advance x by scale*letterSpacing per glyph (space uses 0.75× advance). */
  void drawVectorText(std::string_view text, const Vector2 &pos, float scale,
                      Color color, float letterSpacing = 1.35f,
                      bool glow = true);

  /** Width of `text` without drawing (for centering). */
  [[nodiscard]] float getTextWidth(std::string_view text, float scale,
                                   float letterSpacing = 1.35f) const noexcept;

private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;

  void flush();
  /** Flush if needed; false when this frame's ring slot cannot fit `extra`. */
  [[nodiscard]] bool ensureSpace(size_t extra);
};

} // namespace thengine
