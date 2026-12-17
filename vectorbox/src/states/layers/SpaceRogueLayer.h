#pragma once

#include "thengine/core/GameStateLayer.h"
#include "thengine/graphics/PostProcessBloom.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/view/Camera2D.h"
#include <cstdint>
#include <memory>

class VectorboxGame;
class SpaceRogueState;
struct JunctionPlacement;
struct SinkPlacement;
enum class WallFacing : uint8_t;

namespace thengine {
class VectorBatch;
}

/**
 * SpaceRogue view: classic first-person dungeon wireframe + minimap/compass.
 * Presentation only — no simulation or procedural generation.
 */
class SpaceRogueLayer : public thengine::GameStateLayer {
public:
  SpaceRogueLayer(VectorboxGame *game, SpaceRogueState *state);
  ~SpaceRogueLayer() override = default;

  void update(float deltaTime) override;
  void render() override;

private:
  void renderPlayfield(thengine::VectorBatch &batch);
  void renderCrtCollapse(thengine::VectorBatch &batch) const;
  struct CamPoint {
    float x = 0.0f; // right
    float y = 0.0f; // up
    float z = 0.0f; // forward depth
  };

  [[nodiscard]] CamPoint worldToCamera(float wx, float wy, float wz) const;
  [[nodiscard]] bool projectCamera(const CamPoint &p, thengine::Vector2 &out,
                                   float &depth) const;
  bool clipAndProject(CamPoint a, CamPoint b, thengine::Vector2 &sa,
                      thengine::Vector2 &sb, float &depth) const;
  void drawWorldLine(thengine::VectorBatch &batch, float ax, float ay, float az,
                     float bx, float by, float bz, float thickness,
                     const thengine::Color &base) const;
  void drawWallFace(thengine::VectorBatch &batch, float x0, float z0, float x1,
                    float z1) const;
  void drawDungeonWireframe(thengine::VectorBatch &batch) const;
  void drawTerminalMarker(thengine::VectorBatch &batch) const;
  void drawJunctionBoxes(thengine::VectorBatch &batch) const;
  void drawJunctionSparks(thengine::VectorBatch &batch) const;
  void drawSink(thengine::VectorBatch &batch) const;
  void drawSinkWater(thengine::VectorBatch &batch) const;
  void drawCompass(thengine::VectorBatch &batch) const;
  void drawMinimap(thengine::VectorBatch &batch) const;
  void drawHourglass(thengine::VectorBatch &batch) const;
  void applyVectorGlitch(thengine::Vector2 &screen, float depth) const;

  struct WallPanelCorners {
    float tlX = 0, tlY = 0, tlZ = 0;
    float trX = 0, trY = 0, trZ = 0;
    float blX = 0, blY = 0, blZ = 0;
    float brX = 0, brY = 0, brZ = 0;
  };

  [[nodiscard]] static WallPanelCorners panelCorners(
      int tileX, int tileY, WallFacing facing, float halfW, float halfH,
      float midY, float inset);
  [[nodiscard]] static WallPanelCorners panelCorners(
      const JunctionPlacement &place);
  static void localToWorld(const WallPanelCorners &c, float u, float v,
                           float &outX, float &outY, float &outZ);
  static void sinkFloorLocalToWorld(const SinkPlacement &place, float localX,
                                    float localY, float localW, float localH,
                                    float &outX, float &outY, float &outZ);

  [[nodiscard]] thengine::Color depthColor(const thengine::Color &base,
                                           float depth) const;

  VectorboxGame *m_game = nullptr;
  SpaceRogueState *m_state = nullptr;
  thengine::Camera2D m_camera;
  std::unique_ptr<thengine::PostProcessBloom> m_bloom;
  float m_glitchTime = 0.0f;
  float m_glitchSeed = 1.0f;
};
