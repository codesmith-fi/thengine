#pragma once

#include "thengine/audio/Synth.h"

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

namespace thengine::audio::synth {

struct StereoFrame {
  float left = 0.0f;
  float right = 0.0f;
};

struct VoiceFilterSettings {
  float highPassHz = 0.0f; ///< 0 bypasses this stage.
  float lowPassHz = 0.0f; ///< 0 bypasses this stage.
  float lowPassPeakHz = 0.0f; ///< If set, interpolate to this cutoff at envelope level 1.
  float highPassPeakHz = 0.0f; ///< If set, interpolate to this cutoff at envelope level 1.
  float resonance = 0.0f; ///< Low-pass and band-pass resonance, 0 (original response) to 1.
  float keyTrack = 0; ///< Cutoff octaves per octave from C4, -1 to 1.
  float velocityOctaves = 0; ///< Cutoff octaves at full velocity, -4 to 4.
  float velocityResonance = 0; ///< Resonance added at full velocity, -1 to 1.
  float lfoHz = 2; ///< Note-synced sine, 0.01 to 30 Hz.
  float lfoOctaves = 0; ///< Peak cutoff deviation, 0 to 4 octaves.
  float bandPassHz = 0; ///< Band-pass centre, zero bypasses this stage.
  float bandPassPeakHz = 0; ///< Optional centre at envelope level 1.
};

struct FilterRouting {
  bool enabled = true;
  bool resonance = true;
  bool keyTrack = true;
  bool velocityCutoff = true;
  bool velocityResonance = true;
  bool lfo = true;
  bool operator==(const FilterRouting &) const = default;
};

class VoiceFilter {
public:
  explicit VoiceFilter(VoiceFilterSettings settings = {}, int sampleRate = kSampleRate);
  void noteOn(int pitch, float velocity, FilterRouting routing = {}) noexcept;
  /// Continue a previous filter's LFO phase and active stages at the same sample rate.
  void resumeFrom(const VoiceFilter &previous) noexcept;
  [[nodiscard]] float process(float sample, float envelopeLevel = 0.0f) noexcept;
  /// Also scale every cutoff and offset the routed resonance for this sample.
  /// A scale of 1 and an offset of 0 match the two-argument overload.
  [[nodiscard]] float process(float sample, float envelopeLevel, float cutoffScale,
                              float resonanceOffset) noexcept;
  void reset() noexcept;

private:
  float processStages(float sample, float envelopeLevel, float scale, float resonance,
                      bool resonant) noexcept;
  VoiceFilterSettings settings_;
  OnePoleHPF highPass_;
  OnePoleLPF lowPass_;
  float radiansPerHz_, maxHz_;
  float scale_ = 1, resonance_ = 0;
  float phase_ = 0, phaseStep_ = 0;
  bool bypass_ = false;
  bool resonanceRouted_ = true;
  struct StateVariable {
    float band = 0, low = 0;
    float process(float input, float g, float damping, bool bandPass) noexcept;
  };
  StateVariable bp_, lp_;
};

struct DelaySettings {
  float seconds = 0.35f;
  float feedback = 0.25f; ///< Feedback gain, from 0 to 0.8.
  float wet = 0.0f; ///< Echo gain added to the dry signal, from 0 to 1.
};

/** Stereo feedback delay. Construction allocates. Processing and reset do not. */
class Delay {
public:
  explicit Delay(DelaySettings settings, int sampleRate = kSampleRate);
  [[nodiscard]] StereoFrame process(StereoFrame dry) noexcept;
  void reset() noexcept;

private:
  std::vector<StereoFrame> history_;
  std::size_t next_ = 0;
  DelaySettings settings_;
};

struct ReverbSettings {
  float size = 1.0f; ///< Scales the internal delay lengths, from 0.5 to 2.
  float decaySeconds = 2.0f; ///< Approximate low-frequency RT60 in seconds.
  float dampingHz = 4200.0f; ///< Cutoff in the feedback path.
  float wet = 0.0f; ///< Reverb gain added to the dry signal, from 0 to 1.
};

/** Diffused stereo reverb. Construction allocates. Processing and reset do not. */
class Reverb {
public:
  explicit Reverb(ReverbSettings settings, int sampleRate = kSampleRate);
  ~Reverb();
  Reverb(const Reverb &) = delete;
  Reverb &operator=(const Reverb &) = delete;
  [[nodiscard]] StereoFrame process(StereoFrame dry) noexcept;
  void reset() noexcept;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

/** Process a complete loop in place, priming the effect from its repeating dry signal. */
void applyLoopDelay(std::span<StereoFrame> frames, DelaySettings settings, int sampleRate = kSampleRate);
void applyLoopReverb(std::span<StereoFrame> frames, ReverbSettings settings, int sampleRate = kSampleRate);

} // namespace thengine::audio::synth
