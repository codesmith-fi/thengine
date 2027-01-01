#pragma once

#include "thengine/audio/MusicSequencer.h"

#include <array>

namespace thengine::audio::detail {

inline constexpr double kRate = synth::kSampleRate;
inline constexpr std::size_t kMaxPartials = 8;
std::size_t frames(double seconds);
bool filterEnabled(const synth::VoiceFilterSettings &settings) noexcept;
void validateInstrument(const MusicInstrument &instrument);
struct MixCurve {
  const std::vector<MusicMixPoint> &points;
  float fallback;
  double secondsPerBeat;
  std::size_t next = 0;
  float at(std::size_t frame) noexcept;
};
void validateAutomation(const MusicTrackAutomation &automation, double loopBeats);
void validate(const MusicSequence &sequence, const MusicLoopEffects &effects, double secondsPerBeat);
std::vector<float> portamentoOffsets(const MusicTrack &track, double secondsPerBeat,
                                    std::size_t loopFrames);

struct OscillatorVoice {
  double step = 0.0;
  synth::LfsrNoise noise{};
  const MusicVibrato *vibrato = nullptr;
  double phase = 0.0;
  bool runningPhase = false;
  double lastStep = 0;
  double wrapFraction = -1; ///< Fraction of the sample remaining after a cycle boundary.
  float raw = 0;
  double pwmStep = 0;
  float pwmDepth = 0;
  double vibratoStep = 0.0;
  synth::LfsrNoise vibratoNoise{};
  std::size_t noiseCycle = 0;
  float heldNoise = 0.0f;

  float sample(const MusicPartial &partial, std::size_t frame, bool varyingPitch,
               double pitchMultiplier) noexcept;

private:
  float vibratoCents(std::size_t frame) noexcept;
};

class MusicVoice {
public:
  void start(const MusicNote &note, const MusicInstrument &patch,
             const synth::VoiceFilter &preparedFilter, const MusicPitchStepper &preparedStepper,
             std::size_t gate, std::uint64_t clock, float startCents, std::uint32_t seed,
             bool filtered) noexcept;
  void resume(const MusicVoice &old, std::uint64_t clock) noexcept;
  [[nodiscard]] float next() noexcept;
  [[nodiscard]] bool active() const noexcept { return frame_ < length_; }
  [[nodiscard]] bool released() const noexcept { return frame_ >= gate_; }
  void stop() noexcept { frame_ = length_; }

private:
  const MusicInstrument *instrument_ = nullptr;
  std::array<OscillatorVoice, kMaxPartials> voices_{};
  synth::VoiceFilter filter_{}, filterB_{};
  bool separateFilters_ = false;
  MusicPitchStepper pitchStepper_{{}};
  std::size_t gate_ = 0;
  std::size_t length_ = 0;
  std::size_t frame_ = 0;
  float gateSeconds_ = 0.0f;
  float bVelocityGain_ = 0.0f;
  float startCents_ = 0.0f;
  float velocity_ = 0.0f;
  bool filtered_ = false;
};

} // namespace thengine::audio::detail
