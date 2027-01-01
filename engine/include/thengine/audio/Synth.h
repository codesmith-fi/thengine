#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

/**
 * Game-agnostic building blocks for procedural audio. Header only and SDL free,
 * so games and tests can render and check buffers without an audio device.
 *
 * Oscillator phases are in radians and samples are floats in [-1, 1]. Nothing
 * here allocates. Recipes for particular sounds belong in game code.
 */
namespace thengine::audio::synth {

/** Sample rate of AudioManager playback. */
inline constexpr int kSampleRate = 48000;
inline constexpr double kTwoPi = 6.28318530717958647692;
inline constexpr float kPi = 3.14159265358979323846f;

// ---------------------------------------------------------------- oscillators

/** Position within the period, [0, 1). */
[[nodiscard]] inline double cyclePosition(double phase) noexcept {
  const double u = phase / kTwoPi;
  return u - std::floor(u);
}

[[nodiscard]] inline float sine(double phase) noexcept {
  return static_cast<float>(std::sin(phase));
}

/** +1 at phase 0, -1 at half a period. */
[[nodiscard]] inline float triangle(double phase) noexcept {
  return static_cast<float>(2.0 * std::abs(2.0 * cyclePosition(phase) - 1.0) -
                            1.0);
}

/** Rises from -1 to +1 over one period. */
[[nodiscard]] inline float saw(double phase) noexcept {
  return static_cast<float>(2.0 * cyclePosition(phase) - 1.0);
}

/** +1 for the first `duty` part of the period, -1 for the rest. */
[[nodiscard]] inline float pulse(double phase, float duty = 0.5f) noexcept {
  return cyclePosition(phase) < static_cast<double>(duty) ? 1.0f : -1.0f;
}

/** 16-bit Galois LFSR noise. The same seed gives the same sequence. */
class LfsrNoise {
public:
  explicit LfsrNoise(uint16_t seed = 0xACE1u) noexcept
      : m_state(seed ? seed : 0xACE1u) {}

  [[nodiscard]] float next() noexcept {
    const unsigned lsb = m_state & 1u;
    m_state >>= 1;
    if (lsb) {
      m_state ^= 0xB400u;
    }
    return (static_cast<float>(m_state) / 32767.5f) - 1.0f;
  }

private:
  uint16_t m_state;
};

// -------------------------------------------------------------------- filters

/** 6 dB/octave low-pass. The cutoff may change on every sample. */
class OnePoleLPF {
public:
  OnePoleLPF() noexcept : OnePoleLPF(kSampleRate) {}
  explicit OnePoleLPF(int sampleRate) noexcept
      : m_dt(1.0f / static_cast<float>(std::max(1, sampleRate))) {}

  float process(float sample, float cutoffHz) noexcept {
    // Coefficient is only recomputed when the cutoff moves by over 0.5 Hz.
    if (std::abs(cutoffHz - m_lastCutoffHz) > 0.5f) {
      const float rc = 1.0f / (static_cast<float>(kTwoPi) *
                               std::max(10.0f, cutoffHz));
      m_alpha = std::clamp(m_dt / (rc + m_dt), 0.001f, 0.999f);
      m_lastCutoffHz = cutoffHz;
    }
    m_state += m_alpha * (sample - m_state);
    return m_state;
  }

  void reset() noexcept {
    m_state = 0.0f;
    m_lastCutoffHz = -1.0f;
    m_alpha = 0.0f;
  }

private:
  float m_dt;
  float m_state = 0.0f;
  float m_lastCutoffHz = -1.0f;
  float m_alpha = 0.0f;
};

/** 6 dB/octave high-pass. The cutoff may change on every sample. */
class OnePoleHPF {
public:
  OnePoleHPF() noexcept : OnePoleHPF(kSampleRate) {}
  explicit OnePoleHPF(int sampleRate) noexcept
      : m_dt(1.0f / static_cast<float>(std::max(1, sampleRate))) {}

  float process(float sample, float cutoffHz) noexcept {
    if (std::abs(cutoffHz - m_lastCutoffHz) > 0.5f) {
      const float rc = 1.0f / (static_cast<float>(kTwoPi) *
                               std::max(10.0f, cutoffHz));
      m_alpha = rc / (rc + m_dt);
      m_lastCutoffHz = cutoffHz;
    }
    m_output = m_alpha * (m_output + sample - m_input);
    m_input = sample;
    return m_output;
  }

  void reset() noexcept {
    m_input = 0.0f;
    m_output = 0.0f;
    m_lastCutoffHz = -1.0f;
    m_alpha = 0.0f;
  }

private:
  float m_dt;
  float m_input = 0.0f;
  float m_output = 0.0f;
  float m_lastCutoffHz = -1.0f;
  float m_alpha = 0.0f;
};

/** High-pass at `lowCutHz` followed by low-pass at `highCutHz`. */
class OnePoleBandpass {
public:
  OnePoleBandpass() noexcept : OnePoleBandpass(kSampleRate) {}
  explicit OnePoleBandpass(int sampleRate) noexcept
      : m_highPass(sampleRate), m_lowPass(sampleRate) {}

  float process(float sample, float lowCutHz, float highCutHz) noexcept {
    return m_lowPass.process(m_highPass.process(sample, lowCutHz), highCutHz);
  }

  void reset() noexcept {
    m_highPass.reset();
    m_lowPass.reset();
  }

private:
  OnePoleHPF m_highPass;
  OnePoleLPF m_lowPass;
};

// ------------------------------------------------------------------ envelopes

/** 1 until `t` = 0, then exp(-t / tau). `tau` is in seconds. */
[[nodiscard]] inline float expDecay(float t, float tau) noexcept {
  if (t <= 0.0f) {
    return 1.0f;
  }
  return tau > 0.0f ? std::exp(-t / tau) : 0.0f;
}

/** Linear rise to 1 over `attack` seconds, then exponential decay. */
[[nodiscard]] inline float attackDecay(float t, float attack,
                                       float tau) noexcept {
  if (t < 0.0f) {
    return 0.0f;
  }
  if (t < attack) {
    return t / attack;
  }
  return expDecay(t - attack, tau);
}

/** Linear attack / decay / sustain / release envelope. Times in seconds. */
struct Adsr {
  float attack = 0.01f;
  float decay = 0.05f;
  float sustain = 0.7f; ///< Level in [0, 1], not a time.
  float release = 0.1f;
  float delay = 0.0f; ///< Time in seconds from note-on to the attack.

  /**
   * Level at `t` seconds after note on, for a note released at `gate` seconds.
   * Silent before the delay and from `gate` + `release` onwards.
   * A gate that closes during the delay stays silent.
   */
  [[nodiscard]] float level(float t, float gate) const noexcept {
    if (t < delay || (delay > 0.0f && gate <= delay)) {
      return 0.0f;
    }
    if (t < gate) {
      return held(t - delay);
    }
    const float since = t - gate;
    if (since >= release) {
      return 0.0f;
    }
    return held(std::max(0.0f, gate - delay)) * (1.0f - since / release);
  }

private:
  [[nodiscard]] float held(float t) const noexcept {
    if (t < attack) {
      return t / attack;
    }
    const float intoDecay = t - attack;
    if (intoDecay < decay) {
      return 1.0f + (sustain - 1.0f) * (intoDecay / decay);
    }
    return sustain;
  }
};

// ---------------------------------------------------------- dynamics & stereo

/** Cheap soft clipper, close to tanh and limited to [-1, 1]. */
[[nodiscard]] inline float fastTanh(float x) noexcept {
  if (x <= -3.0f) {
    return -1.0f;
  }
  if (x >= 3.0f) {
    return 1.0f;
  }
  const float x2 = x * x;
  // Rounding can overshoot by an ulp just inside the limits.
  return std::clamp(x * (27.0f + x2) / (27.0f + 9.0f * x2), -1.0f, 1.0f);
}

/** Constant-power pan in [-1, 1] (left to right): gainL² + gainR² = 1. */
inline void constantPowerGains(float pan, float &gainL,
                               float &gainR) noexcept {
  const float p = std::clamp(pan, -1.0f, 1.0f);
  const float angle = (p + 1.0f) * 0.25f * kPi;
  gainL = std::cos(angle);
  gainR = std::sin(angle);
}

// ---------------------------------------------------------------- PCM helpers

/** Clamps to [-1, 1] and scales to 16 bits. NaN becomes silence. */
[[nodiscard]] inline int16_t floatToS16(float sample) noexcept {
  if (std::isnan(sample)) {
    return 0;
  }
  return static_cast<int16_t>(std::clamp(sample, -1.0f, 1.0f) * 32767.0f);
}

/** Adds `source` * `gain` into `target`. */
inline void mixInto(float *target, const float *source, size_t count,
                    float gain = 1.0f) noexcept {
  if (!target || !source) {
    return;
  }
  for (size_t i = 0; i < count; ++i) {
    target[i] += source[i] * gain;
  }
}

/**
 * Makes a rendered buffer loop without a click, by crossfading its last
 * `fadeCount` samples into its first ones. Returns the loop length,
 * `count` - `fadeCount`; play only that many samples. `fadeCount` is limited to
 * half of the buffer.
 */
[[nodiscard]] inline size_t crossfadeLoop(float *samples, size_t count,
                                          size_t fadeCount) noexcept {
  if (!samples) {
    return 0;
  }
  const size_t fade = std::min(fadeCount, count / 2);
  const size_t length = count - fade;
  for (size_t i = 0; i < fade; ++i) {
    const float in = static_cast<float>(i) / static_cast<float>(fade);
    samples[i] = samples[i] * in + samples[length + i] * (1.0f - in);
  }
  return length;
}

} // namespace thengine::audio::synth
