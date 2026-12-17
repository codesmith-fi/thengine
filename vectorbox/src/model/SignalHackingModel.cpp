#include "SignalHackingModel.h"

#include "thengine/math/Math.h"
#include <algorithm>
#include <cmath>
#include <random>

namespace {

constexpr float kTwoPi = thengine::math::TWO_PI;
constexpr float kMinAmp = 0.35f;
constexpr float kMaxAmp = 1.15f;
constexpr float kMinFreq = 0.55f;
constexpr float kMaxFreq = 2.60f;
constexpr float kErrorTolerance = 0.045f;
constexpr float kAmpStep = 0.035f;
constexpr float kFreqStep = 0.045f;
constexpr float kPhaseStep = 0.09f;

float wrapPhase(float phi) {
  while (phi < 0.0f) {
    phi += kTwoPi;
  }
  while (phi >= kTwoPi) {
    phi -= kTwoPi;
  }
  return phi;
}

float hash01(unsigned x) {
  x ^= x >> 16;
  x *= 0x7feb352du;
  x ^= x >> 15;
  x *= 0x846ca68bu;
  x ^= x >> 16;
  return static_cast<float>(x & 0xFFFFFFu) / static_cast<float>(0xFFFFFFu);
}

} // namespace

void SignalHackingModel::resetDungeon() {
  endSession();
  m_unlocked = false;
  m_lockProgress = 0.0f;
  m_time = 0.0f;
}

void SignalHackingModel::beginSession(unsigned seed) {
  if (m_unlocked) {
    // Already cracked this dungeon — reopen as solved preview.
    m_playerA = m_targetA;
    m_playerF = m_targetF;
    m_playerPhi = m_targetPhi;
    m_sessionOpen = true;
    m_lockProgress = 1.0f;
    m_inTolerance = true;
    m_lastError = 0.0f;
    m_time = 0.0f;
    return;
  }

  std::mt19937 rng(seed != 0 ? seed : 1u);
  std::uniform_real_distribution<float> amp(0.55f, 1.05f);
  std::uniform_real_distribution<float> freq(0.75f, 2.20f);
  std::uniform_real_distribution<float> phase(0.0f, kTwoPi);
  std::uniform_real_distribution<float> harm(0.08f, 0.22f);

  m_targetA = amp(rng);
  m_targetF = freq(rng);
  m_targetPhi = phase(rng);
  m_harmA = harm(rng);
  m_harmF = m_targetF * (2.0f + hash01(seed ^ 0x111u));
  m_harmPhi = phase(rng);

  // Start nearby but intentionally off — solvable without hunting forever.
  m_playerA = std::clamp(m_targetA + (hash01(seed ^ 0xAAu) - 0.5f) * 0.55f,
                         kMinAmp, kMaxAmp);
  m_playerF = std::clamp(m_targetF + (hash01(seed ^ 0xBBu) - 0.5f) * 0.85f,
                         kMinFreq, kMaxFreq);
  m_playerPhi = wrapPhase(m_targetPhi + (hash01(seed ^ 0xCCu) - 0.5f) * 1.8f);

  m_selected = HackParam::Frequency;
  m_lockProgress = 0.0f;
  m_time = 0.0f;
  m_sessionOpen = true;
  m_lastError = computeError();
  m_inTolerance = m_lastError <= kErrorTolerance;
}

void SignalHackingModel::endSession() {
  m_sessionOpen = false;
}

void SignalHackingModel::clampPlayer() {
  m_playerA = std::clamp(m_playerA, kMinAmp, kMaxAmp);
  m_playerF = std::clamp(m_playerF, kMinFreq, kMaxFreq);
  m_playerPhi = wrapPhase(m_playerPhi);
}

float SignalHackingModel::sampleTarget(float t) const {
  const float fundamental =
      m_targetA * std::sin(kTwoPi * m_targetF * t + m_targetPhi);
  const float harmonic =
      m_harmA * std::sin(kTwoPi * m_harmF * t + m_harmPhi);
  return fundamental + harmonic;
}

float SignalHackingModel::samplePlayer(float t) const {
  return m_playerA * std::sin(kTwoPi * m_playerF * t + m_playerPhi);
}

float SignalHackingModel::computeError() const {
  // MSE over one period of the slower fundamental.
  const float fRef = std::max(0.35f, std::min(m_targetF, m_playerF));
  const float period = 1.0f / fRef;
  double sum = 0.0;
  for (int i = 0; i < kSampleCount; ++i) {
    const float t =
        m_time + period * (static_cast<float>(i) / static_cast<float>(kSampleCount));
    const float d = sampleTarget(t) - samplePlayer(t);
    sum += static_cast<double>(d) * static_cast<double>(d);
  }
  return static_cast<float>(sum / static_cast<double>(kSampleCount));
}

void SignalHackingModel::update(float deltaTime) {
  if (!m_sessionOpen || deltaTime <= 0.0f) {
    return;
  }

  m_time += deltaTime * kWaveTimeScale;
  m_lastError = computeError();
  m_inTolerance = m_lastError <= kErrorTolerance;

  if (m_unlocked) {
    m_lockProgress = 1.0f;
    return;
  }

  if (m_inTolerance) {
    m_lockProgress =
        std::min(1.0f, m_lockProgress + deltaTime / kLockHoldSeconds);
    if (m_lockProgress >= 1.0f) {
      m_unlocked = true;
    }
  } else {
    m_lockProgress =
        std::max(0.0f, m_lockProgress - deltaTime / kLockDecaySeconds);
  }
}

void SignalHackingModel::selectParam(HackParam param) {
  if (param < HackParam::Frequency || param >= HackParam::Count) {
    return;
  }
  m_selected = param;
}

void SignalHackingModel::cycleParam(int direction) {
  const int count = static_cast<int>(HackParam::Count);
  int idx = static_cast<int>(m_selected) + (direction >= 0 ? 1 : -1);
  idx = (idx % count + count) % count;
  m_selected = static_cast<HackParam>(idx);
}

void SignalHackingModel::adjustSelected(float steps) {
  if (!m_sessionOpen || steps == 0.0f) {
    return;
  }

  switch (m_selected) {
  case HackParam::Frequency:
    m_playerF += steps * kFreqStep;
    break;
  case HackParam::Amplitude:
    m_playerA += steps * kAmpStep;
    break;
  case HackParam::Phase:
    m_playerPhi += steps * kPhaseStep;
    break;
  case HackParam::Count:
    break;
  }
  clampPlayer();
}

float SignalHackingModel::selectedNormalized() const {
  switch (m_selected) {
  case HackParam::Frequency:
    return (m_playerF - kMinFreq) / (kMaxFreq - kMinFreq);
  case HackParam::Amplitude:
    return (m_playerA - kMinAmp) / (kMaxAmp - kMinAmp);
  case HackParam::Phase:
    return m_playerPhi / kTwoPi;
  case HackParam::Count:
    break;
  }
  return 0.0f;
}
