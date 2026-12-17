#pragma once

#include "thengine/core/GameStateLayer.h"
#include "thengine/graphics/PostProcessBloom.h"
#include "thengine/physics/WarpGrid.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Rectangle.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/view/Camera2D.h"
#include <memory>
#include <vector>

class VectorboxGame;

namespace thengine {
class VectorBatch;
}

/**
 * DreamBlast playfield: neon bubbles settle into an open-top jar.
 * LMB flood-fills same-color clusters (>=3) with warp implosion + pop SFX.
 */
class BubbleLayer : public thengine::GameStateLayer {
public:
  explicit BubbleLayer(VectorboxGame *game);
  ~BubbleLayer() override = default;

  void update(float deltaTime) override;
  void render() override;

private:
  struct Bubble {
    thengine::Vector2 position;
    thengine::Vector2 oldPosition;
    thengine::Vector2 velocity;
    float radius = 20.0f;
    int colorType = 0; // 0..3 neon cyan/magenta/yellow/green
    bool sleeping = false;
    float sleepTimer = 0.0f;
    bool markedForRemoval = false;
  };

  void resetField();
  void spawnInitialBubbles(int count);
  void spawnReplacement(int colorType);
  [[nodiscard]] float spawnXMin(float radius) const;
  [[nodiscard]] float spawnXMax(float radius) const;
  void integrate(float deltaTime);
  void resolveCollisions();
  void resolveWalls();
  void updateSleep(float deltaTime);
  void handleClick();
  void blastCluster(const std::vector<int> &indices);
  void wakeNearby(thengine::Vector2 center, float radius);
  [[nodiscard]] int hitTest(thengine::Vector2 point) const;
  [[nodiscard]] std::vector<int> floodFill(int startIndex) const;
  void drawJar(thengine::VectorBatch &batch) const;
  void drawBubble(thengine::VectorBatch &batch, const Bubble &b) const;
  [[nodiscard]] static thengine::Color colorForType(int colorType);
  [[nodiscard]] static thengine::Color rimForType(int colorType);

  VectorboxGame *m_game = nullptr;
  thengine::Camera2D m_camera;
  std::unique_ptr<thengine::PostProcessBloom> m_bloom;
  thengine::WarpGrid m_warpGrid;
  std::vector<Bubble> m_bubbles;
  std::vector<thengine::Rectangle> m_walls;
  thengine::Rectangle m_jarInner{};
  float m_jarLeft = 0.0f;
  float m_jarRight = 0.0f;
  thengine::Vector2 m_mouthMin{};
  thengine::Vector2 m_mouthMax{};
  float m_time = 0.0f;
};
