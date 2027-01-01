#pragma once

#include "thengine/audio/MusicPitchSequencer.h"
#include "thengine/audio/SynthEffects.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace thengine::audio {

enum class MusicWaveform { Sine, Triangle, Saw, Pulse, Noise };

struct MusicPartial {
  float ratio = 1.0f; ///< Frequency relative to the note. Ignored for noise.
  /// 0 to 1, or 0 to 4 for noise to make up for what filters and short envelopes remove.
  float gain = 1.0f;
  MusicWaveform waveform = MusicWaveform::Sine;
  float pulseWidth = 0.5f; ///< Pulse duty cycle, from 0.01 to 0.99.
};

struct MusicVibrato {
  MusicWaveform waveform = MusicWaveform::Sine;
  float rateHz = 5.0f; ///< 0.01 to 30 Hz.
  float depthCents = 0.0f; ///< Peak pitch deviation, from 0 to 200 cents.
  float pulseWidth = 0.5f; ///< Duty cycle for pulse vibrato, from 0.01 to 0.99.
};

struct MusicOscillator {
  MusicPartial partial{};
  float detuneCents = 0.0f; ///< -100 to +100 cents. Ignored for noise.
  std::optional<MusicVibrato> vibrato{}; ///< Applies to pitched oscillators.
  synth::FilterRouting filterRouting{};
  float pwmHz = 2; ///< Pulse-width modulation rate in Hz (0.01 to 30).
  float pwmDepth = 0; ///< Peak duty cycle deviation (0 to 0.49).
};

struct MusicOscillators {
  MusicOscillator a{};
  MusicOscillator b{};
  bool bEnabled = false;
  std::optional<synth::Adsr> bEnvelope{}; ///< Uses A's amplitude envelope when absent.
  float bVelocityAmount = 0.0f; ///< 0: fixed blend, 1: scale B by note velocity again.
  bool hardSync = false; ///< Restart B's phase on A's wrap (pitched oscillators).
  bool ringMod = false; ///< Multiply B by A before A's level and envelope.
};

struct MusicPortamento {
  bool enabled = false;
  float seconds = 0.08f; ///< Legato glide time, from 0.001 to 2 seconds.
};

struct MusicInstrument {
  synth::Adsr envelope;
  std::vector<MusicPartial> partials{{}};
  synth::VoiceFilterSettings filter{};
  std::optional<synth::Adsr> filterEnvelope{}; ///< Uses the amplitude envelope when absent.
  std::optional<MusicOscillators> oscillators{}; ///< When set, selects A/B synthesis in place of partials.
  MusicPortamento portamento{};
  MusicPitchSequencer pitchSequencer{};
};

struct MusicNote {
  double beat = 0.0; ///< Zero-based onset in beats.
  double duration = 1.0; ///< Gate length in beats, before release.
  int pitch = 60; ///< MIDI pitch, with A4 = 69.
  float velocity = 1.0f;
};

struct MusicTrack {
  std::size_t instrument = 0;
  float gain = 1.0f;
  float pan = 0.0f; ///< -1 (left) to +1 (right).
  std::vector<MusicNote> notes;
};

struct MusicTimeSignature {
  int numerator = 4;
  int denominator = 4;
};

/// Quarter-note beats and sixteenth-note steps per bar. Invalid meters throw.
[[nodiscard]] double musicBeatsPerBar(MusicTimeSignature meter);
[[nodiscard]] int musicStepsPerBar(MusicTimeSignature meter);

/// Derive a repeatable procedural stream from a game seed, track and note or step ID.
[[nodiscard]] std::uint32_t deriveMusicSeed(std::uint32_t seed, std::uint32_t track,
                                           std::uint32_t step) noexcept;

struct MusicSequence {
  double bpm = 64.0;
  double loopBeats = 16.0;
  std::vector<MusicInstrument> instruments;
  std::vector<MusicTrack> tracks;
  MusicTimeSignature timeSignature{};
  unsigned loopBars = 0; ///< If nonzero, derive the loop length from the meter.
  /** Where real-time looping returns to, in beats. The part before it is an
   * intro that plays once. Must be less than the loop length, and the repeated
   * part at least 50 ms. renderMusicLoop rejects a nonzero value. */
  double loopStartBeat = 0.0;
};

[[nodiscard]] double musicLoopBeats(const MusicSequence &sequence);

/**
 * Render one cycle as interleaved stereo S16 PCM at synth::kSampleRate.
 * Overlapping notes are mixed, and note tails that cross the boundary wrap
 * into the beginning of the same buffer. Render at load time. The returned
 * buffer owns its samples. Throws std::invalid_argument for invalid scores or
 * loops over five minutes. AudioManager can play the result independently of
 * the caller's frame rate.
 */
[[nodiscard]] std::vector<std::int16_t>
renderMusicLoop(const MusicSequence &sequence);

struct MusicMixPoint {
  double beat = 0.0; ///< Quarter-note position in the rendered cycle.
  float value = 0.0f;
  bool linearToNext = false;
  /// In a gain or pan lane, use the track's own setting here instead of `value`.
  bool useTrackSetting = false;
};

/// Sound parameters that automation changes relative to the instrument's settings.
enum class MusicParameter {
  Pitch, ///< Semitones added to pitched sources, -24 to 24. Neutral at 0.
  FilterCutoff, ///< Octaves added to every enabled filter stage, -6 to 6. Neutral at 0.
  FilterResonance, ///< Added to low-pass and band-pass resonance, -1 to 1. Neutral at 0.
  PulseWidth, ///< Added to the duty cycle of pulse sources, -0.49 to 0.49. Neutral at 0.
  VibratoDepth, ///< Scales each oscillator's vibrato, 0 to 1. Neutral at 1.
  OscillatorBLevel, ///< Scales oscillator B, 0 to 1. Neutral at 1.
};

struct MusicParameterRange {
  float minimum;
  float maximum;
  float neutral; ///< Leaves the instrument unchanged.
};

/// Throws std::invalid_argument for a value outside the enum.
[[nodiscard]] MusicParameterRange musicParameterRange(MusicParameter parameter);

struct MusicParameterLane {
  MusicParameter parameter = MusicParameter::FilterCutoff;
  std::vector<MusicMixPoint> points;
};

/** Automation for one track. Points are ordered by beat. Gain and pan are
 * absolute, and the track setting applies before their first point. Parameter
 * lanes are relative and neutral before their first point. The last point holds.
 */
struct MusicTrackAutomation {
  std::vector<MusicMixPoint> gain;
  std::vector<MusicMixPoint> pan;
  /// At most one lane per parameter. Affects this track's sounding notes only.
  std::vector<MusicParameterLane> parameters{};
};

/** Sidechain-style pumping. Each note of `source` turns `track` down and lets it
 * recover. The notes trigger it, so a muted or silent source track still does.
 */
struct MusicDucking {
  std::size_t track = 0; ///< The track that is turned down.
  std::size_t source = 0; ///< The track whose notes trigger it, for example the kick.
  float depth = 0.6f; ///< Gain removed at full velocity, 0 to 1. Scales with velocity.
  float attackSeconds = 0.005f; ///< Fall time, 0.001 to 0.5 seconds.
  float releaseSeconds = 0.2f; ///< Linear recovery time, 0.01 to 2 seconds.
};

/**
 * Optional settings indexed by instrument and track. Listed filters override
 * the instrument's filter settings. Unlisted delays bypass the effect.
 * Track delays run before the master reverb.
 */
struct MusicLoopEffects {
  std::vector<synth::VoiceFilterSettings> filters;
  std::vector<synth::DelaySettings> delays;
  synth::ReverbSettings reverb;
  std::optional<std::uint32_t> noiseSeed{}; ///< Unset preserves the original offline noise streams.
  std::vector<MusicTrackAutomation> automation{}; ///< Applied before track delay and master reverb.
  /** Delay times in beats by track index. A value above zero replaces that
   * delay's `seconds` with this length at the score's tempo, limited to
   * 0.005 to 2 seconds. Zero keeps `seconds`. */
  std::vector<double> delayBeats{};
  std::vector<MusicDucking> ducking{}; ///< At most one per ducked track. Applied before track delay.
};

[[nodiscard]] std::vector<std::int16_t>
renderMusicLoop(const MusicSequence &sequence, const MusicLoopEffects &effects);

/// Seconds that releases, echoes and reverb continue after the end of a valid score.
[[nodiscard]] double musicTailSeconds(const MusicSequence &sequence, const MusicLoopEffects &effects = {});

/** Render a score that plays once. Nothing wraps into the beginning, and the
 * buffer continues past the score's length for musicTailSeconds. Otherwise like
 * renderMusicLoop, with the five-minute limit including that tail.
 */
[[nodiscard]] std::vector<std::int16_t>
renderMusicOnce(const MusicSequence &sequence, const MusicLoopEffects &effects = {});

} // namespace thengine::audio
