#pragma once

#include <cstddef>

enum class HackParam : int {
  Frequency = 0,
  Amplitude = 1,
  Phase = 2,
  Count = 3,
};

/**
 * Pure signal-match minigame model for the SpaceRogue terminal.
 * No input polling, SDL, or rendering.
 */
class SignalHackingModel {
public:
  static constexpr int kSampleCount = 96;
  static constexpr float kLockHoldSeconds = 1.5f;
  static constexpr float kLockDecaySeconds = 0.85f;
  /** CRT scroll / phase animation rate (1 = realtime). Half avoids dizziness. */
  static constexpr float kWaveTimeScale = 0.5f;

  void resetDungeon();
  void beginSession(unsigned seed);
  void endSession();

  /** Advance wave time + lock evaluation. */
  void update(float deltaTime);

  void selectParam(HackParam param);
  void cycleParam(int direction = 1);
  /** Nudge the selected parameter (negative = decrease). */
  void adjustSelected(float steps);

  [[nodiscard]] bool sessionOpen() const { return m_sessionOpen; }
  [[nodiscard]] bool unlocked() const { return m_unlocked; }
  [[nodiscard]] HackParam selectedParam() const { return m_selected; }

  [[nodiscard]] float playerAmplitude() const { return m_playerA; }
  [[nodiscard]] float playerFrequency() const { return m_playerF; }
  [[nodiscard]] float playerPhase() const { return m_playerPhi; }

  [[nodiscard]] float targetAmplitude() const { return m_targetA; }
  [[nodiscard]] float targetFrequency() const { return m_targetF; }
  [[nodiscard]] float targetPhase() const { return m_targetPhi; }

  [[nodiscard]] float waveTime() const { return m_time; }
  [[nodiscard]] float lockProgress() const { return m_lockProgress; }
  [[nodiscard]] float lockPercent() const { return m_lockProgress * 100.0f; }
  [[nodiscard]] float lastError() const { return m_lastError; }
  [[nodiscard]] bool inTolerance() const { return m_inTolerance; }

  [[nodiscard]] float sampleTarget(float t) const;
  [[nodiscard]] float samplePlayer(float t) const;

  /** Normalized parameter readout in [0,1] for HUD bars. */
  [[nodiscard]] float selectedNormalized() const;

private:
  [[nodiscard]] float computeError() const;
  void clampPlayer();

  bool m_sessionOpen = false;
  bool m_unlocked = false;
  HackParam m_selected = HackParam::Frequency;

  float m_targetA = 1.0f;
  float m_targetF = 1.0f;
  float m_targetPhi = 0.0f;
  float m_harmA = 0.0f;
  float m_harmF = 2.0f;
  float m_harmPhi = 0.0f;

  float m_playerA = 0.7f;
  float m_playerF = 1.2f;
  float m_playerPhi = 0.5f;

  float m_time = 0.0f;
  float m_lockProgress = 0.0f;
  float m_lastError = 1.0f;
  bool m_inTolerance = false;
};

/** Terminal tile fixture: location + unlock flag for the current dungeon. */
struct TerminalFixture {
  int tileX = 0;
  int tileY = 0;
  bool valid = false;
  bool unlocked = false;
};
