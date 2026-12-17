#include "BubbleLayer.h"
#include "VectorboxGame.h"
#include "thengine/DebugLogger.h"
#include "thengine/Input.h"
#include "thengine/audio/AudioManager.h"
#include "thengine/graphics/VectorBatch.h"
#include "thengine/physics/Collision2D.h"
#include "thengine/primitives/Color.h"
#include "thengine/primitives/Vector2.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <queue>
#include <random>

namespace {

constexpr float kBubbleRadius = 20.0f;
constexpr float kGravity = 980.0f;
constexpr float kDamping = 0.992f;
constexpr int kSolverIterations = 4;
constexpr float kSleepSpeed = 12.0f;
constexpr float kSleepTime = 0.45f;
constexpr float kNeighborSlack = 2.0f;
constexpr int kMinCluster = 3;
constexpr int kInitialMin = 120;
constexpr int kInitialMax = 160;
constexpr float kWakeRadius = 90.0f;
constexpr float kImplosionForce = 300.0f;
constexpr float kImplosionRadius = 150.0f;
constexpr int kWarpCols = 40;
constexpr int kWarpRows = 25;
constexpr float kWallThickness = 40.0f;
constexpr float kFunnelLipHeight = 100.0f;
constexpr uint8_t kGlenzAlpha = 70;

std::mt19937 &rng() {
  static std::mt19937 gen{std::random_device{}()};
  return gen;
}

float randFloat(float lo, float hi) {
  std::uniform_real_distribution<float> dist(lo, hi);
  return dist(rng());
}

int randInt(int lo, int hiInclusive) {
  std::uniform_int_distribution<int> dist(lo, hiInclusive);
  return dist(rng());
}

float panAtX(float worldX) {
  return thengine::audio::AudioManager::worldToPan(
      worldX, 0.0f, static_cast<float>(WINDOW_WIDTH));
}

} // namespace

BubbleLayer::BubbleLayer(VectorboxGame *game) : m_game(game) {
  m_camera.setPosition(
      thengine::Vector2(static_cast<float>(WINDOW_WIDTH) * 0.5f,
                        static_cast<float>(WINDOW_HEIGHT) * 0.5f));
  m_camera.setZoom(1.0f);
  m_camera.setRotation(0.0f);

  if (m_game) {
    m_bloom = std::make_unique<thengine::PostProcessBloom>(m_game->getRenderer());
    m_bloom->setEnabled(true);
    m_bloom->setThreshold(0.08f);
    m_bloom->setBlurSpread(1.6f);
    m_bloom->setIntensity(1.25f);
  }

  resetField();
}

float BubbleLayer::spawnXMin(float radius) const {
  return m_jarLeft + radius * 2.0f;
}

float BubbleLayer::spawnXMax(float radius) const {
  return m_jarRight - radius * 2.0f;
}

void BubbleLayer::resetField() {
  const float w = static_cast<float>(WINDOW_WIDTH);
  const float h = static_cast<float>(WINDOW_HEIGHT);

  // Open-top jar / trough: left, right, bottom slabs; mouth open at top.
  constexpr float jarLeft = 280.0f;
  constexpr float jarRight = 1000.0f;
  constexpr float jarBottom = 700.0f;
  constexpr float jarTop = 220.0f;
  constexpr float jarFloor = 40.0f;

  m_jarLeft = jarLeft;
  m_jarRight = jarRight;
  m_jarInner = thengine::Rectangle(jarLeft, jarTop, jarRight - jarLeft,
                                   jarBottom - jarTop);
  // Mouth spawn band: X clamped to [jarLeft+r*2, jarRight-r*2] so centers
  // stay strictly inside the jar mouth (also used by continuous respawns).
  m_mouthMin = thengine::Vector2(spawnXMin(kBubbleRadius), jarTop - 80.0f);
  m_mouthMax = thengine::Vector2(spawnXMax(kBubbleRadius), jarTop - 10.0f);

  m_walls = {
      // Left wall
      thengine::Rectangle(jarLeft - kWallThickness, jarTop, kWallThickness,
                          jarBottom - jarTop + jarFloor),
      // Right wall
      thengine::Rectangle(jarRight, jarTop, kWallThickness,
                          jarBottom - jarTop + jarFloor),
      // Bottom floor
      thengine::Rectangle(jarLeft - kWallThickness, jarBottom,
                          jarRight - jarLeft + 2.0f * kWallThickness, jarFloor),
      // Funnel lips above the mouth so balls can't drift out while falling in.
      thengine::Rectangle(jarLeft - kWallThickness, jarTop - kFunnelLipHeight,
                          kWallThickness, kFunnelLipHeight),
      thengine::Rectangle(jarRight, jarTop - kFunnelLipHeight, kWallThickness,
                          kFunnelLipHeight),
  };

  constexpr float kGridPad = 48.0f;
  m_warpGrid.rebuild(thengine::Vector2(-kGridPad, -kGridPad),
                     thengine::Vector2(w + 2.0f * kGridPad, h + 2.0f * kGridPad),
                     kWarpCols, kWarpRows);

  m_bubbles.clear();
  spawnInitialBubbles(randInt(kInitialMin, kInitialMax));
  LOG_INFO() << "DreamBlast: spawned " << m_bubbles.size() << " bubbles";
}

void BubbleLayer::spawnInitialBubbles(int count) {
  m_bubbles.reserve(static_cast<std::size_t>(count));
  for (int i = 0; i < count; ++i) {
    Bubble b;
    b.radius = kBubbleRadius;
    b.colorType = randInt(0, 3);
    const float xMin = spawnXMin(b.radius);
    const float xMax = spawnXMax(b.radius);
    b.position = thengine::Vector2(
        randFloat(xMin, xMax),
        randFloat(m_mouthMin.y - 220.0f, m_mouthMax.y));
    b.oldPosition = b.position;
    b.velocity = thengine::Vector2(randFloat(-40.0f, 40.0f), randFloat(0.0f, 40.0f));
    b.sleeping = false;
    b.sleepTimer = 0.0f;
    b.markedForRemoval = false;
    m_bubbles.push_back(b);
  }
}

void BubbleLayer::spawnReplacement(int colorType) {
  Bubble b;
  b.radius = kBubbleRadius;
  b.colorType = (colorType >= 0 && colorType <= 3) ? colorType : randInt(0, 3);
  const float xMin = spawnXMin(b.radius);
  const float xMax = spawnXMax(b.radius);
  b.position = thengine::Vector2(randFloat(xMin, xMax),
                                 randFloat(m_mouthMin.y, m_mouthMax.y));
  b.oldPosition = b.position;
  b.velocity = thengine::Vector2(randFloat(-30.0f, 30.0f), randFloat(10.0f, 60.0f));
  b.sleeping = false;
  b.sleepTimer = 0.0f;
  b.markedForRemoval = false;
  m_bubbles.push_back(b);
}

thengine::Color BubbleLayer::colorForType(int colorType) {
  switch (colorType) {
  case 0:
    return thengine::Color(40, 230, 255, kGlenzAlpha); // cyan
  case 1:
    return thengine::Color(255, 60, 200, kGlenzAlpha); // magenta
  case 2:
    return thengine::Color(255, 230, 60, kGlenzAlpha); // yellow
  default:
    return thengine::Color(80, 255, 120, kGlenzAlpha); // green
  }
}

thengine::Color BubbleLayer::rimForType(int colorType) {
  switch (colorType) {
  case 0:
    return thengine::Color(120, 255, 255, 255);
  case 1:
    return thengine::Color(255, 140, 240, 255);
  case 2:
    return thengine::Color(255, 250, 160, 255);
  default:
    return thengine::Color(160, 255, 180, 255);
  }
}

void BubbleLayer::integrate(float deltaTime) {
  const float dt = std::clamp(deltaTime, 0.0f, 0.033f);
  const float dt2 = dt * dt;

  for (auto &b : m_bubbles) {
    if (b.markedForRemoval || b.sleeping) {
      continue;
    }
    // Verlet: x' = x + (x - x_old)*damp + a*dt^2
    thengine::Vector2 disp = (b.position - b.oldPosition) * kDamping;
    b.oldPosition = b.position;
    b.position += disp;
    b.position.y += kGravity * dt2;
    b.velocity = (b.position - b.oldPosition) / std::max(dt, 1.0e-4f);
  }
}

void BubbleLayer::resolveCollisions() {
  const float minDist = 2.0f * kBubbleRadius;
  const float minDistSq = minDist * minDist;

  for (int iter = 0; iter < kSolverIterations; ++iter) {
    for (std::size_t i = 0; i < m_bubbles.size(); ++i) {
      Bubble &a = m_bubbles[i];
      if (a.markedForRemoval) {
        continue;
      }
      for (std::size_t j = i + 1; j < m_bubbles.size(); ++j) {
        Bubble &b = m_bubbles[j];
        if (b.markedForRemoval) {
          continue;
        }
        thengine::Vector2 delta = b.position - a.position;
        const float distSq = delta.x * delta.x + delta.y * delta.y;
        if (distSq >= minDistSq || distSq < 1.0e-8f) {
          continue;
        }
        const float dist = std::sqrt(distSq);
        const thengine::Vector2 n = delta / dist;
        const float overlap = minDist - dist;
        const float half = overlap * 0.5f;

        if (a.sleeping && b.sleeping) {
          a.sleeping = false;
          b.sleeping = false;
          a.sleepTimer = 0.0f;
          b.sleepTimer = 0.0f;
        }

        if (!a.sleeping && !b.sleeping) {
          a.position -= n * half;
          b.position += n * half;
        } else if (a.sleeping) {
          b.position += n * overlap;
          a.sleeping = false;
          a.sleepTimer = 0.0f;
        } else {
          a.position -= n * overlap;
          b.sleeping = false;
          b.sleepTimer = 0.0f;
        }
      }
    }
  }
}

void BubbleLayer::resolveWalls() {
  for (auto &b : m_bubbles) {
    if (b.markedForRemoval) {
      continue;
    }
    for (const auto &wall : m_walls) {
      thengine::Vector2 normal;
      float depth = 0.0f;
      if (thengine::Collision2D::checkCircleAABB(b.position, b.radius, wall,
                                                normal, depth)) {
        b.position += normal * depth;
        // Reflect Verlet displacement along the wall normal.
        thengine::Vector2 disp = b.position - b.oldPosition;
        const float vn = disp.x * normal.x + disp.y * normal.y;
        if (vn < 0.0f) {
          disp -= normal * (vn * 1.4f);
          b.oldPosition = b.position - disp * 0.55f;
        }
        if (b.sleeping) {
          b.sleeping = false;
          b.sleepTimer = 0.0f;
        }
      }
    }
  }
}

void BubbleLayer::updateSleep(float deltaTime) {
  for (auto &b : m_bubbles) {
    if (b.markedForRemoval || b.sleeping) {
      continue;
    }
    const float speed = b.velocity.length();
    if (speed < kSleepSpeed) {
      b.sleepTimer += deltaTime;
      if (b.sleepTimer >= kSleepTime) {
        b.sleeping = true;
        b.oldPosition = b.position;
        b.velocity = thengine::Vector2(0.0f, 0.0f);
      }
    } else {
      b.sleepTimer = 0.0f;
    }
  }
}

int BubbleLayer::hitTest(thengine::Vector2 point) const {
  int best = -1;
  float bestDistSq = 1.0e12f;
  for (std::size_t i = 0; i < m_bubbles.size(); ++i) {
    const Bubble &b = m_bubbles[i];
    if (b.markedForRemoval) {
      continue;
    }
    const thengine::Vector2 d = point - b.position;
    const float distSq = d.x * d.x + d.y * d.y;
    const float r = b.radius;
    if (distSq <= r * r && distSq < bestDistSq) {
      bestDistSq = distSq;
      best = static_cast<int>(i);
    }
  }
  return best;
}

std::vector<int> BubbleLayer::floodFill(int startIndex) const {
  std::vector<int> cluster;
  if (startIndex < 0 || startIndex >= static_cast<int>(m_bubbles.size())) {
    return cluster;
  }
  const int color = m_bubbles[static_cast<std::size_t>(startIndex)].colorType;
  const float linkDist = 2.0f * kBubbleRadius + kNeighborSlack;
  const float linkDistSq = linkDist * linkDist;

  std::vector<char> visited(m_bubbles.size(), 0);
  std::queue<int> q;
  q.push(startIndex);
  visited[static_cast<std::size_t>(startIndex)] = 1;

  while (!q.empty()) {
    const int idx = q.front();
    q.pop();
    cluster.push_back(idx);
    const thengine::Vector2 &pi = m_bubbles[static_cast<std::size_t>(idx)].position;
    for (std::size_t j = 0; j < m_bubbles.size(); ++j) {
      if (visited[j] || m_bubbles[j].markedForRemoval) {
        continue;
      }
      if (m_bubbles[j].colorType != color) {
        continue;
      }
      const thengine::Vector2 d = m_bubbles[j].position - pi;
      if (d.x * d.x + d.y * d.y < linkDistSq) {
        visited[j] = 1;
        q.push(static_cast<int>(j));
      }
    }
  }
  return cluster;
}

void BubbleLayer::wakeNearby(thengine::Vector2 center, float radius) {
  const float rSq = radius * radius;
  for (auto &b : m_bubbles) {
    if (b.markedForRemoval || !b.sleeping) {
      continue;
    }
    const thengine::Vector2 d = b.position - center;
    if (d.x * d.x + d.y * d.y <= rSq) {
      b.sleeping = false;
      b.sleepTimer = 0.0f;
    }
  }
}

void BubbleLayer::blastCluster(const std::vector<int> &indices) {
  if (indices.size() < static_cast<std::size_t>(kMinCluster)) {
    return;
  }

  thengine::Vector2 centroid(0.0f, 0.0f);
  for (int idx : indices) {
    centroid += m_bubbles[static_cast<std::size_t>(idx)].position;
    m_bubbles[static_cast<std::size_t>(idx)].markedForRemoval = true;
  }
  centroid /= static_cast<float>(indices.size());

  m_warpGrid.applyImplosion(centroid, kImplosionForce, kImplosionRadius);

  if (m_game) {
    const float pitch =
        0.85f + 0.08f * static_cast<float>(std::min(indices.size(), std::size_t{12}));
    m_game->getAudio().playPop(pitch, panAtX(centroid.x));
  }

  wakeNearby(centroid, kWakeRadius);

  // Spawn replacements from the jar mouth (random colors keep the field lively).
  for (std::size_t i = 0; i < indices.size(); ++i) {
    spawnReplacement(randInt(0, 3));
  }

  m_bubbles.erase(std::remove_if(m_bubbles.begin(), m_bubbles.end(),
                                 [](const Bubble &b) {
                                   return b.markedForRemoval;
                                 }),
                  m_bubbles.end());
}

void BubbleLayer::handleClick() {
  if (!thengine::Input::isMouseButtonJustPressed(thengine::MouseButton::Left)) {
    return;
  }
  float mx = 0.0f;
  float my = 0.0f;
  thengine::Input::getMousePosition(&mx, &my);
  const int hit = hitTest(thengine::Vector2(mx, my));
  if (hit < 0) {
    return;
  }
  const std::vector<int> cluster = floodFill(hit);
  if (cluster.size() >= static_cast<std::size_t>(kMinCluster)) {
    blastCluster(cluster);
  }
}

void BubbleLayer::update(float deltaTime) {
  if (!m_game) {
    return;
  }
  m_time += deltaTime;
  handleClick();
  integrate(deltaTime);
  resolveCollisions();
  resolveWalls();
  updateSleep(deltaTime);
  m_warpGrid.update(deltaTime);
}

void BubbleLayer::drawJar(thengine::VectorBatch &batch) const {
  const thengine::Color wallColor(70, 160, 220, 255);
  const float thick = 4.0f;
  for (const auto &wall : m_walls) {
    batch.drawRect(thengine::Vector2(wall.x, wall.y),
                   thengine::Vector2(wall.x + wall.width, wall.y + wall.height),
                   thick, wallColor);
  }
  // Soft mouth lip line
  batch.drawLine(thengine::Vector2(m_jarInner.x, m_jarInner.y),
                 thengine::Vector2(m_jarInner.x + m_jarInner.width, m_jarInner.y),
                 2.0f, thengine::Color(100, 200, 255, 180));
}

void BubbleLayer::drawBubble(thengine::VectorBatch &batch, const Bubble &b) const {
  const thengine::Color fill = colorForType(b.colorType);
  const thengine::Color rim = rimForType(b.colorType);
  thengine::Color core = rim;
  core.a = 200;

  batch.fillCircle(b.position, b.radius, fill, 28);
  batch.fillCircle(b.position, b.radius * 0.42f, core, 20);
  batch.drawCircle(b.position, b.radius, 2.5f, rim, 32);
  // Specular arc (Glenz rim highlight)
  batch.drawArc(b.position, b.radius * 0.78f, -2.2f, -0.6f, 1.8f,
                thengine::Color(255, 255, 255, 180), 12);
}

void BubbleLayer::render() {
  if (!m_game || !m_game->m_vectorBatch) {
    return;
  }

  if (m_bloom) {
    m_bloom->begin();
  }

  auto &batch = *m_game->m_vectorBatch;
  batch.begin(m_camera);

  m_warpGrid.draw(batch, thengine::Color(55, 70, 95, 255), 1.0f);
  drawJar(batch);

  for (const auto &b : m_bubbles) {
    if (!b.markedForRemoval) {
      drawBubble(batch, b);
    }
  }

  batch.end();

  if (m_bloom) {
    m_bloom->end();
  }
}
