#pragma once

#include "Bullet.h"
#include "PlayerShip.h"
#include "thengine/core/GameStateLayer.h"
#include "thengine/graphics/PostProcessBloom.h"
#include "thengine/graphics/VectorBatch.h"
#include "thengine/physics/ParticleFluid2D.h"
#include "thengine/physics/PhysicsBody2D.h"
#include "thengine/physics/SoftBody2D.h"
#include "thengine/physics/WarpGrid.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Rectangle.h"
#include "thengine/primitives/Vector2.h"
#include "thengine/view/Camera2D.h"
#include <memory>
#include <vector>

class VectorboxGame;

/**
 * Neon vector aquarium demo with a twin-stick player ship.
 *
 * Collision note (v1): body–body contacts use circle–circle only. Squares and
 * triangles keep a bounding-circle radius for physics while rendering as
 * rotated outlines. Walls use circle–AABB via Collision2D.
 * SoftBody2D Glenz polygons use node–wall and node–circle contacts.
 * Bullets hit softs via point-in-polygon / node proximity and rigids via
 * circle distance. Lethal hits shatter into smaller fragments (tier < maxTier)
 * or neon death particles (tier >= maxTier). Births/deaths are deferred to
 * the end of update so collision iteration stays safe.
 *
 * Controls (ship owns gamepad sticks when a pad is connected):
 * - Move: WASD / left stick
 * - Aim/fire: mouse + LMB or Space / right stick (auto-fire |stick| > ~0.4)
 * - Spawn rigid: Middle mouse or T  (LMB is ship fire)
 * - Spawn soft: RMB
 * - Spawn fluid burst into V-funnel: G  (~1000 particles, capped)
 * - Toggle fluid friction (fluid ↔ sand): F
 * - Explode: E  (Space is ship fire)
 * - Reset: R
 * - Gravity: arrow keys (left stick reserved for ship when pad connected)
 * - Bloom presets: 0–4
 */
class VectorLayer : public thengine::GameStateLayer {
public:
  explicit VectorLayer(VectorboxGame *game);
  ~VectorLayer() override = default;

  void update(float deltaTime) override;
  void render() override;

private:
  enum class ShapeKind { Circle, Square, Triangle };
  enum class SoftShape { Box, Hex, Oct };

  struct AquariumBody {
    thengine::PhysicsBody2D physics;
    ShapeKind kind = ShapeKind::Circle;
    float radius = 20.0f; // collision / bounding radius
    float size = 20.0f;   // visual half-extent / radius
    thengine::Color color;
    bool alive = true;
  };

  struct AquariumSoft {
    thengine::SoftBody2D body;
    thengine::Color color;
    SoftShape shape = SoftShape::Box;
    float size = 40.0f; // half-extent (box) or radius (n-gon)
    float nodeMass = 1.5f;
    bool alive = true;
  };

  void applyBloomPreset(int preset);
  void updateBloomBench(float deltaTime);

  void resetAquarium();
  void spawnBody(thengine::Vector2 position, thengine::Vector2 velocity);
  void spawnSoftBody(thengine::Vector2 position);
  void seedSoftBodies();
  void seedFunnel();
  void spawnFluidBurst();
  void explodeFromCenter();
  void integrateAndCollide(float deltaTime);
  /** Hard-clamp dynamic rigid bodies into playArea with radius inset. */
  void clampBodiesToArena();
  void updateFluid(float deltaTime);
  void updateWarpGrid(float deltaTime);
  void updateBullets(float deltaTime);
  void flushPendingBodies();
  void spawnSparks(thengine::Vector2 position, thengine::Vector2 impactDir,
                   const thengine::Color &color);
  void spawnDeathParticles(thengine::Vector2 position,
                           const thengine::Color &color);
  void shatterRigid(AquariumBody &body, thengine::Vector2 breakCenter);
  void shatterSoft(AquariumSoft &soft, thengine::Vector2 breakCenter);
  AquariumBody makeRigidFragment(const AquariumBody &parent,
                                 thengine::Vector2 position,
                                 thengine::Vector2 velocity);
  AquariumSoft makeSoftFragment(const AquariumSoft &parent,
                                thengine::Vector2 position);
  bool collideBulletSoft(Bullet &bullet, AquariumSoft &soft);
  bool collideBulletRigid(Bullet &bullet, AquariumBody &body);
  void drawBody(thengine::VectorBatch &batch, const AquariumBody &body);
  void drawSoftBody(thengine::VectorBatch &batch, const AquariumSoft &soft);
  void drawFunnel(thengine::VectorBatch &batch);
  void drawBullets(thengine::VectorBatch &batch);
  void drawSparks(thengine::VectorBatch &batch);

  struct FunnelSlab {
    thengine::Vector2 position;
    float rotation = 0.0f;
    float halfWidth = 140.0f;
    float halfHeight = 10.0f;
    thengine::Color color{100, 200, 255, 255};
  };

  VectorboxGame *m_game;
  thengine::Camera2D m_camera;
  std::unique_ptr<thengine::PostProcessBloom> m_bloom;
  float m_time = 0.0f;
  bool m_prevDigit[5] = {};

  std::vector<AquariumBody> m_bodies;
  std::vector<AquariumSoft> m_softBodies;
  std::vector<AquariumBody> m_pendingBodies;
  std::vector<AquariumSoft> m_pendingSoftBodies;
  PlayerShip m_ship;
  std::vector<Bullet> m_bullets;
  std::vector<SparkLinelet> m_sparks;
  thengine::WarpGrid m_warpGrid;
  thengine::Vector2 m_gravity{0.0f, 220.0f};
  std::vector<thengine::Rectangle> m_walls;
  std::vector<FunnelSlab> m_funnel;
  thengine::ParticleFluid2D m_fluid;
  std::vector<thengine::FluidObstacle> m_fluidObstacles;
  bool m_fluidSandMode = false;

  // VECTORBOX_BLOOM_BENCH=1 — auto-cycle presets and log realized FPS.
  bool m_bloomBench = false;
  int m_benchPreset = 0;
  float m_benchPhaseTime = 0.0f;
  bool m_benchLogged = false;
};
