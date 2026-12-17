#include "SignalHackingOverlay.h"
#include "VectorboxGame.h"
#include "model/SignalHackingModel.h"
#include "states/SpaceRogueState.h"
#include "thengine/graphics/VectorBatch.h"
#include "thengine/math/Math.h"
#include <algorithm>
#include <cmath>
#include <format>
#include <string>

namespace {

constexpr int kWaveSegments = 160;

const thengine::Color kFrame(120, 220, 255, 255);
const thengine::Color kGrid(40, 70, 90, 180);
const thengine::Color kTarget(255, 160, 70, 200);
const thengine::Color kTargetAlt(60, 200, 220, 160);
const thengine::Color kPlayer(80, 255, 120, 255);
const thengine::Color kLock(220, 255, 230, 255);
const thengine::Color kMeter(180, 210, 230, 230);
const thengine::Color kMeterActive(255, 230, 90, 255);
const thengine::Color kLockBar(80, 255, 180, 255);

float hash01(unsigned x) {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  x ^= x >> 16;
  return static_cast<float>(x & 0xFFFFFFu) / static_cast<float>(0xFFFFFFu);
}

} // namespace

SignalHackingOverlay::SignalHackingOverlay(VectorboxGame *game,
                                           SpaceRogueState *state)
    : m_game(game), m_state(state) {
  m_camera.setPosition(
      thengine::Vector2(static_cast<float>(WINDOW_WIDTH) * 0.5f,
                        static_cast<float>(WINDOW_HEIGHT) * 0.5f));
}

void SignalHackingOverlay::update(float /*deltaTime*/) {}

void SignalHackingOverlay::drawFrame(thengine::VectorBatch &batch, float x0,
                                     float y0, float x1, float y1) const {
  const std::vector<thengine::Vector2> outer = {
      {x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}};
  batch.drawPolyline(outer, 3.0f, kFrame, true);

  const float inset = 10.0f;
  const std::vector<thengine::Vector2> inner = {
      {x0 + inset, y0 + inset},
      {x1 - inset, y0 + inset},
      {x1 - inset, y1 - inset},
      {x0 + inset, y1 - inset}};
  batch.drawPolyline(inner, 1.4f, thengine::Color(80, 140, 170, 200), true);

  batch.drawVectorText("SIGNAL LOCK", thengine::Vector2(x0 + 24.0f, y0 + 18.0f),
                       14.0f, kFrame, 1.25f, true);
}

void SignalHackingOverlay::drawGrid(thengine::VectorBatch &batch, float x0,
                                    float y0, float x1, float y1) const {
  constexpr int kDivX = 8;
  constexpr int kDivY = 4;
  for (int i = 1; i < kDivX; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(kDivX);
    const float x = x0 + (x1 - x0) * t;
    batch.drawLine(thengine::Vector2(x, y0), thengine::Vector2(x, y1), 1.0f,
                   kGrid);
  }
  for (int i = 1; i < kDivY; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(kDivY);
    const float y = y0 + (y1 - y0) * t;
    batch.drawLine(thengine::Vector2(x0, y), thengine::Vector2(x1, y), 1.0f,
                   kGrid);
  }
  // Center baseline.
  const float midY = 0.5f * (y0 + y1);
  batch.drawLine(thengine::Vector2(x0, midY), thengine::Vector2(x1, midY), 1.3f,
                 thengine::Color(70, 110, 130, 220));
}

void SignalHackingOverlay::drawWave(thengine::VectorBatch &batch, float x0,
                                    float y0, float x1, float y1,
                                    bool target) const {
  if (!m_state) {
    return;
  }
  const SignalHackingModel &hack = m_state->model().hacking();
  const float midY = 0.5f * (y0 + y1);
  const float ampPx = (y1 - y0) * 0.38f;
  const float span = 1.15f; // seconds of waveform across the CRT
  const float t0 = hack.waveTime();

  const bool fused = hack.inTolerance() || hack.unlocked();
  thengine::Color color = target ? kTarget : kPlayer;
  float thickness = target ? 1.6f : 2.4f;
  if (fused && !target) {
    color = kLock;
    thickness = 3.0f;
  } else if (fused && target) {
    color = thengine::Color(180, 255, 210, 90);
    thickness = 1.2f;
  } else if (target) {
    // Alternate cyan/orange noise on the target trace.
    color = (static_cast<int>(t0 * 7.0f) & 1) != 0 ? kTarget : kTargetAlt;
  }

  std::vector<thengine::Vector2> pts;
  pts.reserve(static_cast<size_t>(kWaveSegments) + 1);
  for (int i = 0; i <= kWaveSegments; ++i) {
    const float u = static_cast<float>(i) / static_cast<float>(kWaveSegments);
    const float t = t0 + u * span;
    float y = target ? hack.sampleTarget(t) : hack.samplePlayer(t);
    if (target) {
      // Slight CRT jitter / harmonic sparkle on the ghost trace.
      const float n =
          (hash01(static_cast<unsigned>(i * 17u) ^
                  static_cast<unsigned>(t0 * 40.0f)) -
           0.5f) *
          0.06f;
      y += n;
    }
    pts.emplace_back(x0 + (x1 - x0) * u, midY - y * ampPx);
  }
  batch.drawPolyline(pts, thickness, color, false);

  if (fused && !target) {
    // Bright core pass for lock bloom.
    batch.drawPolyline(pts, 1.2f, thengine::Color(255, 255, 255, 220), false);
  }
}

void SignalHackingOverlay::drawMeters(thengine::VectorBatch &batch, float x0,
                                      float y0, float x1, float y1) const {
  if (!m_state) {
    return;
  }
  const SignalHackingModel &hack = m_state->model().hacking();
  const float meterTop = y1 + 18.0f;
  const float barH = 14.0f;
  const float gap = 10.0f;
  const float totalW = x1 - x0;
  const float slotW = (totalW - 2.0f * gap) / 3.0f;

  const char *labels[3] = {"FREQ", "AMP", "PHASE"};
  const float values[3] = {hack.playerFrequency(), hack.playerAmplitude(),
                           hack.playerPhase()};

  for (int i = 0; i < 3; ++i) {
    const float sx = x0 + static_cast<float>(i) * (slotW + gap);
    const float ex = sx + slotW;
    const bool active = hack.selectedParam() == static_cast<HackParam>(i);
    const thengine::Color col = active ? kMeterActive : kMeter;

    batch.drawRect(thengine::Vector2(sx, meterTop),
                   thengine::Vector2(ex, meterTop + barH), 1.4f, col);

    float norm = 0.0f;
    if (i == 0) {
      norm = std::clamp((values[i] - 0.55f) / (2.60f - 0.55f), 0.0f, 1.0f);
    } else if (i == 1) {
      norm = std::clamp((values[i] - 0.35f) / (1.15f - 0.35f), 0.0f, 1.0f);
    } else {
      norm = std::clamp(values[i] / thengine::math::TWO_PI, 0.0f, 1.0f);
    }
    const float fill = sx + 3.0f + (slotW - 6.0f) * norm;
    batch.fillRect(thengine::Vector2(sx + 3.0f, meterTop + 3.0f),
                   thengine::Vector2(fill, meterTop + barH - 3.0f),
                   thengine::Color(col.r, col.g, col.b, 160));

    batch.drawVectorText(labels[i], thengine::Vector2(sx, meterTop - 16.0f),
                         11.0f, col, 1.2f, true);
  }

  // LOCK % bar across the bottom.
  const float lockY = meterTop + barH + 22.0f;
  batch.drawVectorText("LOCK", thengine::Vector2(x0, lockY - 2.0f), 11.0f,
                       kLockBar, 1.2f, true);
  batch.drawRect(thengine::Vector2(x0 + 70.0f, lockY),
                 thengine::Vector2(x1, lockY + 12.0f), 1.5f, kLockBar);
  const float lockFill =
      (x0 + 70.0f) + (x1 - x0 - 70.0f) * std::clamp(hack.lockProgress(), 0.0f, 1.0f);
  batch.fillRect(thengine::Vector2(x0 + 72.0f, lockY + 2.0f),
                 thengine::Vector2(lockFill, lockY + 10.0f),
                 thengine::Color(80, 255, 180, 200));

  const std::string pct =
      std::format("{:.0f}%", hack.lockPercent());
  batch.drawVectorText(pct, thengine::Vector2(x1 - 70.0f, lockY - 2.0f), 11.0f,
                       kLockBar, 1.2f, true);

  if (hack.unlocked()) {
    batch.drawVectorText("CHANNEL OPEN",
                         thengine::Vector2(x0 + 180.0f, y0 - 28.0f), 16.0f,
                         kLock, 1.3f, true);
  }
}

void SignalHackingOverlay::render() {
  if (!m_game || !m_game->m_vectorBatch || !m_state) {
    return;
  }
  if (!m_state->model().hacking().sessionOpen()) {
    return;
  }

  auto &batch = *m_game->m_vectorBatch;
  batch.begin(m_camera);

  const float cx = static_cast<float>(WINDOW_WIDTH) * 0.5f;
  const float cy = static_cast<float>(WINDOW_HEIGHT) * 0.42f;
  const float halfW = 420.0f;
  const float halfH = 160.0f;
  const float x0 = cx - halfW;
  const float x1 = cx + halfW;
  const float y0 = cy - halfH;
  const float y1 = cy + halfH;

  // Dim CRT bezel fill via translucent rects.
  batch.fillRect(thengine::Vector2(x0 - 24.0f, y0 - 48.0f),
                 thengine::Vector2(x1 + 24.0f, y1 + 78.0f),
                 thengine::Color(6, 10, 16, 210));

  drawFrame(batch, x0 - 12.0f, y0 - 36.0f, x1 + 12.0f, y1 + 8.0f);
  drawGrid(batch, x0, y0, x1, y1);
  drawWave(batch, x0, y0, x1, y1, true);
  drawWave(batch, x0, y0, x1, y1, false);
  drawMeters(batch, x0, y0, x1, y1);

  batch.drawVectorText(
      "1/2/3 OR TAB PARAM   A/D ADJUST   E/ESC CLOSE",
      thengine::Vector2(x0, y1 + 58.0f), 10.0f,
      thengine::Color(140, 180, 200, 220), 1.15f, true);

  batch.end();
}
