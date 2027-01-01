#pragma once

#include "thengine/audio/MusicSequencer.h"

#include <array>
#include <optional>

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
  void seek(std::size_t frame) noexcept; ///< Move the cursor to evaluate any frame next.
  float at(std::size_t frame) noexcept;
};
/// One track's automation at a single sample, applied to all of its voices.
struct VoiceModulation {
  bool varyingPitch = false; ///< Set for the whole cycle when a pitch lane exists.
  double pitch = 1; ///< Frequency multiplier.
  float cutoff = 1; ///< Cutoff multiplier.
  float resonance = 0;
  float pulseWidth = 0;
  float vibrato = 1;
  float sourceB = 1;
};
/// The change from one modulation to another, and its weighted part added to a modulation.
VoiceModulation difference(const VoiceModulation &from, const VoiceModulation &to) noexcept;
void addScaled(VoiceModulation &target, const VoiceModulation &change, float weight) noexcept;

inline constexpr std::size_t kParameterCount = 6;

/// Cursors into lanes that must outlive this object. Evaluate frames in order within a cycle.
class ParameterCurves {
public:
  ParameterCurves(const MusicTrackAutomation &automation, double secondsPerBeat);
  void rewind() noexcept;
  void seek(std::size_t frame) noexcept;
  [[nodiscard]] VoiceModulation at(std::size_t frame) noexcept;

private:
  std::array<std::optional<MixCurve>, kParameterCount> curves_;
};
void validateAutomation(const MusicTrackAutomation &automation, double loopBeats, std::size_t track);
void validateDucking(const std::vector<MusicDucking> &ducking, std::size_t tracks);
void validateDelayBeats(const std::vector<double> &beats);
/// The settings with `seconds` taken from a nonzero length in beats.
synth::DelaySettings syncedDelay(synth::DelaySettings settings, double beats, double secondsPerBeat) noexcept;

/// Gain envelope of one ducked track. Advances one sample per call.
class Ducker {
public:
  void trigger(const MusicDucking &settings, float velocity) noexcept;
  [[nodiscard]] float next() noexcept;

private:
  float amount_ = 0, target_ = 0, rise_ = 0, fall_ = 0;
  std::size_t releaseFrames_ = 1;
  bool attacking_ = false;
};
void validate(const MusicSequence &sequence, const MusicLoopEffects &effects, double secondsPerBeat,
              bool allowEmpty = false);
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
               double pitchMultiplier, float widthOffset, float vibratoScale) noexcept;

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
  [[nodiscard]] float next(const VoiceModulation *modulation = nullptr) noexcept;
  [[nodiscard]] bool active() const noexcept { return frame_ < length_; }
  [[nodiscard]] bool released() const noexcept { return frame_ >= gate_; }
  [[nodiscard]] std::size_t gate() const noexcept { return gate_; }
  [[nodiscard]] std::size_t age() const noexcept { return frame_; }
  void stop() noexcept { frame_ = length_; }
  /// End the gate of a held note at its current age, or shortly after its onset.
  void release() noexcept;
  /// Close the gate of a held note after this many more frames. Zero releases it.
  void holdFor(std::size_t frames) noexcept;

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
