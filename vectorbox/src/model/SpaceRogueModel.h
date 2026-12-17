#pragma once

#include "DungeonMap.h"
#include "HourglassModel.h"
#include "SignalHackingModel.h"
#include "thengine/physics/ParticleFluid2D.h"
#include "thengine/primitives/Rectangle.h"
#include <vector>

/**
 * Runtime junction box: placement + local-space ParticleFluid2D spark sim.
 * Local XY is the wall-panel plane (Y+ down, same as the fluid engine).
 */
struct JunctionBox {
  JunctionPlacement placement;
  thengine::ParticleFluid2D fluid;
  std::vector<thengine::Rectangle> walls;
  float emitTimer = 0.0f;
  float emitInterval = 0.22f;

  /** Local panel size in fluid coordinates (maps bilinearly onto the wall). */
  static constexpr float kLocalWidth = 64.0f;
  static constexpr float kLocalHeight = 80.0f;

  void configure();
  void update(float deltaTime);
};

/**
 * Leaking sink: basin-plane fluid (faucet → bowl) + floor-plane puddle fluid.
 * Overflow transfers basin particles into the floor ParticleFluid2D.
 */
struct SinkFixture {
  SinkPlacement placement;
  thengine::ParticleFluid2D basin;
  thengine::ParticleFluid2D floor;
  std::vector<thengine::Rectangle> basinWalls;
  std::vector<thengine::Rectangle> floorWalls;
  float dripTimer = 0.0f;
  float dripInterval = 0.11f;
  float overflowTimer = 0.0f;

  /** Wall-plane local size (faucet + basin bowl). */
  static constexpr float kBasinWidth = 72.0f;
  static constexpr float kBasinHeight = 96.0f;
  /** Floor-plane local size (maps onto the open tile). */
  static constexpr float kFloorWidth = 100.0f;
  static constexpr float kFloorHeight = 100.0f;

  [[nodiscard]] bool active() const { return placement.valid; }

  void configure();
  void update(float deltaTime);

private:
  void drip(float deltaTime);
  void transferOverflow();
};

/**
 * SpaceRogue domain model: dungeon + player + FX + terminal hacking.
 * Pure data / rules — no keyboard, SDL, or graphics calls.
 */
class SpaceRogueModel {
public:
  /** Cardinal facing: 0=N, 1=E, 2=S, 3=W (90° steps). */
  static constexpr int kFacingCount = 4;

  SpaceRogueModel() = default;

  void reset(int mapWidth = DungeonMap::kDefaultWidth,
             int mapHeight = DungeonMap::kDefaultHeight,
             unsigned seed = 0);

  /** Tick junction + sink sims and open hacking session. */
  void update(float deltaTime);

  [[nodiscard]] const DungeonMap &map() const { return m_map; }
  [[nodiscard]] DungeonMap &map() { return m_map; }

  [[nodiscard]] const std::vector<JunctionBox> &junctionBoxes() const {
    return m_junctionBoxes;
  }
  [[nodiscard]] const SinkFixture &sink() const { return m_sink; }
  [[nodiscard]] const TerminalFixture &terminal() const { return m_terminal; }
  [[nodiscard]] const SignalHackingModel &hacking() const { return m_hacking; }
  [[nodiscard]] SignalHackingModel &hacking() { return m_hacking; }
  [[nodiscard]] const HourglassModel &hourglass() const { return m_hourglass; }
  [[nodiscard]] HourglassModel &hourglass() { return m_hourglass; }

  [[nodiscard]] bool isLifeSupportDown() const {
    return m_hourglass.isCollapsing() || m_hourglass.isDead();
  }

  [[nodiscard]] int gridX() const { return m_gridX; }
  [[nodiscard]] int gridY() const { return m_gridY; }
  [[nodiscard]] int facing() const { return m_facing; }

  /** Degrees: 0, 90, 180, 270 (North = 0°). */
  [[nodiscard]] int facingDegrees() const { return m_facing * 90; }

  [[nodiscard]] int forwardDx() const;
  [[nodiscard]] int forwardDy() const;
  [[nodiscard]] int rightDx() const;
  [[nodiscard]] int rightDy() const;

  /** Returns false if blocked by a wall (or out of bounds). */
  bool tryStepForward();
  bool tryStepBackward();
  bool tryStrafeLeft();
  bool tryStrafeRight();

  void turnLeft();
  void turnRight();

  [[nodiscard]] bool atTerminal() const;
  /** Open CRT session when standing on the terminal tile. */
  bool tryBeginHacking();
  void endHacking();

private:
  bool tryMoveBy(int dx, int dy);
  void rebuildJunctionBoxes();
  void rebuildSink();
  void rebuildTerminal();

  DungeonMap m_map;
  std::vector<JunctionBox> m_junctionBoxes;
  SinkFixture m_sink;
  TerminalFixture m_terminal;
  SignalHackingModel m_hacking;
  HourglassModel m_hourglass;
  unsigned m_dungeonSeed = 1;
  int m_gridX = 1;
  int m_gridY = 1;
  int m_facing = 0; // North
};
