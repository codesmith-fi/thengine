#pragma once

#include "thengine/audio/SynthEffects.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace thengine::audio {

enum class MusicWaveform { Sine, Triangle, Saw, Pulse, Noise };

struct MusicPartial {
  float ratio = 1.0f; ///< Frequency relative to the note. Ignored for noise.
  float gain = 1.0f;
  MusicWaveform waveform = MusicWaveform::Sine;
  float pulseWidth = 0.5f; ///< Pulse duty cycle, from 0.01 to 0.99.
};

struct MusicInstrument {
  synth::Adsr envelope;
  std::vector<MusicPartial> partials{{}};
  synth::VoiceFilterSettings filter{};
  std::optional<synth::Adsr> filterEnvelope{}; ///< Uses the amplitude envelope when absent.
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

struct MusicSequence {
  double bpm = 64.0;
  double loopBeats = 16.0;
  std::vector<MusicInstrument> instruments;
  std::vector<MusicTrack> tracks;
};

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

/**
 * Optional settings indexed by instrument and track. Listed filters override
 * the instrument's filter settings. Unlisted delays bypass the effect.
 * Track delays run before the master reverb.
 */
struct MusicLoopEffects {
  std::vector<synth::VoiceFilterSettings> filters;
  std::vector<synth::DelaySettings> delays;
  synth::ReverbSettings reverb;
};

[[nodiscard]] std::vector<std::int16_t>
renderMusicLoop(const MusicSequence &sequence, const MusicLoopEffects &effects);

} // namespace thengine::audio
