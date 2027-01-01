#include "thengine/audio/MusicSequencer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace thengine::audio {
namespace {

constexpr double kRate = synth::kSampleRate;
constexpr std::size_t kMaxPartials = 8;

bool inRange(double value, double low, double high) noexcept {
  return value >= low && value <= high;
}

std::size_t frames(double seconds) {
  return static_cast<std::size_t>(std::llround(seconds * kRate));
}

void validate(const MusicSequence &sequence, double secondsPerBeat) {
  if (!inRange(sequence.bpm, 20, 300) ||
      !inRange(sequence.loopBeats * secondsPerBeat, .05, 300) ||
      sequence.instruments.empty() || sequence.instruments.size() > 32 ||
      sequence.tracks.empty() || sequence.tracks.size() > 32) {
    throw std::invalid_argument("Invalid music loop tempo, length or track count");
  }
  for (const auto &instrument : sequence.instruments) {
    const auto &env = instrument.envelope;
    if (!inRange(env.attack, .001, 10) || !inRange(env.decay, 0, 10) ||
        !inRange(env.sustain, 0, 1) || !inRange(env.release, .001, 10) ||
        instrument.partials.empty() || instrument.partials.size() > kMaxPartials) {
      throw std::invalid_argument("Invalid music instrument envelope or partial count");
    }
    for (const auto &partial : instrument.partials) {
      if (!inRange(partial.ratio, .1, 16) || !inRange(partial.gain, 0, 1)) {
        throw std::invalid_argument("Invalid music instrument partial");
      }
    }
  }

  std::size_t notes = 0;
  double voiceWork = 0;
  for (const auto &track : sequence.tracks) {
    if (track.instrument >= sequence.instruments.size() ||
        !inRange(track.pan, -1, 1) || !inRange(track.gain, 0, 1) ||
        track.notes.size() > 4096 - notes) {
      throw std::invalid_argument("Invalid music track instrument, mix or note count");
    }
    notes += track.notes.size();
    const auto &instrument = sequence.instruments[track.instrument];
    for (const auto &note : track.notes) {
      if (!inRange(note.beat, 0, sequence.loopBeats) || note.beat == sequence.loopBeats ||
          !inRange(note.duration * secondsPerBeat, 1 / kRate,
                   sequence.loopBeats * secondsPerBeat) ||
          note.pitch < 0 || note.pitch > 127 || !inRange(note.velocity, 0, 1)) {
        throw std::invalid_argument("Invalid music note timing, pitch or velocity");
      }
      voiceWork += (note.duration * secondsPerBeat + instrument.envelope.release)
                   * static_cast<double>(instrument.partials.size());
    }
  }
  if (notes == 0 || voiceWork > 128 * sequence.loopBeats * secondsPerBeat) {
    throw std::invalid_argument("Music loop is empty or exceeds its synthesis budget");
  }
}

void mixNote(std::vector<synth::StereoFrame> &mix, const MusicNote &note,
             const MusicInstrument &instrument, double secondsPerBeat,
             float left, float right, const synth::VoiceFilterSettings &settings) {
  const double frequency = 440.0 * std::exp2((note.pitch - 69) / 12.0);
  std::array<double, kMaxPartials> steps{};
  for (std::size_t i = 0; i < instrument.partials.size(); ++i) {
    const double hertz = frequency * instrument.partials[i].ratio;
    if (hertz < kRate * .5) steps[i] = synth::kTwoPi * hertz / kRate;
  }

  const auto gate = frames(note.duration * secondsPerBeat);
  const float gateSeconds = static_cast<float>(gate / kRate);
  const auto length = gate + frames(instrument.envelope.release);
  synth::VoiceFilter filter(settings);
  const bool filtered = settings.lowPassHz != 0.0f || settings.highPassHz != 0.0f;
  std::size_t position = frames(note.beat * secondsPerBeat) % mix.size();
  for (std::size_t frame = 0; frame < length; ++frame) {
    float wave = 0;
    for (std::size_t i = 0; i < instrument.partials.size(); ++i) {
      wave += instrument.partials[i].gain * synth::sine(steps[i] * frame);
    }
    const float envelope = instrument.envelope.level(static_cast<float>(frame / kRate), gateSeconds);
    if (filtered) wave = filter.process(wave, envelope);
    const float sample = wave * note.velocity * envelope;
    mix[position].left += sample * left;
    mix[position].right += sample * right;
    if (++position == mix.size()) position = 0;
  }
}

} // namespace

std::vector<std::int16_t> renderMusicLoop(const MusicSequence &sequence) {
  return renderMusicLoop(sequence, {});
}

std::vector<std::int16_t> renderMusicLoop(const MusicSequence &sequence,
                                         const MusicLoopEffects &effects) {
  const double secondsPerBeat = 60.0 / sequence.bpm;
  validate(sequence, secondsPerBeat);
  if (effects.filters.size() > sequence.instruments.size() ||
      effects.delays.size() > sequence.tracks.size()) {
    throw std::invalid_argument("Music effects refer to missing instruments or tracks");
  }
  for (const auto &filter : effects.filters) (void)synth::VoiceFilter(filter);
  for (const auto &delay : effects.delays) synth::applyLoopDelay({}, delay);
  synth::applyLoopReverb({}, effects.reverb);

  std::vector<synth::StereoFrame> mix(frames(sequence.loopBeats * secondsPerBeat));
  {
    std::vector<synth::StereoFrame> scratch;
    for (std::size_t i = 0; i < sequence.tracks.size(); ++i) {
      const auto &track = sequence.tracks[i];
      const auto filter = track.instrument < effects.filters.size() ? effects.filters[track.instrument]
          : synth::VoiceFilterSettings{};
      const bool delayed = i < effects.delays.size() && effects.delays[i].wet != 0.0f;
      if (delayed) scratch.assign(mix.size(), {});
      auto &target = delayed ? scratch : mix;
      float left, right;
      synth::constantPowerGains(track.pan, left, right);
      for (const auto &note : track.notes) {
        mixNote(target, note, sequence.instruments[track.instrument], secondsPerBeat,
                left * track.gain, right * track.gain, filter);
      }
      if (!delayed) continue;
      synth::applyLoopDelay(scratch, effects.delays[i]);
      for (std::size_t frame = 0; frame < mix.size(); ++frame) {
        mix[frame].left += scratch[frame].left;
        mix[frame].right += scratch[frame].right;
      }
    }
  }
  synth::applyLoopReverb(mix, effects.reverb);

  // Preserve the written mix whenever it has headroom, scaling all tracks
  // together if needed to keep the result below full scale.
  float peak = 1.0f;
  for (const auto &frame : mix) {
    peak = std::max({peak, std::abs(frame.left), std::abs(frame.right)});
  }
  std::vector<std::int16_t> pcm(mix.size() * 2);
  for (std::size_t i = 0; i < mix.size(); ++i) {
    pcm[2 * i] = synth::floatToS16(mix[i].left / peak);
    pcm[2 * i + 1] = synth::floatToS16(mix[i].right / peak);
  }
  return pcm;
}

} // namespace thengine::audio
