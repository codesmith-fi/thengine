#include "SpaceRogueModel.h"

#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include <algorithm>
#include <cmath>
#include <span>

namespace {

constexpr float kSparkGravity = 520.0f;
constexpr float kSparkRadius = 2.0f;
constexpr float kSparkFriction = 0.18f;
constexpr std::size_t kSparkMaxParticles = 56;
constexpr float kWallThick = 14.0f;
constexpr float kEmitMin = 0.14f;
constexpr float kEmitMax = 0.38f;
constexpr int kBurstMin = 3;
constexpr int kBurstMax = 7;

constexpr float kWaterGravity = 380.0f;
constexpr float kPuddleGravity = 90.0f;
constexpr float kWaterRadius = 2.4f;
constexpr float kWaterFriction = 0.08f;
constexpr float kPuddleFriction = 0.28f;
constexpr std::size_t kBasinMaxParticles = 120;
constexpr std::size_t kFloorMaxParticles = 220;
constexpr float kDripInterval = 0.09f;
constexpr float kOverflowInterval = 0.20f;
constexpr std::size_t kBasinSoftCap = 28;
constexpr std::size_t kOverflowBatch = 4;

thengine::Color sparkColor(int salt) {
  static const thengine::Color kPalette[] = {
      thengine::Color(255, 230, 80, 255),  thengine::Color(255, 190, 50, 255),
      thengine::Color(255, 150, 40, 255),  thengine::Color(255, 210, 100, 255),
      thengine::Color(255, 120, 30, 255),
  };
  return kPalette[static_cast<size_t>(salt) %
                  (sizeof(kPalette) / sizeof(kPalette[0]))];
}

thengine::Color waterColor(int salt) {
  // Cyan / cool phosphor blue — distinct from junction orange.
  static const thengine::Color kPalette[] = {
      thengine::Color(26, 204, 255, 240),  // ~RGB(0.10, 0.80, 1.00)
      thengine::Color(51, 230, 230, 235),  // ~RGB(0.20, 0.90, 0.90)
      thengine::Color(40, 210, 245, 230),
      thengine::Color(70, 235, 250, 245),
  };
  return kPalette[static_cast<size_t>(salt) %
                  (sizeof(kPalette) / sizeof(kPalette[0]))];
}

float hash01(unsigned x) {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  x ^= x >> 16;
  return static_cast<float>(x & 0xFFFFFFu) / static_cast<float>(0xFFFFFFu);
}

std::vector<thengine::Rectangle> makeFrameWalls(float w, float h, float t) {
  return {
      thengine::Rectangle(-t, -t, w + 2.0f * t, t),
      thengine::Rectangle(-t, h, w + 2.0f * t, t),
      thengine::Rectangle(-t, -t, t, h + 2.0f * t),
      thengine::Rectangle(w, -t, t, h + 2.0f * t),
  };
}

} // namespace

void JunctionBox::configure() {
  fluid.clear();
  fluid.gravity = kSparkGravity;
  fluid.particleRadius = kSparkRadius;
  fluid.friction = kSparkFriction;
  fluid.solverIterations = 2;
  fluid.maxParticles = kSparkMaxParticles;

  walls = makeFrameWalls(kLocalWidth, kLocalHeight, kWallThick);

  const unsigned salt = static_cast<unsigned>(placement.tileX * 73856093u) ^
                        static_cast<unsigned>(placement.tileY * 19349663u) ^
                        static_cast<unsigned>(placement.facing);
  emitInterval = kEmitMin + hash01(salt) * (kEmitMax - kEmitMin);
  emitTimer = hash01(salt ^ 0xA5A5A5A5u) * emitInterval;
}

void JunctionBox::update(float deltaTime) {
  if (deltaTime <= 0.0f) {
    return;
  }

  emitTimer -= deltaTime;
  if (emitTimer <= 0.0f) {
    emitTimer += emitInterval;
    if (emitTimer < 0.0f) {
      emitTimer = emitInterval;
    }

    const unsigned salt =
        static_cast<unsigned>(placement.tileX * 97u + placement.tileY * 13u) ^
        static_cast<unsigned>(fluid.particles.size() * 17u);
    const int burst =
        kBurstMin + static_cast<int>(hash01(salt) * (kBurstMax - kBurstMin + 1));
    const thengine::Vector2 origin(kLocalWidth * 0.5f +
                                       (hash01(salt ^ 1u) - 0.5f) * 10.0f,
                                   kLocalHeight * 0.28f);
    const thengine::Vector2 kick((hash01(salt ^ 2u) - 0.5f) * 80.0f,
                                 -140.0f - hash01(salt ^ 3u) * 120.0f);
    fluid.spawnBurst(origin, burst, sparkColor(static_cast<int>(salt)), 6.0f,
                     kick);
  }

  fluid.update(deltaTime, std::span<const thengine::FluidObstacle>{}, walls);

  fluid.particles.erase(
      std::remove_if(fluid.particles.begin(), fluid.particles.end(),
                     [](const thengine::Particle &p) {
                       return p.isSleeping;
                     }),
      fluid.particles.end());
}

void SinkFixture::configure() {
  basin.clear();
  floor.clear();
  basinWalls.clear();
  floorWalls.clear();
  dripTimer = 0.0f;
  overflowTimer = 0.0f;
  dripInterval = kDripInterval;

  if (!placement.valid) {
    return;
  }

  basin.gravity = kWaterGravity;
  basin.particleRadius = kWaterRadius;
  basin.friction = kWaterFriction;
  basin.solverIterations = 2;
  basin.maxParticles = kBasinMaxParticles;

  // Open-top bowl: left / right / bottom slabs + outer frame top so drops that
  // miss still stay in the wall plane until overflow transfer.
  const float w = kBasinWidth;
  const float h = kBasinHeight;
  const float t = kWallThick;
  const float bowlTop = h * 0.42f;
  const float bowlBottom = h * 0.88f;
  const float bowlLeft = w * 0.18f;
  const float bowlRight = w * 0.82f;
  basinWalls = {
      // Outer frame (arena bounds for ParticleFluid2D).
      thengine::Rectangle(-t, -t, w + 2.0f * t, t),
      thengine::Rectangle(-t, h, w + 2.0f * t, t),
      thengine::Rectangle(-t, -t, t, h + 2.0f * t),
      thengine::Rectangle(w, -t, t, h + 2.0f * t),
      // Basin bowl U.
      thengine::Rectangle(bowlLeft - t, bowlTop, t, bowlBottom - bowlTop),
      thengine::Rectangle(bowlRight, bowlTop, t, bowlBottom - bowlTop),
      thengine::Rectangle(bowlLeft - t, bowlBottom, bowlRight - bowlLeft + t,
                          t),
  };

  floor.gravity = kPuddleGravity;
  floor.particleRadius = kWaterRadius;
  floor.friction = kPuddleFriction;
  floor.solverIterations = 2;
  floor.maxParticles = kFloorMaxParticles;
  floorWalls = makeFrameWalls(kFloorWidth, kFloorHeight, kWallThick);

  const unsigned salt = static_cast<unsigned>(placement.tileX * 91827u) ^
                        static_cast<unsigned>(placement.tileY * 45539u);
  dripTimer = hash01(salt) * dripInterval;
}

void SinkFixture::drip(float deltaTime) {
  dripTimer -= deltaTime;
  if (dripTimer > 0.0f) {
    return;
  }
  dripTimer += dripInterval;
  if (dripTimer < 0.0f) {
    dripTimer = dripInterval;
  }

  const unsigned salt =
      static_cast<unsigned>(placement.tileX * 31u + placement.tileY * 17u) ^
      static_cast<unsigned>(basin.particles.size() * 9u);
  // Faucet tip: upper-middle, drip downward into the bowl.
  const thengine::Vector2 origin(kBasinWidth * 0.50f +
                                     (hash01(salt) - 0.5f) * 3.0f,
                                 kBasinHeight * 0.16f);
  const thengine::Vector2 vel((hash01(salt ^ 2u) - 0.5f) * 18.0f,
                              60.0f + hash01(salt ^ 3u) * 40.0f);
  basin.spawnBurst(origin, 1 + static_cast<int>(hash01(salt ^ 4u) > 0.7f),
                   waterColor(static_cast<int>(salt)), 2.5f, vel);
}

void SinkFixture::transferOverflow() {
  if (basin.particles.empty()) {
    return;
  }
  if (basin.particles.size() < kBasinSoftCap &&
      floor.particles.size() >= kFloorMaxParticles) {
    return;
  }

  // Prefer settled bowl water, else deepest particles.
  std::vector<std::size_t> indices;
  indices.reserve(basin.particles.size());
  for (std::size_t i = 0; i < basin.particles.size(); ++i) {
    indices.push_back(i);
  }
  std::sort(indices.begin(), indices.end(),
            [&](std::size_t a, std::size_t b) {
              const auto &pa = basin.particles[a];
              const auto &pb = basin.particles[b];
              if (pa.isSleeping != pb.isSleeping) {
                return pa.isSleeping && !pb.isSleeping;
              }
              return pa.position.y > pb.position.y;
            });

  const bool forceLeak = basin.particles.size() >= kBasinSoftCap;
  const std::size_t room = kFloorMaxParticles > floor.particles.size()
                               ? kFloorMaxParticles - floor.particles.size()
                               : 0;
  if (room == 0) {
    return;
  }

  std::size_t moved = 0;
  std::vector<char> kill(basin.particles.size(), 0);
  for (std::size_t idx : indices) {
    if (moved >= kOverflowBatch || moved >= room) {
      break;
    }
    const thengine::Particle &src = basin.particles[idx];
    if (!forceLeak && !src.isSleeping && src.position.y < kBasinHeight * 0.72f) {
      continue;
    }

    // Map bowl bottom → floor near the wall edge of the tile.
    const float u = std::clamp(src.position.x / kBasinWidth, 0.0f, 1.0f);
    thengine::Vector2 floorPos(u * kFloorWidth,
                               kFloorHeight * (0.12f + hash01(static_cast<unsigned>(
                                                           idx * 97u)) *
                                                           0.08f));
    thengine::Vector2 floorVel((hash01(static_cast<unsigned>(idx * 13u)) - 0.5f) *
                                   35.0f,
                               20.0f + hash01(static_cast<unsigned>(idx * 29u)) *
                                           25.0f);
    floor.spawnBurst(floorPos, 1, src.color, 3.0f, floorVel);
    kill[idx] = 1;
    ++moved;
  }

  if (moved == 0) {
    return;
  }

  std::vector<thengine::Particle> kept;
  kept.reserve(basin.particles.size() - moved);
  for (std::size_t i = 0; i < basin.particles.size(); ++i) {
    if (!kill[i]) {
      kept.push_back(basin.particles[i]);
    }
  }
  basin.particles.swap(kept);
}

void SinkFixture::update(float deltaTime) {
  if (!placement.valid || deltaTime <= 0.0f) {
    return;
  }

  drip(deltaTime);
  basin.update(deltaTime, std::span<const thengine::FluidObstacle>{},
               basinWalls);

  overflowTimer -= deltaTime;
  if (overflowTimer <= 0.0f) {
    overflowTimer = kOverflowInterval;
    transferOverflow();
  }

  floor.update(deltaTime, std::span<const thengine::FluidObstacle>{},
               floorWalls);
}

void SpaceRogueModel::rebuildJunctionBoxes() {
  m_junctionBoxes.clear();
  m_junctionBoxes.reserve(m_map.junctions().size());
  for (const JunctionPlacement &place : m_map.junctions()) {
    JunctionBox box;
    box.placement = place;
    box.configure();
    m_junctionBoxes.push_back(std::move(box));
  }
}

void SpaceRogueModel::rebuildSink() {
  m_sink = {};
  m_sink.placement = m_map.sink();
  m_sink.configure();
}

void SpaceRogueModel::rebuildTerminal() {
  m_terminal = {};
  m_hacking.resetDungeon();
  for (int y = 0; y < m_map.height(); ++y) {
    for (int x = 0; x < m_map.width(); ++x) {
      if (m_map.at(x, y) != TileType::Terminal) {
        continue;
      }
      m_terminal.tileX = x;
      m_terminal.tileY = y;
      m_terminal.valid = true;
      m_terminal.unlocked = false;
      return;
    }
  }
}

void SpaceRogueModel::reset(int mapWidth, int mapHeight, unsigned seed) {
  m_dungeonSeed = seed != 0 ? seed : 0xC0FFEEu;
  m_map.generate(mapWidth, mapHeight, 14, seed);

  if (!m_map.rooms().empty()) {
    const DungeonRoom &first = m_map.rooms().front();
    m_gridX = first.centerX();
    m_gridY = first.centerY();
  } else {
    m_gridX = m_map.width() / 2;
    m_gridY = m_map.height() / 2;
    m_map.set(m_gridX, m_gridY, TileType::Floor);
  }

  m_facing = 0; // North
  rebuildJunctionBoxes();
  rebuildSink();
  rebuildTerminal();
  m_hourglass.reset();
}

void SpaceRogueModel::update(float deltaTime) {
  for (JunctionBox &box : m_junctionBoxes) {
    box.update(deltaTime);
  }
  m_sink.update(deltaTime);
  m_hacking.update(deltaTime);
  if (m_hacking.unlocked()) {
    m_terminal.unlocked = true;
    if (!m_hourglass.frozen()) {
      m_hourglass.freeze(); // CHANNEL OPEN — life support secured
    }
  }

  m_hourglass.update(deltaTime);

  // Collapse cancels an open hacking session.
  if (m_hourglass.isCollapsing() || m_hourglass.isDead()) {
    m_hacking.endSession();
  }
}

bool SpaceRogueModel::tryBeginHacking() {
  if (!atTerminal() || m_hacking.sessionOpen()) {
    return false;
  }
  const unsigned seed =
      m_dungeonSeed ^ static_cast<unsigned>(m_terminal.tileX * 73856093u) ^
      static_cast<unsigned>(m_terminal.tileY * 19349663u);
  m_hacking.beginSession(seed);
  if (m_terminal.unlocked) {
    // Keep model flag in sync if dungeon was already cracked.
  }
  return m_hacking.sessionOpen();
}

void SpaceRogueModel::endHacking() {
  m_hacking.endSession();
}

int SpaceRogueModel::forwardDx() const {
  static constexpr int kDx[kFacingCount] = {0, 1, 0, -1};
  return kDx[m_facing & 3];
}

int SpaceRogueModel::forwardDy() const {
  static constexpr int kDy[kFacingCount] = {-1, 0, 1, 0};
  return kDy[m_facing & 3];
}

int SpaceRogueModel::rightDx() const {
  static constexpr int kDx[kFacingCount] = {1, 0, -1, 0};
  return kDx[m_facing & 3];
}

int SpaceRogueModel::rightDy() const {
  static constexpr int kDy[kFacingCount] = {0, 1, 0, -1};
  return kDy[m_facing & 3];
}

bool SpaceRogueModel::tryMoveBy(int dx, int dy) {
  const int nx = m_gridX + dx;
  const int ny = m_gridY + dy;
  if (!m_map.isWalkable(nx, ny)) {
    return false;
  }
  m_gridX = nx;
  m_gridY = ny;
  return true;
}

bool SpaceRogueModel::tryStepForward() {
  return tryMoveBy(forwardDx(), forwardDy());
}

bool SpaceRogueModel::tryStepBackward() {
  return tryMoveBy(-forwardDx(), -forwardDy());
}

bool SpaceRogueModel::tryStrafeLeft() {
  return tryMoveBy(-rightDx(), -rightDy());
}

bool SpaceRogueModel::tryStrafeRight() {
  return tryMoveBy(rightDx(), rightDy());
}

void SpaceRogueModel::turnLeft() {
  m_facing = (m_facing + 3) & 3;
}

void SpaceRogueModel::turnRight() {
  m_facing = (m_facing + 1) & 3;
}

bool SpaceRogueModel::atTerminal() const {
  return m_terminal.valid && m_gridX == m_terminal.tileX &&
         m_gridY == m_terminal.tileY;
}
