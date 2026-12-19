#pragma once

#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"

#include <cstddef>
#include <vector>

namespace thengine {

class VectorBatch;

/** Mass-spring lattice node with a fixed rest (base) position. */
struct WarpGridNode {
  Vector2 basePos;
  Vector2 position;
  Vector2 velocity;
};

/**
 * Reactive 2D mass-spring warp grid (background deformation field).
 * SDL-free. Nodes restore toward basePos, couple to 4-neighbors, and respond
 * to gravitational wells / explosions. Draw via VectorBatch.
 *
 * springK ≈ 0.12 and damping ≈ 0.80 are tuned for a ~60 Hz feel; update(dt)
 * scales them so variable timesteps stay stable and the lattice snaps back
 * after momentary impulses without spring overshoot buzz.
 */
class WarpGrid {
public:
  WarpGrid() = default;

  /**
   * Build a regular cols×rows lattice covering [origin, origin+size].
   * Default ~40×25 relative to a typical playfield.
   */
  WarpGrid(Vector2 origin, Vector2 size, int cols = 40, int rows = 25);

  void rebuild(Vector2 origin, Vector2 size, int cols = 40, int rows = 25);

  [[nodiscard]] int cols() const { return m_cols; }
  [[nodiscard]] int rows() const { return m_rows; }
  [[nodiscard]] std::size_t nodeCount() const { return m_nodes.size(); }

  std::vector<WarpGridNode> &nodes() { return m_nodes; }
  const std::vector<WarpGridNode> &nodes() const { return m_nodes; }

  [[nodiscard]] WarpGridNode &at(int col, int row);
  [[nodiscard]] const WarpGridNode &at(int col, int row) const;

  /** Restoring stiffness toward basePos (per ~1/60 s frame). */
  float springK = 0.12f;
  /** Velocity retention per ~1/60 s frame (lower = snappier settle). */
  float damping = 0.80f;
  /** Neighbor Hookean stiffness (wave propagation). */
  float neighborK = 0.18f;
  /**
   * Softening length for gravitational wells (Plummer-style).
   * Prevents nodes from collapsing into a yarn-ball at the well center.
   */
  float wellRMin = 22.0f;

  /**
   * Restoring + neighbor springs, damping, Euler integrate.
   * springK / damping are applied in 60 Hz-equivalent units.
   * Micro-velocities below a sleep threshold are zeroed to kill settle buzz.
   */
  void update(float dt);

  /**
   * Pull nodes inside `radius` toward `center`. Heavier `mass` digs a
   * deeper well (falloff softens toward the rim). Uses Plummer softening
   * with `wellRMin` so nodes cannot collapse onto the center.
   * Prefer settleWellNear for continuous celestial dents (no spring fight).
   * No-ops on non-finite inputs; clamps |mass| to 500.
   */
  void applyGravitationalWell(Vector2 center, float mass, float radius);

  /**
   * Outward shock: push nodes inside `radius` away from `center`.
   * `force` scales impulse strength.
   * No-ops on non-finite inputs; clamps |force| to 500.
   */
  void applyExplosion(Vector2 center, float force, float radius);

  /**
   * Inward shock: pull nodes inside `radius` toward `center`.
   * `force` scales impulse strength (same units as applyExplosion).
   * No-ops on non-finite inputs; clamps |force| to 500.
   */
  void applyImplosion(Vector2 center, float force, float radius);

  /**
   * Snap every node to its rest pose (position = basePos, velocity = 0).
   * Used when re-entering visibility after a warp so the lattice is not
   * stretched from mid-warp forces.
   */
  void resetToRestPosition();

  /**
   * Hard-pin nodes whose rest pose lies inside `radius` of `center` back to
   * basePos with zero velocity. Keeps the lattice straight under a moving
   * player / exclusion zone even when distant celestial wells are active.
   */
  void pinToRestNear(Vector2 center, float radius);

  /**
   * Pin nodes near `center` to a fixed dented rest pose (no per-frame impulse).
   * `depth` is max displacement toward `center` at the core; falloff is
   * quadratic to the rim with Plummer softening via `wellRMin`.
   * Call after update so springs never fight a continuous well force.
   * Player pinToRestNear applied afterward still wins locally.
   */
  void settleWellNear(Vector2 center, float depth, float radius);

  /** Global draw opacity multiplier (default 1). Multiplied into Color::a. */
  void setGridAlpha(float alpha) { m_gridAlpha = alpha; }
  [[nodiscard]] float gridAlpha() const { return m_gridAlpha; }

  /**
   * Draw horizontal + vertical edges between current node positions.
   * Use a dim neon color so bloom / gameplay stay readable.
   * Skips all draw calls when `m_gridAlpha <= 0.001`.
   *
   * `cameraZoom` drives draw-only LOD (spring sim is unchanged):
   *   zoom > 0.8       — every line (step 1)
   *   0.4 < zoom ≤ 0.8 — even lines full; odd lines faded by subGridAlpha
   *   zoom ≤ 0.4       — every 4th line (every 8th at zoom ≤ 0.25)
   */
  void draw(VectorBatch &batch, Color color, float thickness = 1.0f,
            float cameraZoom = 1.0f) const;

private:
  std::vector<WarpGridNode> m_nodes;
  int m_cols = 0;
  int m_rows = 0;
  float m_restDx = 0.0f;
  float m_restDy = 0.0f;
  float m_gridAlpha = 1.0f;

  [[nodiscard]] int index(int col, int row) const {
    return row * m_cols + col;
  }

  void applyNeighborSprings(float frameScale);
};

} // namespace thengine
