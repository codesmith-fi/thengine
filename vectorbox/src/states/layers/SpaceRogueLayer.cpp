#include "SpaceRogueLayer.h"
#include "VectorboxGame.h"
#include "model/DungeonMap.h"
#include "model/HourglassModel.h"
#include "model/SpaceRogueModel.h"
#include "states/SpaceRogueState.h"
#include "thengine/graphics/VectorBatch.h"
#include "thengine/math/Math.h"
#include <algorithm>
#include <cmath>

namespace {

constexpr float kNearZ = 0.08f;
constexpr float kFovY = thengine::math::degToRad(70.0f);
constexpr float kEyeHeight = 0.0f;
constexpr float kCeilingY = 0.55f;
constexpr float kFloorY = -0.55f;
constexpr float kWallThickness = 2.2f;
constexpr float kMaxDrawDepth = 14.0f;
constexpr int kViewRadius = 10;

/** Fusebox panel on the wall (world tile units). */
constexpr float kPanelHalfW = 0.16f;
constexpr float kPanelHalfH = 0.20f;
constexpr float kPanelMidY = -0.02f;
constexpr float kPanelInset = 0.03f; // into the room from the wall face

/** Sink basin / faucet (world tile units). */
constexpr float kSinkHalfW = 0.18f;
constexpr float kSinkHalfH = 0.10f;
constexpr float kSinkMidY = -0.18f;
constexpr float kSinkInset = 0.04f;
constexpr float kSinkDepth = 0.20f;
constexpr float kSinkWaterInset = 0.10f;

const thengine::Color kWallColor(120, 220, 255, 255);
const thengine::Color kDoorColor(80, 160, 200, 180);
const thengine::Color kTerminalColor(255, 200, 80, 255);
const thengine::Color kJunctionColor(255, 190, 70, 255);
const thengine::Color kJunctionInner(220, 140, 40, 220);
const thengine::Color kSinkColor(160, 210, 230, 255);
const thengine::Color kSinkAccent(100, 190, 220, 230);
const thengine::Color kCompassColor(180, 255, 220, 255);
const thengine::Color kMinimapWall(40, 55, 70, 220);
const thengine::Color kMinimapFloor(30, 90, 110, 200);
const thengine::Color kMinimapTerminal(255, 200, 80, 255);
const thengine::Color kMinimapPlayer(255, 120, 160, 255);
const thengine::Color kMinimapFrame(100, 200, 220, 255);
const thengine::Color kMinimapJunction(255, 170, 50, 255);
const thengine::Color kMinimapSink(40, 210, 240, 255);
const thengine::Color kHourglassFrame(220, 200, 140, 255);
const thengine::Color kSandGlow(255, 190, 60, 255);
const thengine::Color kCrtWhite(255, 255, 245, 255);
const thengine::Color kCrtAmber(255, 200, 80, 255);

float hash11(unsigned x) {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  x ^= x >> 16;
  return static_cast<float>(x & 0xFFFFFFu) / static_cast<float>(0xFFFFFFu);
}

} // namespace

SpaceRogueLayer::SpaceRogueLayer(VectorboxGame *game, SpaceRogueState *state)
    : m_game(game), m_state(state) {
  m_camera.setPosition(
      thengine::Vector2(static_cast<float>(WINDOW_WIDTH) * 0.5f,
                        static_cast<float>(WINDOW_HEIGHT) * 0.5f));

  if (m_game) {
    m_bloom = std::make_unique<thengine::PostProcessBloom>(m_game->getRenderer());
    m_bloom->setEnabled(true);
    m_bloom->setThreshold(0.08f);
    m_bloom->setBlurSpread(1.5f);
    m_bloom->setIntensity(1.2f);
  }
}

void SpaceRogueLayer::update(float deltaTime) {
  m_glitchTime += deltaTime;
  if (m_state) {
    m_glitchSeed = static_cast<float>(m_state->model().hourglass().particlesInTopChamber()) *
                       0.017f +
                   1.0f;
  }
}

SpaceRogueLayer::WallPanelCorners
SpaceRogueLayer::panelCorners(int tileX, int tileY, WallFacing facing,
                              float halfW, float halfH, float midY,
                              float inset) {
  WallPanelCorners c;
  const float cx = static_cast<float>(tileX) + 0.5f;
  const float cz = static_cast<float>(tileY) + 0.5f;
  const float yTop = midY + halfH;
  const float yBot = midY - halfH;

  float alongX = 0.0f;
  float alongZ = 0.0f;
  float faceX = cx;
  float faceZ = cz;

  switch (facing) {
  case WallFacing::North:
    alongX = 1.0f;
    faceZ = static_cast<float>(tileY) + inset;
    break;
  case WallFacing::South:
    alongX = -1.0f;
    faceZ = static_cast<float>(tileY) + 1.0f - inset;
    break;
  case WallFacing::West:
    alongZ = -1.0f;
    faceX = static_cast<float>(tileX) + inset;
    break;
  case WallFacing::East:
    alongZ = 1.0f;
    faceX = static_cast<float>(tileX) + 1.0f - inset;
    break;
  }

  const float lx = alongX * halfW;
  const float lz = alongZ * halfW;

  c.tlX = faceX - lx;
  c.tlY = yTop;
  c.tlZ = faceZ - lz;
  c.trX = faceX + lx;
  c.trY = yTop;
  c.trZ = faceZ + lz;
  c.blX = faceX - lx;
  c.blY = yBot;
  c.blZ = faceZ - lz;
  c.brX = faceX + lx;
  c.brY = yBot;
  c.brZ = faceZ + lz;
  return c;
}

SpaceRogueLayer::WallPanelCorners
SpaceRogueLayer::panelCorners(const JunctionPlacement &place) {
  return panelCorners(place.tileX, place.tileY, place.facing, kPanelHalfW,
                      kPanelHalfH, kPanelMidY, kPanelInset);
}

void SpaceRogueLayer::sinkFloorLocalToWorld(const SinkPlacement &place,
                                           float localX, float localY,
                                           float localW, float localH,
                                           float &outX, float &outY,
                                           float &outZ) {
  const float u = std::clamp(localX / localW, 0.0f, 1.0f);
  const float v = std::clamp(localY / localH, 0.0f, 1.0f);
  const float x0 = static_cast<float>(place.tileX);
  const float z0 = static_cast<float>(place.tileY);

  switch (place.facing) {
  case WallFacing::North:
    outX = x0 + u;
    outZ = z0 + v;
    break;
  case WallFacing::South:
    outX = x0 + 1.0f - u;
    outZ = z0 + 1.0f - v;
    break;
  case WallFacing::West:
    outX = x0 + v;
    outZ = z0 + 1.0f - u;
    break;
  case WallFacing::East:
    outX = x0 + 1.0f - v;
    outZ = z0 + u;
    break;
  }
  outY = kFloorY + 0.03f;
}

void SpaceRogueLayer::localToWorld(const WallPanelCorners &c, float u, float v,
                                   float &outX, float &outY, float &outZ) {
  u = std::clamp(u, 0.0f, 1.0f);
  v = std::clamp(v, 0.0f, 1.0f);
  const float topX = c.tlX + (c.trX - c.tlX) * u;
  const float topY = c.tlY + (c.trY - c.tlY) * u;
  const float topZ = c.tlZ + (c.trZ - c.tlZ) * u;
  const float botX = c.blX + (c.brX - c.blX) * u;
  const float botY = c.blY + (c.brY - c.blY) * u;
  const float botZ = c.blZ + (c.brZ - c.blZ) * u;
  outX = topX + (botX - topX) * v;
  outY = topY + (botY - topY) * v;
  outZ = topZ + (botZ - topZ) * v;
}

SpaceRogueLayer::CamPoint SpaceRogueLayer::worldToCamera(float wx, float wy,
                                                         float wz) const {
  CamPoint out;
  if (!m_state) {
    return out;
  }

  const float dx = wx - m_state->cameraX();
  const float dz = wz - m_state->cameraY();
  const float yaw = m_state->cameraYaw();
  // yaw 0 = North (−Z): forward=(sin, -cos)=(0,-1), right=(cos, sin)=(1,0)
  const float fx = std::sin(yaw);
  const float fz = -std::cos(yaw);
  const float rx = std::cos(yaw);
  const float rz = std::sin(yaw);
  out.x = dx * rx + dz * rz;
  out.z = dx * fx + dz * fz;
  out.y = wy - kEyeHeight;
  return out;
}

bool SpaceRogueLayer::projectCamera(const CamPoint &p, thengine::Vector2 &out,
                                    float &depth) const {
  if (p.z < kNearZ) {
    return false;
  }
  const float aspect =
      static_cast<float>(WINDOW_WIDTH) / static_cast<float>(WINDOW_HEIGHT);
  const float fy = 1.0f / std::tan(kFovY * 0.5f);
  const float nx = (p.x / p.z) * (fy / aspect);
  const float ny = (p.y / p.z) * fy;
  out.x = (nx * 0.5f + 0.5f) * static_cast<float>(WINDOW_WIDTH);
  out.y = (1.0f - (ny * 0.5f + 0.5f)) * static_cast<float>(WINDOW_HEIGHT);
  depth = p.z;
  applyVectorGlitch(out, depth);
  return true;
}

void SpaceRogueLayer::applyVectorGlitch(thengine::Vector2 &screen,
                                        float depth) const {
  if (!m_state) {
    return;
  }
  const float urgency = m_state->model().hourglass().urgency();
  if (urgency < 0.05f) {
    return;
  }
  const unsigned h = static_cast<unsigned>(screen.y * 3.0f) ^
                     static_cast<unsigned>(m_glitchTime * 37.0f) ^
                     static_cast<unsigned>(depth * 11.0f);
  const float jx = (hash11(h) - 0.5f) * (2.0f + 14.0f * urgency);
  const float jy = (hash11(h ^ 0xA5A5u) - 0.5f) * (1.0f + 8.0f * urgency);
  // Occasional hard tear.
  if (hash11(h ^ 0x1111u) > 1.0f - 0.12f * urgency) {
    screen.x += (hash11(h ^ 0x2222u) - 0.5f) * 28.0f * urgency;
  }
  screen.x += jx;
  screen.y += jy;
}

bool SpaceRogueLayer::clipAndProject(CamPoint a, CamPoint b,
                                     thengine::Vector2 &sa,
                                     thengine::Vector2 &sb,
                                     float &depth) const {
  if (a.z < kNearZ && b.z < kNearZ) {
    return false;
  }

  if (a.z < kNearZ) {
    const float t = (kNearZ - a.z) / (b.z - a.z);
    a.x = a.x + (b.x - a.x) * t;
    a.y = a.y + (b.y - a.y) * t;
    a.z = kNearZ;
  } else if (b.z < kNearZ) {
    const float t = (kNearZ - b.z) / (a.z - b.z);
    b.x = b.x + (a.x - b.x) * t;
    b.y = b.y + (a.y - b.y) * t;
    b.z = kNearZ;
  }

  float da = 0.0f;
  float db = 0.0f;
  if (!projectCamera(a, sa, da) || !projectCamera(b, sb, db)) {
    return false;
  }
  depth = 0.5f * (da + db);
  return depth < kMaxDrawDepth;
}

thengine::Color SpaceRogueLayer::depthColor(const thengine::Color &base,
                                            float depth) const {
  const float t = std::clamp(1.0f - (depth / kMaxDrawDepth), 0.12f, 1.0f);
  return thengine::Color(
      static_cast<uint8_t>(base.r * t), static_cast<uint8_t>(base.g * t),
      static_cast<uint8_t>(base.b * t),
      static_cast<uint8_t>(std::clamp(base.a * (0.35f + 0.65f * t), 0.0f, 255.0f)));
}

void SpaceRogueLayer::drawWorldLine(thengine::VectorBatch &batch, float ax,
                                    float ay, float az, float bx, float by,
                                    float bz, float thickness,
                                    const thengine::Color &base) const {
  thengine::Vector2 sa;
  thengine::Vector2 sb;
  float depth = 0.0f;
  if (!clipAndProject(worldToCamera(ax, ay, az), worldToCamera(bx, by, bz), sa,
                      sb, depth)) {
    return;
  }
  const float thick =
      std::max(1.0f, thickness * (1.0f - 0.55f * (depth / kMaxDrawDepth)));
  batch.drawLine(sa, sb, thick, depthColor(base, depth));
}

void SpaceRogueLayer::drawWallFace(thengine::VectorBatch &batch, float x0,
                                   float z0, float x1, float z1) const {
  // Quad wireframe: floor edge, ceiling edge, two verticals.
  drawWorldLine(batch, x0, kFloorY, z0, x1, kFloorY, z1, kWallThickness,
                kWallColor);
  drawWorldLine(batch, x0, kCeilingY, z0, x1, kCeilingY, z1, kWallThickness,
                kWallColor);
  drawWorldLine(batch, x0, kFloorY, z0, x0, kCeilingY, z0, kWallThickness,
                kWallColor);
  drawWorldLine(batch, x1, kFloorY, z1, x1, kCeilingY, z1, kWallThickness,
                kWallColor);
}

void SpaceRogueLayer::drawTerminalMarker(thengine::VectorBatch &batch) const {
  if (!m_state) {
    return;
  }
  const auto &map = m_state->model().map();
  for (int y = 0; y < map.height(); ++y) {
    for (int x = 0; x < map.width(); ++x) {
      if (map.at(x, y) != TileType::Terminal) {
        continue;
      }
      const float cx = static_cast<float>(x) + 0.5f;
      const float cz = static_cast<float>(y) + 0.5f;
      const float s = 0.22f;
      // Diamond on the floor + upright stem.
      drawWorldLine(batch, cx - s, kFloorY + 0.02f, cz, cx, kFloorY + 0.02f,
                    cz - s, 2.0f, kTerminalColor);
      drawWorldLine(batch, cx, kFloorY + 0.02f, cz - s, cx + s, kFloorY + 0.02f,
                    cz, 2.0f, kTerminalColor);
      drawWorldLine(batch, cx + s, kFloorY + 0.02f, cz, cx, kFloorY + 0.02f,
                    cz + s, 2.0f, kTerminalColor);
      drawWorldLine(batch, cx, kFloorY + 0.02f, cz + s, cx - s, kFloorY + 0.02f,
                    cz, 2.0f, kTerminalColor);
      drawWorldLine(batch, cx, kFloorY, cz, cx, kFloorY + 0.7f, cz, 2.4f,
                    kTerminalColor);
      drawWorldLine(batch, cx - 0.15f, kFloorY + 0.7f, cz, cx + 0.15f,
                    kFloorY + 0.7f, cz, 2.0f, kTerminalColor);
    }
  }
}

void SpaceRogueLayer::drawDungeonWireframe(thengine::VectorBatch &batch) const {
  if (!m_state) {
    return;
  }
  const auto &map = m_state->model().map();
  const int px = static_cast<int>(std::floor(m_state->cameraX()));
  const int py = static_cast<int>(std::floor(m_state->cameraY()));

  const int x0 = std::max(0, px - kViewRadius);
  const int y0 = std::max(0, py - kViewRadius);
  const int x1 = std::min(map.width() - 1, px + kViewRadius);
  const int y1 = std::min(map.height() - 1, py + kViewRadius);

  // Draw wall faces that border open tiles (player-side faces).
  for (int y = y0; y <= y1; ++y) {
    for (int x = x0; x <= x1; ++x) {
      if (!map.isOpen(x, y)) {
        continue;
      }

      const float fx = static_cast<float>(x);
      const float fz = static_cast<float>(y);

      // North edge (−Y): wall above open cell
      if (map.isWall(x, y - 1)) {
        drawWallFace(batch, fx, fz, fx + 1.0f, fz);
      } else if (map.isOpen(x, y - 1)) {
        // Doorway lintel / sill hints
        drawWorldLine(batch, fx, kCeilingY, fz, fx + 1.0f, kCeilingY, fz, 1.4f,
                      kDoorColor);
        drawWorldLine(batch, fx, kFloorY, fz, fx + 1.0f, kFloorY, fz, 1.4f,
                      kDoorColor);
      }

      // South edge (+Y)
      if (map.isWall(x, y + 1)) {
        drawWallFace(batch, fx, fz + 1.0f, fx + 1.0f, fz + 1.0f);
      } else if (map.isOpen(x, y + 1)) {
        drawWorldLine(batch, fx, kCeilingY, fz + 1.0f, fx + 1.0f, kCeilingY,
                      fz + 1.0f, 1.4f, kDoorColor);
        drawWorldLine(batch, fx, kFloorY, fz + 1.0f, fx + 1.0f, kFloorY,
                      fz + 1.0f, 1.4f, kDoorColor);
      }

      // West edge (−X)
      if (map.isWall(x - 1, y)) {
        drawWallFace(batch, fx, fz, fx, fz + 1.0f);
      } else if (map.isOpen(x - 1, y)) {
        drawWorldLine(batch, fx, kCeilingY, fz, fx, kCeilingY, fz + 1.0f, 1.4f,
                      kDoorColor);
        drawWorldLine(batch, fx, kFloorY, fz, fx, kFloorY, fz + 1.0f, 1.4f,
                      kDoorColor);
      }

      // East edge (+X)
      if (map.isWall(x + 1, y)) {
        drawWallFace(batch, fx + 1.0f, fz, fx + 1.0f, fz + 1.0f);
      } else if (map.isOpen(x + 1, y)) {
        drawWorldLine(batch, fx + 1.0f, kCeilingY, fz, fx + 1.0f, kCeilingY,
                      fz + 1.0f, 1.4f, kDoorColor);
        drawWorldLine(batch, fx + 1.0f, kFloorY, fz, fx + 1.0f, kFloorY,
                      fz + 1.0f, 1.4f, kDoorColor);
      }
    }
  }

  drawTerminalMarker(batch);
  drawJunctionBoxes(batch);
  drawJunctionSparks(batch);
  drawSink(batch);
  drawSinkWater(batch);
}

void SpaceRogueLayer::drawJunctionBoxes(thengine::VectorBatch &batch) const {
  if (!m_state) {
    return;
  }

  for (const JunctionBox &box : m_state->model().junctionBoxes()) {
    const WallPanelCorners c = panelCorners(box.placement);

    // Outer cabinet frame.
    drawWorldLine(batch, c.tlX, c.tlY, c.tlZ, c.trX, c.trY, c.trZ, 2.0f,
                  kJunctionColor);
    drawWorldLine(batch, c.trX, c.trY, c.trZ, c.brX, c.brY, c.brZ, 2.0f,
                  kJunctionColor);
    drawWorldLine(batch, c.brX, c.brY, c.brZ, c.blX, c.blY, c.blZ, 2.0f,
                  kJunctionColor);
    drawWorldLine(batch, c.blX, c.blY, c.blZ, c.tlX, c.tlY, c.tlZ, 2.0f,
                  kJunctionColor);

    // Door seam (vertical).
    float mx0, my0, mz0, mx1, my1, mz1;
    localToWorld(c, 0.55f, 0.0f, mx0, my0, mz0);
    localToWorld(c, 0.55f, 1.0f, mx1, my1, mz1);
    drawWorldLine(batch, mx0, my0, mz0, mx1, my1, mz1, 1.4f, kJunctionInner);

    // Internal breaker / bus bars.
    for (float u : {0.18f, 0.32f, 0.72f, 0.86f}) {
      float ax, ay, az, bx, by, bz;
      localToWorld(c, u, 0.18f, ax, ay, az);
      localToWorld(c, u, 0.82f, bx, by, bz);
      drawWorldLine(batch, ax, ay, az, bx, by, bz, 1.2f, kJunctionInner);
    }
    float hx0, hy0, hz0, hx1, hy1, hz1;
    localToWorld(c, 0.12f, 0.42f, hx0, hy0, hz0);
    localToWorld(c, 0.48f, 0.42f, hx1, hy1, hz1);
    drawWorldLine(batch, hx0, hy0, hz0, hx1, hy1, hz1, 1.2f, kJunctionInner);
  }
}

void SpaceRogueLayer::drawJunctionSparks(thengine::VectorBatch &batch) const {
  if (!m_state) {
    return;
  }

  const float invW = 1.0f / JunctionBox::kLocalWidth;
  const float invH = 1.0f / JunctionBox::kLocalHeight;

  for (const JunctionBox &box : m_state->model().junctionBoxes()) {
    const WallPanelCorners corners = panelCorners(box.placement);
    for (const thengine::Particle &p : box.fluid.particles) {
      const float u = p.position.x * invW;
      const float v = p.position.y * invH;
      float wx, wy, wz;
      localToWorld(corners, u, v, wx, wy, wz);

      thengine::Vector2 screen;
      float depth = 0.0f;
      if (!projectCamera(worldToCamera(wx, wy, wz), screen, depth)) {
        continue;
      }
      if (depth > kMaxDrawDepth) {
        continue;
      }

      const float size =
          std::max(1.5f, p.radius * 2.4f * (1.0f - 0.45f * (depth / kMaxDrawDepth)));
      batch.drawParticle(screen, size, depthColor(p.color, depth));
    }
  }
}

void SpaceRogueLayer::drawSink(thengine::VectorBatch &batch) const {
  if (!m_state || !m_state->model().sink().active()) {
    return;
  }

  const SinkPlacement &place = m_state->model().sink().placement;
  const WallPanelCorners back = panelCorners(
      place.tileX, place.tileY, place.facing, kSinkHalfW, kSinkHalfH, kSinkMidY,
      kSinkInset);
  const WallPanelCorners front = panelCorners(
      place.tileX, place.tileY, place.facing, kSinkHalfW, kSinkHalfH, kSinkMidY,
      kSinkInset + kSinkDepth);

  auto edge = [&](float ax, float ay, float az, float bx, float by, float bz,
                  float thick, const thengine::Color &col) {
    drawWorldLine(batch, ax, ay, az, bx, by, bz, thick, col);
  };

  // Open basin box: back rim, front rim, side rails, bottom front lip.
  edge(back.tlX, back.tlY, back.tlZ, back.trX, back.trY, back.trZ, 2.0f,
       kSinkColor);
  edge(back.blX, back.blY, back.blZ, back.brX, back.brY, back.brZ, 2.0f,
       kSinkColor);
  edge(back.tlX, back.tlY, back.tlZ, back.blX, back.blY, back.blZ, 1.8f,
       kSinkColor);
  edge(back.trX, back.trY, back.trZ, back.brX, back.brY, back.brZ, 1.8f,
       kSinkColor);

  edge(front.tlX, front.tlY, front.tlZ, front.trX, front.trY, front.trZ, 2.0f,
       kSinkColor);
  edge(front.blX, front.blY, front.blZ, front.brX, front.brY, front.brZ, 2.0f,
       kSinkColor);
  edge(front.tlX, front.tlY, front.tlZ, front.blX, front.blY, front.blZ, 1.8f,
       kSinkColor);
  edge(front.trX, front.trY, front.trZ, front.brX, front.brY, front.brZ, 1.8f,
       kSinkColor);

  edge(back.tlX, back.tlY, back.tlZ, front.tlX, front.tlY, front.tlZ, 1.6f,
       kSinkAccent);
  edge(back.trX, back.trY, back.trZ, front.trX, front.trY, front.trZ, 1.6f,
       kSinkAccent);
  edge(back.blX, back.blY, back.blZ, front.blX, front.blY, front.blZ, 1.6f,
       kSinkAccent);
  edge(back.brX, back.brY, back.brZ, front.brX, front.brY, front.brZ, 1.6f,
       kSinkAccent);

  // Hook faucet above the basin center.
  const float wallMidX = 0.5f * (back.tlX + back.trX);
  const float wallMidY = back.tlY + 0.16f;
  const float wallMidZ = 0.5f * (back.tlZ + back.trZ);
  const float spoutX = 0.5f * (front.tlX + front.trX);
  const float spoutY = front.tlY + 0.10f;
  const float spoutZ = 0.5f * (front.tlZ + front.trZ);
  const float tipY = front.tlY - 0.02f;

  edge(wallMidX, wallMidY, wallMidZ, spoutX, spoutY, spoutZ, 2.2f, kSinkAccent);
  edge(spoutX, spoutY, spoutZ, spoutX, tipY, spoutZ, 2.0f, kSinkAccent);
}

void SpaceRogueLayer::drawSinkWater(thengine::VectorBatch &batch) const {
  if (!m_state || !m_state->model().sink().active()) {
    return;
  }

  const SinkFixture &sink = m_state->model().sink();
  const WallPanelCorners waterPlane = panelCorners(
      sink.placement.tileX, sink.placement.tileY, sink.placement.facing,
      kSinkHalfW * 0.92f, kSinkHalfH * 1.35f, kSinkMidY + 0.04f,
      kSinkWaterInset);

  const float invBW = 1.0f / SinkFixture::kBasinWidth;
  const float invBH = 1.0f / SinkFixture::kBasinHeight;

  for (const thengine::Particle &p : sink.basin.particles) {
    const float u = p.position.x * invBW;
    const float v = p.position.y * invBH;
    float wx, wy, wz;
    localToWorld(waterPlane, u, v, wx, wy, wz);

    thengine::Vector2 screen;
    float depth = 0.0f;
    if (!projectCamera(worldToCamera(wx, wy, wz), screen, depth) ||
        depth > kMaxDrawDepth) {
      continue;
    }
    const float size =
        std::max(1.8f, p.radius * 2.2f * (1.0f - 0.4f * (depth / kMaxDrawDepth)));
    batch.drawParticle(screen, size, depthColor(p.color, depth));
  }

  for (const thengine::Particle &p : sink.floor.particles) {
    float wx = 0.0f;
    float wy = 0.0f;
    float wz = 0.0f;
    sinkFloorLocalToWorld(sink.placement, p.position.x, p.position.y,
                          SinkFixture::kFloorWidth, SinkFixture::kFloorHeight, wx,
                          wy, wz);

    thengine::Vector2 screen;
    float depth = 0.0f;
    if (!projectCamera(worldToCamera(wx, wy, wz), screen, depth) ||
        depth > kMaxDrawDepth) {
      continue;
    }
    const float size =
        std::max(2.0f, p.radius * 2.6f * (1.0f - 0.35f * (depth / kMaxDrawDepth)));
    batch.drawParticle(screen, size, depthColor(p.color, depth));
  }
}

void SpaceRogueLayer::drawCompass(thengine::VectorBatch &batch) const {
  if (!m_state) {
    return;
  }

  const thengine::Vector2 center(72.0f,
                                 static_cast<float>(WINDOW_HEIGHT) - 72.0f);
  const float radius = 36.0f;
  batch.drawCircle(center, radius, 2.0f, kCompassColor, 40);

  const float yaw = m_state->cameraYaw();
  // Needle points the way the player faces (screen-up = facing).
  const float nx = std::sin(yaw);
  const float ny = -std::cos(yaw);
  const thengine::Vector2 tip(center.x + nx * (radius - 6.0f),
                              center.y + ny * (radius - 6.0f));
  const thengine::Vector2 tail(center.x - nx * (radius * 0.35f),
                               center.y - ny * (radius * 0.35f));
  batch.drawLine(tail, tip, 2.5f, kCompassColor);

  // Cardinal labels relative to world (rotate with yaw so N stays north).
  const char *labels[4] = {"N", "E", "S", "W"};
  for (int i = 0; i < 4; ++i) {
    const float a = static_cast<float>(i) * thengine::math::degToRad(90.0f);
    const float wx = std::sin(a);
    const float wy = -std::cos(a);
    // Rotate world cardinal into screen by -yaw
    const float sx = wx * std::cos(yaw) + wy * std::sin(yaw);
    const float sy = -wx * std::sin(yaw) + wy * std::cos(yaw);
    const thengine::Vector2 lp(center.x + sx * (radius + 14.0f) - 5.0f,
                               center.y + sy * (radius + 14.0f) - 8.0f);
    batch.drawVectorText(labels[i], lp, 10.0f, kCompassColor, 1.2f, true);
  }
}

void SpaceRogueLayer::drawMinimap(thengine::VectorBatch &batch) const {
  if (!m_state) {
    return;
  }
  const auto &map = m_state->model().map();
  const float cell = 5.0f;
  const float pad = 16.0f;
  const float mapW = static_cast<float>(map.width()) * cell;
  const float mapH = static_cast<float>(map.height()) * cell;
  const float originX = static_cast<float>(WINDOW_WIDTH) - pad - mapW;
  const float originY = static_cast<float>(WINDOW_HEIGHT) - pad - mapH;

  batch.fillRect(thengine::Vector2(originX - 4.0f, originY - 4.0f),
                 thengine::Vector2(originX + mapW + 4.0f, originY + mapH + 4.0f),
                 thengine::Color(8, 10, 16, 200));
  batch.drawRect(thengine::Vector2(originX - 4.0f, originY - 4.0f),
                 thengine::Vector2(originX + mapW + 4.0f, originY + mapH + 4.0f),
                 1.5f, kMinimapFrame);

  for (int y = 0; y < map.height(); ++y) {
    for (int x = 0; x < map.width(); ++x) {
      const float x0 = originX + static_cast<float>(x) * cell;
      const float y0 = originY + static_cast<float>(y) * cell;
      const TileType t = map.at(x, y);
      if (t == TileType::Wall) {
        batch.fillRect(thengine::Vector2(x0, y0),
                       thengine::Vector2(x0 + cell, y0 + cell), kMinimapWall);
      } else if (t == TileType::Terminal) {
        batch.fillRect(thengine::Vector2(x0, y0),
                       thengine::Vector2(x0 + cell, y0 + cell),
                       kMinimapTerminal);
      } else {
        batch.fillRect(thengine::Vector2(x0, y0),
                       thengine::Vector2(x0 + cell, y0 + cell), kMinimapFloor);
      }
    }
  }

  for (const JunctionBox &box : m_state->model().junctionBoxes()) {
    const float jx =
        originX + (static_cast<float>(box.placement.tileX) + 0.5f) * cell;
    const float jy =
        originY + (static_cast<float>(box.placement.tileY) + 0.5f) * cell;
    batch.drawParticle(thengine::Vector2(jx, jy), 3.0f, kMinimapJunction);
  }

  if (m_state->model().sink().active()) {
    const SinkPlacement &s = m_state->model().sink().placement;
    const float sx = originX + (static_cast<float>(s.tileX) + 0.5f) * cell;
    const float sy = originY + (static_cast<float>(s.tileY) + 0.5f) * cell;
    batch.drawParticle(thengine::Vector2(sx, sy), 3.5f, kMinimapSink);
  }

  const float px =
      originX + m_state->cameraX() * cell;
  const float py =
      originY + m_state->cameraY() * cell;
  const float yaw = m_state->cameraYaw();
  const float fx = std::sin(yaw);
  const float fy = -std::cos(yaw); // screen Y grows downward; north is up
  const thengine::Vector2 tip(px + fx * 7.0f, py + fy * 7.0f);
  const thengine::Vector2 left(px - fx * 3.0f - fy * 3.5f,
                               py - fy * 3.0f + fx * 3.5f);
  const thengine::Vector2 right(px - fx * 3.0f + fy * 3.5f,
                                py - fy * 3.0f - fx * 3.5f);
  batch.drawLine(tip, left, 2.0f, kMinimapPlayer);
  batch.drawLine(tip, right, 2.0f, kMinimapPlayer);
  batch.drawLine(left, right, 1.5f, kMinimapPlayer);
}

void SpaceRogueLayer::drawHourglass(thengine::VectorBatch &batch) const {
  if (!m_state) {
    return;
  }
  const HourglassModel &hg = m_state->model().hourglass();
  const float ox = static_cast<float>(WINDOW_WIDTH) - 118.0f;
  const float oy = 56.0f;
  const float scaleX = 86.0f / HourglassModel::kLocalWidth;
  const float scaleY = 150.0f / HourglassModel::kLocalHeight;

  auto toScreen = [&](float lx, float ly) {
    return thengine::Vector2(ox + lx * scaleX, oy + ly * scaleY);
  };

  // Wire silhouette sampled from the same trapezoid profile as physics.
  const float w = HourglassModel::kLocalWidth;
  const float h = HourglassModel::kLocalHeight;
  const float midX = w * 0.5f;
  const float th = HourglassModel::throatHalfWidth();
  const float nh = HourglassModel::neckHalfHeight();
  const float neckTop = HourglassModel::kThroatY - nh;
  const float neckBot = HourglassModel::kThroatY + nh;
  const float topHalf = HourglassModel::upperInnerHalfWidth(4.0f);
  const float botHalf = HourglassModel::lowerInnerHalfWidth(h - 4.0f);
  const std::vector<thengine::Vector2> outline = {
      toScreen(midX - topHalf, 4.0f),
      toScreen(midX + topHalf, 4.0f),
      toScreen(midX + th, neckTop),
      toScreen(midX + th, neckBot),
      toScreen(midX + botHalf, h - 4.0f),
      toScreen(midX - botHalf, h - 4.0f),
      toScreen(midX - th, neckBot),
      toScreen(midX - th, neckTop),
  };
  batch.drawPolyline(outline, 2.0f, kHourglassFrame, true);

  // Round grains: draw radius is larger than physics radius so contacts
  // stay loose while the HUD still reads as solid dots.
  for (const auto &p : hg.fluid().particles) {
    const thengine::Vector2 sp = toScreen(p.position.x, p.position.y);
    const float drawR =
        HourglassModel::kSandDrawRadius *
        (p.radius / std::max(hg.fluid().particleRadius, 0.01f));
    const float r = std::max(1.3f, drawR * scaleX);
    batch.drawCircle(sp, r, 1.15f, kSandGlow, 6);
  }

  // Tiny life readout under the glass.
  const float life = hg.lifeRatio();
  batch.drawRect(thengine::Vector2(ox, oy + h * scaleY + 8.0f),
                 thengine::Vector2(ox + w * scaleX, oy + h * scaleY + 16.0f),
                 1.2f, kHourglassFrame);
  batch.fillRect(
      thengine::Vector2(ox + 2.0f, oy + h * scaleY + 10.0f),
      thengine::Vector2(ox + 2.0f + (w * scaleX - 4.0f) * life,
                        oy + h * scaleY + 14.0f),
      thengine::Color(255, 180, 60, 200));
}

void SpaceRogueLayer::renderPlayfield(thengine::VectorBatch &batch) {
  drawDungeonWireframe(batch);
  drawCompass(batch);
  drawMinimap(batch);
  drawHourglass(batch);
}

void SpaceRogueLayer::renderCrtCollapse(thengine::VectorBatch &batch) const {
  if (!m_state) {
    return;
  }
  const HourglassModel &hg = m_state->model().hourglass();
  const float t = hg.collapseElapsed();
  const float cx = static_cast<float>(WINDOW_WIDTH) * 0.5f;
  const float cy = static_cast<float>(WINDOW_HEIGHT) * 0.5f;

  // Full blackout plate.
  batch.fillRect(thengine::Vector2(0.0f, 0.0f),
                 thengine::Vector2(static_cast<float>(WINDOW_WIDTH),
                                   static_cast<float>(WINDOW_HEIGHT)),
                 thengine::Color(0, 0, 0, 255));

  if (hg.phase() == LifeSupportPhase::Dead ||
      t >= HourglassModel::kCollapseFadeEnd) {
    batch.drawVectorText("SIGNAL LOST // LIFE SUPPORT COLLAPSED",
                         thengine::Vector2(cx - 310.0f, cy - 24.0f), 16.0f,
                         kCrtAmber, 1.25f, true);
    batch.drawVectorText("[R] RESTART DIVE",
                         thengine::Vector2(cx - 120.0f, cy + 18.0f), 14.0f,
                         kSandGlow, 1.2f, true);
    return;
  }

  if (t < HourglassModel::kCollapseVerticalEnd) {
    // Vertical squash → bright horizontal beam.
    const float u = t / HourglassModel::kCollapseVerticalEnd;
    const float halfH =
        std::max(1.5f, static_cast<float>(WINDOW_HEIGHT) * 0.5f * (1.0f - u));
    batch.fillRect(thengine::Vector2(0.0f, cy - halfH),
                   thengine::Vector2(static_cast<float>(WINDOW_WIDTH),
                                     cy + halfH),
                   kCrtWhite);
    return;
  }

  if (t < HourglassModel::kCollapseHorizontalEnd) {
    // Horizontal shrink → white point.
    const float u = (t - HourglassModel::kCollapseVerticalEnd) /
                    (HourglassModel::kCollapseHorizontalEnd -
                     HourglassModel::kCollapseVerticalEnd);
    const float halfW =
        std::max(1.5f, static_cast<float>(WINDOW_WIDTH) * 0.5f * (1.0f - u));
    batch.fillRect(thengine::Vector2(cx - halfW, cy - 1.5f),
                   thengine::Vector2(cx + halfW, cy + 1.5f), kCrtWhite);
    return;
  }

  // Fade the residual point.
  const float u = (t - HourglassModel::kCollapseHorizontalEnd) /
                  (HourglassModel::kCollapseFadeEnd -
                   HourglassModel::kCollapseHorizontalEnd);
  const float alpha = std::clamp(1.0f - u, 0.0f, 1.0f);
  const uint8_t a = static_cast<uint8_t>(255.0f * alpha);
  batch.drawParticle(thengine::Vector2(cx, cy), 3.0f + 4.0f * alpha,
                     thengine::Color(255, 255, 240, a));
}

void SpaceRogueLayer::render() {
  if (!m_game || !m_game->m_vectorBatch || !m_state) {
    return;
  }

  const bool collapsing = m_state->model().isLifeSupportDown();
  auto &batch = *m_game->m_vectorBatch;

  if (collapsing) {
    batch.begin(m_camera);
    renderCrtCollapse(batch);
    batch.end();
    return;
  }

  if (m_bloom) {
    const float urgency = m_state->model().hourglass().urgency();
    m_bloom->setMatrixGlitch(urgency, m_glitchTime, m_glitchSeed);
    m_bloom->begin();
  }

  batch.begin(m_camera);
  renderPlayfield(batch);
  batch.end();

  if (m_bloom) {
    m_bloom->end();
  }
}
