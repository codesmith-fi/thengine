#include "audio/MusicVoice.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <string>
#include <utility>

namespace thengine::audio {
namespace detail {
constexpr float kFilterRingOutSeconds = .1f;

bool inRange(double value, double low, double high) noexcept {
  return value >= low && value <= high;
}

std::size_t frames(double seconds) {
  return static_cast<std::size_t>(std::llround(seconds * kRate));
}

bool validEnvelope(const synth::Adsr &env) noexcept {
  return inRange(env.attack, .001, 10) && inRange(env.decay, 0, 10) &&
         inRange(env.sustain, 0, 1) && inRange(env.release, .001, 10) &&
         inRange(env.delay, 0, 10);
}

bool validWaveform(MusicWaveform waveform, float pulseWidth) noexcept {
  return waveform >= MusicWaveform::Sine && waveform <= MusicWaveform::Noise &&
         (waveform != MusicWaveform::Pulse || inRange(pulseWidth, .01f, .99f));
}

bool validPartial(const MusicPartial &partial) noexcept {
  return validWaveform(partial.waveform, partial.pulseWidth) &&
         (partial.waveform == MusicWaveform::Noise || inRange(partial.ratio, .1, 16)) &&
         // Filtered noise loses much of its level, so it may be driven harder.
         inRange(partial.gain, 0, partial.waveform == MusicWaveform::Noise ? 4 : 1);
}

bool validOscillator(const MusicOscillator &oscillator) noexcept {
  const auto &vibrato = oscillator.vibrato;
  return validPartial(oscillator.partial) && inRange(oscillator.detuneCents, -100, 100) &&
         inRange(oscillator.pwmHz, .01f, 30) && inRange(oscillator.pwmDepth, 0, .49f) &&
         (!vibrato || (validWaveform(vibrato->waveform, vibrato->pulseWidth) &&
                       inRange(vibrato->rateHz, .01f, 30) && inRange(vibrato->depthCents, 0, 200)));
}

bool filterEnabled(const synth::VoiceFilterSettings &settings) noexcept {
  return settings.bandPassHz != 0 || settings.lowPassHz != 0.0f || settings.highPassHz != 0.0f;
}

const synth::VoiceFilterSettings &trackFilter(const MusicSequence &sequence,
                                             const MusicLoopEffects &effects,
                                             std::size_t instrument) noexcept {
  return instrument < effects.filters.size() ? effects.filters[instrument]
                                             : sequence.instruments[instrument].filter;
}

float voiceRelease(const MusicInstrument &instrument, bool filtered) noexcept {
  float release = instrument.envelope.release;
  if (const auto &osc = instrument.oscillators) {
    if (osc->bEnabled && osc->bEnvelope) release = std::max(release, osc->bEnvelope->release);
    if (filtered) release += kFilterRingOutSeconds;
  }
  return release;
}

void validateInstrument(const MusicInstrument &instrument) {
  if (!validEnvelope(instrument.envelope) ||
      (instrument.filterEnvelope && !validEnvelope(*instrument.filterEnvelope))) {
    throw std::invalid_argument("Invalid music instrument envelope");
  }
  if (instrument.portamento.enabled && !inRange(instrument.portamento.seconds, .001f, 2)) {
    throw std::invalid_argument("Invalid music portamento time");
  }
  (void)synth::VoiceFilter(instrument.filter);
  (void)MusicPitchStepper(instrument.pitchSequencer);
  if (const auto &osc = instrument.oscillators) {
    if (!validOscillator(osc->a) || !validOscillator(osc->b) ||
        (osc->bEnvelope && !validEnvelope(*osc->bEnvelope)) ||
        !inRange(osc->bVelocityAmount, 0, 1)) {
      throw std::invalid_argument("Invalid music oscillator settings");
    }
  } else if (instrument.partials.empty() || instrument.partials.size() > kMaxPartials ||
             !std::ranges::all_of(instrument.partials, validPartial)) {
    throw std::invalid_argument("Invalid music instrument partials");
  }
}

void validate(const MusicSequence &sequence, const MusicLoopEffects &effects, double secondsPerBeat,
              bool allowEmpty) {
  const double loopBeats = musicLoopBeats(sequence);
  if (!inRange(sequence.bpm, 20, 300) ||
      !inRange(loopBeats * secondsPerBeat, .05, 300) ||
      sequence.instruments.empty() || sequence.instruments.size() > 32 ||
      sequence.tracks.empty() || sequence.tracks.size() > 32) {
    throw std::invalid_argument("Invalid music loop tempo, length or track count");
  }
  if (!inRange(sequence.loopStartBeat, 0, loopBeats) ||
      (sequence.loopStartBeat != 0 && !((loopBeats - sequence.loopStartBeat) * secondsPerBeat >= .05))) {
    throw std::invalid_argument("Invalid music loop start");
  }
  for (const auto &instrument : sequence.instruments) validateInstrument(instrument);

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
    const auto release = voiceRelease(instrument, filterEnabled(trackFilter(sequence, effects, track.instrument)));
    const auto sourceCount = instrument.oscillators ? 1u + instrument.oscillators->bEnabled
                                                    : instrument.partials.size();
    for (const auto &note : track.notes) {
      if (!inRange(note.beat, 0, loopBeats) || note.beat == loopBeats ||
          !inRange(note.duration * secondsPerBeat, 1 / kRate,
                   loopBeats * secondsPerBeat) ||
          note.pitch < 0 || note.pitch > 127 || !inRange(note.velocity, 0, 1)) {
        throw std::invalid_argument("Invalid music note timing, pitch or velocity");
      }
      voiceWork += (note.duration * secondsPerBeat + release) * static_cast<double>(sourceCount);
    }
  }
  if ((notes == 0 && !allowEmpty) || voiceWork > 128 * loopBeats * secondsPerBeat) {
    throw std::invalid_argument("Music loop is empty or exceeds its synthesis budget");
  }
}

// Smooth a discontinuity across the samples on either side to reduce aliasing.
double polyBlep(double cycle, double step) noexcept {
  if (cycle < step) {
    const double t = cycle / step;
    return t * (2.0 - t) - 1.0;
  }
  if (cycle > 1.0 - step) {
    const double t = (cycle - 1.0) / step;
    return t * (2.0 + t) + 1.0;
  }
  return 0.0;
}

float pitchedSample(MusicWaveform waveform, float pulseWidth, double step, double phase) noexcept {
  if (step == 0.0 || step >= synth::kTwoPi * .5) return 0.0f;
  switch (waveform) {
  case MusicWaveform::Sine:
    return synth::sine(phase);
  case MusicWaveform::Triangle:
    return synth::triangle(phase);
  case MusicWaveform::Saw: {
    const double cycle = synth::cyclePosition(phase);
    return static_cast<float>(2.0 * cycle - 1.0 - polyBlep(cycle, step / synth::kTwoPi));
  }
  case MusicWaveform::Pulse: {
    const double cycle = synth::cyclePosition(phase);
    const double edge = cycle - pulseWidth;
    const double width = step / synth::kTwoPi;
    const double sample = edge < 0.0 ? 1.0 : -1.0;
    return static_cast<float>(sample + polyBlep(cycle, width) -
                              polyBlep(edge < 0.0 ? edge + 1.0 : edge, width));
  }
  case MusicWaveform::Noise:
    break;
  }
  return 0.0f;
}

float OscillatorVoice::sample(const MusicPartial &partial, std::size_t frame, bool varyingPitch, double pitchMultiplier,
                              float widthOffset, float vibratoScale) noexcept {
  if (partial.waveform == MusicWaveform::Noise) {
    raw = noise.next();
    return partial.gain * raw;
  }
  float width = partial.pulseWidth + widthOffset;
  if (pwmDepth > 0) width += pwmDepth * static_cast<float>(std::sin(pwmStep * frame));
  if (pwmDepth > 0 || widthOffset != 0) width = std::clamp(width, .01f, .99f);
  if (!vibrato && !varyingPitch && !runningPhase) {
    raw = pitchedSample(partial.waveform, width, step, step * frame);
    return partial.gain * raw;
  }

  const double vibratoMultiplier = vibrato ? std::exp2(vibratoCents(frame) * vibratoScale / 1200.0) : 1.0;
  const double tunedStep = step * pitchMultiplier * vibratoMultiplier;
  // A pitch lane can start during a note, which then continues from its current phase.
  if (!runningPhase && frame > 0) phase = std::fmod(step * frame, synth::kTwoPi);
  runningPhase = true;
  lastStep = tunedStep;
  raw = pitchedSample(partial.waveform, width, tunedStep, phase);
  phase += tunedStep;
  wrapFraction = -1;
  if (phase >= synth::kTwoPi) {
    phase = std::fmod(phase, synth::kTwoPi);
    wrapFraction = phase / tunedStep;
  }
  return partial.gain * raw;
}

float OscillatorVoice::vibratoCents(std::size_t frame) noexcept {
  const double lfoPhase = vibratoStep * frame;
  float modulation;
  if (vibrato->waveform == MusicWaveform::Noise) {
    const auto cycle = static_cast<std::size_t>(lfoPhase / synth::kTwoPi);
    if (frame == 0 || cycle != noiseCycle) {
      noiseCycle = cycle;
      heldNoise = vibratoNoise.next();
    }
    modulation = heldNoise;
  } else {
    modulation = pitchedSample(vibrato->waveform, vibrato->pulseWidth, vibratoStep, lfoPhase);
  }

  return vibrato->depthCents * modulation;
}

OscillatorVoice prepareOscillator(const MusicPartial &partial, double frequency,
                                  int pitch, std::size_t index, std::uint32_t seed) noexcept {
  OscillatorVoice voice;
  if (partial.waveform == MusicWaveform::Noise) {
    voice.noise = synth::LfsrNoise(static_cast<std::uint16_t>(0xACE1u + 251u * pitch + 997u * index + seed));
  } else {
    voice.step = synth::kTwoPi * (frequency * partial.ratio) / kRate;
  }
  return voice;
}

OscillatorVoice prepareOscillator(const MusicOscillator &oscillator, double frequency,
                                  int pitch, std::size_t index, std::uint32_t seed) noexcept {
  const double tuned = frequency * std::exp2(oscillator.detuneCents / 1200.0);
  auto voice = prepareOscillator(oscillator.partial, tuned, pitch, index, seed);
  if (oscillator.partial.waveform == MusicWaveform::Pulse) {
    voice.pwmStep = synth::kTwoPi * oscillator.pwmHz / kRate;
    voice.pwmDepth = oscillator.pwmDepth;
  }
  if (oscillator.vibrato && oscillator.vibrato->depthCents != 0.0f &&
      oscillator.partial.waveform != MusicWaveform::Noise) {
    voice.vibrato = &*oscillator.vibrato;
    voice.vibratoStep = synth::kTwoPi * voice.vibrato->rateHz / kRate;
    voice.vibratoNoise = synth::LfsrNoise(static_cast<std::uint16_t>(0xB4C1u + 251u * pitch + 997u * index + seed));
  }
  return voice;
}

std::vector<float> portamentoOffsets(const MusicTrack &track, double secondsPerBeat,
                                    std::size_t loopFrames) {
  struct TimedNote {
    std::size_t index;
    std::size_t onset;
    std::size_t gate;
  };
  std::vector<TimedNote> order;
  order.reserve(track.notes.size());
  std::size_t longestGate = 0;
  for (std::size_t i = 0; i < track.notes.size(); ++i) {
    const auto &note = track.notes[i];
    const auto gate = frames(note.duration * secondsPerBeat);
    order.push_back({i, frames(note.beat * secondsPerBeat) % loopFrames, gate});
    longestGate = std::max(longestGate, gate);
  }
  std::stable_sort(order.begin(), order.end(), [](const TimedNote &a, const TimedNote &b) {
    return a.onset < b.onset;
  });
  std::vector<float> offsets(order.size());
  for (std::size_t i = 0; i < order.size(); ++i) {
    const auto &current = order[i];
    for (std::size_t ago = 1; ago < order.size(); ++ago) {
      const auto &previous = order[(i + order.size() - ago) % order.size()];
      if (previous.onset == current.onset) continue;
      const auto elapsed = (current.onset + loopFrames - previous.onset) % loopFrames;
      if (elapsed > longestGate) break;
      if (elapsed <= previous.gate && track.notes[previous.index].velocity > 0) {
        offsets[current.index] = 100.0f * (track.notes[previous.index].pitch - track.notes[current.index].pitch);
        break;
      }
    }
  }
  return offsets;
}

void MusicVoice::start(const MusicNote &note, const MusicInstrument &patch,
                       const synth::VoiceFilter &preparedFilter,
                       const MusicPitchStepper &preparedStepper, std::size_t gate,
                       std::uint64_t clock, float startCents, std::uint32_t seed,
                       bool filtered) noexcept {
  instrument_ = &patch;
  const double frequency = 440.0 * std::exp2((note.pitch - 69) / 12.0);
  const auto &osc = patch.oscillators;
  if (osc) {
    voices_[0] = prepareOscillator(osc->a, frequency, note.pitch, 0, seed);
    if (osc->bEnabled) {
      voices_[1] = prepareOscillator(osc->b, frequency, note.pitch, 1, seed);
      bVelocityGain_ = std::lerp(1.0f, note.velocity, osc->bVelocityAmount);
    }
  } else {
    for (std::size_t i = 0; i < patch.partials.size(); ++i) {
      voices_[i] = prepareOscillator(patch.partials[i], frequency, note.pitch, i, seed);
    }
  }
  gate_ = gate;
  gateSeconds_ = static_cast<float>(gate / kRate);
  filtered_ = filtered;
  length_ = gate + frames(voiceRelease(patch, filtered));
  filter_ = preparedFilter;
  separateFilters_ = filtered && osc && osc->bEnabled && osc->a.filterRouting != osc->b.filterRouting;
  if (filtered) {
    filter_.noteOn(note.pitch, note.velocity, osc ? osc->a.filterRouting : synth::FilterRouting{});
    if (separateFilters_) {
      filterB_ = preparedFilter;
      filterB_.noteOn(note.pitch, note.velocity, osc->b.filterRouting);
    }
  }
  pitchStepper_ = preparedStepper;
  pitchStepper_.noteOn(clock);
  startCents_ = startCents;
  velocity_ = note.velocity;
  frame_ = 0;
}

void MusicVoice::release() noexcept {
  constexpr std::size_t kShortestGate = 480;
  const auto gate = std::max(frame_, kShortestGate);
  if (gate >= gate_) return;
  length_ -= gate_ - gate;
  gate_ = gate;
  gateSeconds_ = static_cast<float>(gate / kRate);
}

void MusicVoice::holdFor(std::size_t frames) noexcept {
  if (frames == 0) return release();
  const auto gate = frame_ + frames;
  length_ = length_ - gate_ + gate;
  gate_ = gate;
  gateSeconds_ = static_cast<float>(gate / kRate);
}

// Called immediately after start() with a new patch. Preserve elapsed gate
// time and oscillator continuity without replaying the note from its onset.
void MusicVoice::resume(const MusicVoice &old, std::uint64_t clock) noexcept {
  frame_ = old.frame_;
  pitchStepper_.resume(clock, frame_);
  if (filtered_ && old.filtered_) {
    filter_.resumeFrom(old.filter_);
    if (separateFilters_) filterB_.resumeFrom(old.separateFilters_ ? old.filterB_ : old.filter_);
  }
  const auto count = instrument_->oscillators ? 1u + instrument_->oscillators->bEnabled
                                               : instrument_->partials.size();
  for (std::size_t i = 0; i < count; ++i) {
    auto &source = voices_[i];
    const auto &prior = old.voices_[i];
    source.phase = prior.runningPhase ? prior.phase : std::fmod(prior.step * frame_, synth::kTwoPi);
    source.runningPhase = true;
    source.noise = prior.noise;
    source.vibratoNoise = prior.vibratoNoise;
    source.noiseCycle = prior.noiseCycle;
    source.heldNoise = prior.heldNoise;
  }
}

float MusicVoice::next(const VoiceModulation *modulation) noexcept {
  const VoiceModulation mod = modulation ? *modulation : VoiceModulation{};
  const auto &instrument = *instrument_;
  const auto &osc = instrument.oscillators;
  const auto frame = frame_++;
  const float time = static_cast<float>(frame / kRate);
  const float envelope = instrument.envelope.level(time, gateSeconds_);
  const bool glide = startCents_ != 0.0f;
  const bool stepped = pitchStepper_.active();
  const bool varyingPitch = glide || stepped || mod.varyingPitch;
  double pitchMultiplier = stepped ? pitchStepper_.nextMultiplier() : 1.0;
  pitchMultiplier *= mod.pitch;
  if (glide) {
    const float cents = startCents_ * std::max(0.0f, 1.0f - time / instrument.portamento.seconds);
    pitchMultiplier *= std::exp2(cents / 1200.0);
  }
  float wave = 0, waveB = 0;
  if (osc) {
    const bool sync = osc->bEnabled && osc->hardSync &&
        osc->a.partial.waveform != MusicWaveform::Noise && osc->b.partial.waveform != MusicWaveform::Noise;
    wave = voices_[0].sample(osc->a.partial, frame, varyingPitch || sync, pitchMultiplier,
                             mod.pulseWidth, mod.vibrato) * envelope;
    if (osc->bEnabled) {
      const float bEnvelope = osc->bEnvelope ? osc->bEnvelope->level(time, gateSeconds_) : envelope;
      waveB = voices_[1].sample(osc->b.partial, frame, varyingPitch || sync, pitchMultiplier,
                                mod.pulseWidth, mod.vibrato) * bEnvelope * bVelocityGain_ * mod.sourceB;
      if (sync && voices_[0].wrapFraction >= 0)
        voices_[1].phase = voices_[1].lastStep * voices_[0].wrapFraction;
      if (osc->ringMod) waveB *= voices_[0].raw;
      if (!separateFilters_) wave += waveB;
    }
  } else {
    for (std::size_t i = 0; i < instrument.partials.size(); ++i) {
      wave += voices_[i].sample(instrument.partials[i], frame, varyingPitch, pitchMultiplier,
                                 mod.pulseWidth, mod.vibrato);
    }
  }
  if (filtered_) {
    const float filterLevel = instrument.filterEnvelope
        ? instrument.filterEnvelope->level(time, gateSeconds_) : envelope;
    const auto filtered = [&](synth::VoiceFilter &filter, float sample) {
      return modulation ? filter.process(sample, filterLevel, mod.cutoff, mod.resonance)
                        : filter.process(sample, filterLevel);
    };
    wave = filtered(filter_, wave);
    if (separateFilters_) wave += filtered(filterB_, waveB);
  }
  return osc ? wave * velocity_ : wave * velocity_ * envelope;
}

void validateAutomation(const MusicTrackAutomation &automation, double loopBeats, std::size_t track) {
  const auto validatePoints = [loopBeats, track](const auto &points, const std::string &lane,
                                                 float minimum, float maximum = 1) {
    double previous = -1;
    for (std::size_t i = 0; i < points.size(); ++i) {
      const auto &point = points[i];
      const char *reason = !inRange(point.beat, 0, loopBeats) ? "beat is outside the score"
          : point.beat <= previous ? "beats must increase"
          : !inRange(point.value, minimum, maximum) ? "value is out of range"
          : nullptr;
      if (reason) {
        throw std::invalid_argument("Invalid music automation point: track " + std::to_string(track) + ", " +
                                    lane + " lane, point " + std::to_string(i) + " (beat " +
                                    std::to_string(point.beat) + ", value " + std::to_string(point.value) +
                                    "): " + reason);
      }
      previous = point.beat;
    }
  };
  validatePoints(automation.gain, "gain", 0);
  validatePoints(automation.pan, "pan", -1);
  static constexpr const char *kNames[kParameterCount] = {
      "Pitch", "FilterCutoff", "FilterResonance", "PulseWidth", "VibratoDepth", "OscillatorBLevel"};
  std::array<bool, kParameterCount> seen{};
  for (const auto &lane : automation.parameters) {
    const auto range = musicParameterRange(lane.parameter);
    const auto index = static_cast<std::size_t>(lane.parameter);
    if (std::exchange(seen[index], true)) {
      throw std::invalid_argument("Duplicate music parameter lane: track " + std::to_string(track) + ", " +
                                  kNames[index]);
    }
    validatePoints(lane.points, kNames[index], range.minimum, range.maximum);
  }
}

void validateDucking(const std::vector<MusicDucking> &ducking, std::size_t tracks) {
  for (std::size_t i = 0; i < ducking.size(); ++i) {
    const auto &duck = ducking[i];
    const bool duplicate = std::any_of(ducking.begin(), ducking.begin() + static_cast<std::ptrdiff_t>(i),
                                       [&](const auto &other) { return other.track == duck.track; });
    if (duck.track >= tracks || duck.source >= tracks || duplicate || !inRange(duck.depth, 0, 1) ||
        !inRange(duck.attackSeconds, .001f, .5f) || !inRange(duck.releaseSeconds, .01f, 2)) {
      throw std::invalid_argument("Invalid music ducking: entry " + std::to_string(i));
    }
  }
}

void validateDelayBeats(const std::vector<double> &beats) {
  for (std::size_t i = 0; i < beats.size(); ++i) {
    if (!inRange(beats[i], 0, 1e6))
      throw std::invalid_argument("Invalid music delay length in beats: track " + std::to_string(i));
  }
}

synth::DelaySettings syncedDelay(synth::DelaySettings settings, double beats, double secondsPerBeat) noexcept {
  if (beats > 0) settings.seconds = std::clamp(static_cast<float>(beats * secondsPerBeat), .005f, 2.0f);
  return settings;
}

void Ducker::trigger(const MusicDucking &settings, float velocity) noexcept {
  // A softer hit during a deeper dip restarts the recovery from where it is.
  target_ = std::max(amount_, settings.depth * velocity);
  rise_ = (target_ - amount_) / static_cast<float>(frames(settings.attackSeconds));
  releaseFrames_ = frames(settings.releaseSeconds);
  attacking_ = true;
}

float Ducker::next() noexcept {
  if (attacking_) {
    amount_ += rise_;
    if (rise_ <= 0 || amount_ >= target_) {
      amount_ = target_;
      fall_ = target_ / static_cast<float>(releaseFrames_);
      attacking_ = false;
    }
  } else if (amount_ > 0) {
    amount_ = std::max(0.0f, amount_ - fall_);
  }
  return 1 - amount_;
}

ParameterCurves::ParameterCurves(const MusicTrackAutomation &automation, double secondsPerBeat) {
  for (const auto &lane : automation.parameters) {
    if (lane.points.empty()) continue;
    curves_[static_cast<std::size_t>(lane.parameter)].emplace(
        MixCurve{lane.points, musicParameterRange(lane.parameter).neutral, secondsPerBeat});
  }
}

void ParameterCurves::rewind() noexcept {
  for (auto &curve : curves_)
    if (curve) curve->next = 0;
}

void ParameterCurves::seek(std::size_t frame) noexcept {
  for (auto &curve : curves_)
    if (curve) curve->seek(frame);
}

VoiceModulation difference(const VoiceModulation &from, const VoiceModulation &to) noexcept {
  return {.pitch = from.pitch - to.pitch, .cutoff = from.cutoff - to.cutoff,
          .resonance = from.resonance - to.resonance, .pulseWidth = from.pulseWidth - to.pulseWidth,
          .vibrato = from.vibrato - to.vibrato, .sourceB = from.sourceB - to.sourceB};
}

void addScaled(VoiceModulation &target, const VoiceModulation &change, float weight) noexcept {
  target.varyingPitch |= change.pitch != 0;
  target.pitch += change.pitch * weight;
  target.cutoff += change.cutoff * weight;
  target.resonance += change.resonance * weight;
  target.pulseWidth += change.pulseWidth * weight;
  target.vibrato += change.vibrato * weight;
  target.sourceB += change.sourceB * weight;
}

VoiceModulation ParameterCurves::at(std::size_t frame) noexcept {
  VoiceModulation result;
  const auto curve = [this](MusicParameter parameter) -> auto & {
    return curves_[static_cast<std::size_t>(parameter)];
  };
  if (auto &lane = curve(MusicParameter::Pitch)) {
    result.varyingPitch = true;
    result.pitch = std::exp2(lane->at(frame) / 12.0);
  }
  if (auto &lane = curve(MusicParameter::FilterCutoff)) result.cutoff = std::exp2(lane->at(frame));
  if (auto &lane = curve(MusicParameter::FilterResonance)) result.resonance = lane->at(frame);
  if (auto &lane = curve(MusicParameter::PulseWidth)) result.pulseWidth = lane->at(frame);
  if (auto &lane = curve(MusicParameter::VibratoDepth)) result.vibrato = lane->at(frame);
  if (auto &lane = curve(MusicParameter::OscillatorBLevel)) result.sourceB = lane->at(frame);
  return result;
}

void MixCurve::seek(std::size_t frame) noexcept {
  next = static_cast<std::size_t>(std::ranges::partition_point(points, [&](const MusicMixPoint &point) {
    return frames(point.beat * secondsPerBeat) <= frame;
  }) - points.begin());
}

float MixCurve::at(std::size_t frame) noexcept {
  while (next < points.size() && frames(points[next].beat * secondsPerBeat) <= frame) ++next;
  if (next == 0) return fallback;
  const auto level = [this](const MusicMixPoint &point) {
    return point.useTrackSetting ? fallback : point.value;
  };
  const auto &last = points[next - 1];
  if (!last.linearToNext || next == points.size()) return level(last);
  const auto start = frames(last.beat * secondsPerBeat);
  const auto end = frames(points[next].beat * secondsPerBeat);
  return std::lerp(level(last), level(points[next]), static_cast<float>(frame - start) / (end - start));
}

// Automation applies to the mixed dry track, including any wrapped releases.
void applyTrackAutomation(std::span<synth::StereoFrame> dry, const MusicTrack &track,
                          const MusicTrackAutomation &automation, double secondsPerBeat) {
  MixCurve gain{automation.gain, track.gain, secondsPerBeat};
  MixCurve pan{automation.pan, track.pan, secondsPerBeat};
  for (std::size_t frame = 0; frame < dry.size(); ++frame) {
    const float mono = dry[frame].left * gain.at(frame);
    float left, right;
    synth::constantPowerGains(pan.at(frame), left, right);
    dry[frame] = {mono * left, mono * right};
  }
}

void mixNote(std::vector<synth::StereoFrame> &mix, const MusicNote &note,
             const MusicInstrument &instrument, double secondsPerBeat,
             float left, float right, const synth::VoiceFilterSettings &settings, float startCents,
             const MusicPitchStepper &pitchStepper, std::uint32_t noiseSeed,
             std::optional<ParameterCurves> curves) {
  std::size_t position = frames(note.beat * secondsPerBeat) % mix.size();
  MusicVoice voice;
  voice.start(note, instrument, synth::VoiceFilter(settings), pitchStepper,
              frames(note.duration * secondsPerBeat), position, startCents, noiseSeed,
              filterEnabled(settings));
  while (voice.active()) {
    VoiceModulation modulation;
    if (curves) modulation = curves->at(position);
    const float sample = voice.next(curves ? &modulation : nullptr);
    mix[position].left += sample * left;
    mix[position].right += sample * right;
    if (++position == mix.size()) {
      position = 0;
      if (curves) curves->rewind();
    }
  }
}

} // namespace detail

MusicParameterRange musicParameterRange(MusicParameter parameter) {
  switch (parameter) {
  case MusicParameter::Pitch: return {-24, 24, 0};
  case MusicParameter::FilterCutoff: return {-6, 6, 0};
  case MusicParameter::FilterResonance: return {-1, 1, 0};
  case MusicParameter::PulseWidth: return {-.49f, .49f, 0};
  case MusicParameter::VibratoDepth:
  case MusicParameter::OscillatorBLevel: return {0, 1, 1};
  }
  throw std::invalid_argument("Unknown music parameter");
}

double musicBeatsPerBar(MusicTimeSignature meter) {
  if (meter.numerator < 1 || meter.numerator > 32 ||
      (meter.denominator != 2 && meter.denominator != 4 &&
       meter.denominator != 8 && meter.denominator != 16)) {
    throw std::invalid_argument("Invalid music time signature");
  }
  return 4.0 * meter.numerator / meter.denominator;
}

int musicStepsPerBar(MusicTimeSignature meter) {
  return static_cast<int>(4 * musicBeatsPerBar(meter));
}

double musicLoopBeats(const MusicSequence &sequence) {
  const double barBeats = musicBeatsPerBar(sequence.timeSignature);
  return sequence.loopBars > 0 ? sequence.loopBars * barBeats : sequence.loopBeats;
}

std::uint32_t deriveMusicSeed(std::uint32_t seed, std::uint32_t track, std::uint32_t step) noexcept {
  auto value = seed ^ (0x9e3779b9u * (track + 1)) ^ (0x85ebca6bu * (step + 1));
  value = (value ^ (value >> 16)) * 0x7feb352du;
  value = (value ^ (value >> 15)) * 0x846ca68bu;
  return value ^ (value >> 16);
}

namespace {
std::vector<std::int16_t> renderCycle(const MusicSequence &sequence, const MusicLoopEffects &effects,
                                      bool wraps);
}

double musicTailSeconds(const MusicSequence &sequence, const MusicLoopEffects &effects) {
  const double secondsPerBeat = 60.0 / sequence.bpm;
  const double end = musicLoopBeats(sequence);
  double tail = 0;
  for (std::size_t i = 0; i < sequence.tracks.size(); ++i) {
    const auto &track = sequence.tracks[i];
    const auto &instrument = sequence.instruments.at(track.instrument);
    const double release =
        detail::voiceRelease(instrument, detail::filterEnabled(detail::trackFilter(sequence, effects, track.instrument)));
    double last = -1;
    for (const auto &note : track.notes)
      if (note.velocity > 0) last = std::max(last, (note.beat + note.duration - end) * secondsPerBeat + release);
    if (last == -1) continue;
    if (i < effects.delays.size() && effects.delays[i].wet > 0) {
      const auto echo = detail::syncedDelay(effects.delays[i],
          i < effects.delayBeats.size() ? effects.delayBeats[i] : 0, secondsPerBeat);
      constexpr double kSilence = 1e-4;
      const double repeats = echo.feedback > 0 ? std::ceil(std::log(kSilence) / std::log(echo.feedback)) : 0;
      last += echo.seconds * (1 + repeats);
    }
    tail = std::max(tail, last);
  }
  // The decay time reaches -60 dB. Continue to about -90 dB.
  if (effects.reverb.wet > 0) tail += 1.5 * effects.reverb.decaySeconds;
  return tail;
}

std::vector<std::int16_t> renderMusicOnce(const MusicSequence &sequence, const MusicLoopEffects &effects) {
  detail::validate(sequence, effects, 60.0 / sequence.bpm);
  detail::validateDelayBeats(effects.delayBeats);
  auto padded = sequence;
  padded.loopStartBeat = 0;
  padded.loopBars = 0;
  padded.loopBeats = musicLoopBeats(sequence) + musicTailSeconds(sequence, effects) * sequence.bpm / 60.0;
  return renderCycle(padded, effects, false);
}

std::vector<std::int16_t> renderMusicLoop(const MusicSequence &sequence) {
  return renderMusicLoop(sequence, {});
}

std::vector<std::int16_t> renderMusicLoop(const MusicSequence &sequence,
                                         const MusicLoopEffects &effects) {
  if (sequence.loopStartBeat != 0) {
    throw std::invalid_argument("A music loop start needs real-time playback");
  }
  return renderCycle(sequence, effects, true);
}

namespace {

/// Turn the track down at every source note. A loop starts with the previous cycle's recovery.
void applyDucking(std::vector<synth::StereoFrame> &frames, const MusicTrack &source,
                  const MusicDucking &settings, double secondsPerBeat, bool wraps) {
  std::vector<float> hits(frames.size(), 0.0f);
  for (const auto &note : source.notes) {
    const auto onset = detail::frames(note.beat * secondsPerBeat) % frames.size();
    hits[onset] = std::max(hits[onset], note.velocity);
  }
  detail::Ducker ducker;
  for (int cycle = wraps ? 0 : 1; cycle < 2; ++cycle) {
    for (std::size_t i = 0; i < frames.size(); ++i) {
      if (hits[i] > 0) ducker.trigger(settings, hits[i]);
      const float gain = ducker.next();
      if (cycle == 0) continue;
      frames[i].left *= gain;
      frames[i].right *= gain;
    }
  }
}

std::vector<std::int16_t> renderCycle(const MusicSequence &sequence, const MusicLoopEffects &effects,
                                      bool wraps) {
  const double secondsPerBeat = 60.0 / sequence.bpm;
  detail::validate(sequence, effects, secondsPerBeat);
  if (effects.filters.size() > sequence.instruments.size() ||
      effects.delays.size() > sequence.tracks.size() ||
      effects.automation.size() > sequence.tracks.size()) {
    throw std::invalid_argument("Music effects refer to missing instruments or tracks");
  }
  for (const auto &filter : effects.filters) (void)synth::VoiceFilter(filter);
  detail::validateDelayBeats(effects.delayBeats);
  if (effects.delayBeats.size() > sequence.tracks.size()) {
    throw std::invalid_argument("Music effects refer to missing instruments or tracks");
  }
  detail::validateDucking(effects.ducking, sequence.tracks.size());
  std::vector<synth::DelaySettings> delays = effects.delays;
  for (std::size_t i = 0; i < delays.size(); ++i) {
    delays[i] = detail::syncedDelay(delays[i], i < effects.delayBeats.size() ? effects.delayBeats[i] : 0,
                                    secondsPerBeat);
    synth::applyLoopDelay({}, delays[i]);
  }
  for (std::size_t i = 0; i < effects.automation.size(); ++i)
    detail::validateAutomation(effects.automation[i], musicLoopBeats(sequence), i);
  synth::applyLoopReverb({}, effects.reverb);

  std::vector<synth::StereoFrame> mix(detail::frames(musicLoopBeats(sequence) * secondsPerBeat));
  {
    std::vector<synth::StereoFrame> scratch;
    for (std::size_t i = 0; i < sequence.tracks.size(); ++i) {
      const auto &track = sequence.tracks[i];
      const auto &instrument = sequence.instruments[track.instrument];
      const auto &filter = detail::trackFilter(sequence, effects, track.instrument);
      const bool delayed = i < delays.size() && delays[i].wet != 0.0f;
      const auto duck = std::ranges::find(effects.ducking, i, &MusicDucking::track);
      const bool ducked = duck != effects.ducking.end();
      const bool automated = i < effects.automation.size() &&
          (!effects.automation[i].gain.empty() || !effects.automation[i].pan.empty());
      const bool separate = delayed || automated || ducked;
      if (separate) scratch.assign(mix.size(), {});
      auto &target = separate ? scratch : mix;
      float left, right;
      synth::constantPowerGains(track.pan, left, right);
      const auto offsets = instrument.portamento.enabled
          ? detail::portamentoOffsets(track, secondsPerBeat, mix.size()) : std::vector<float>{};
      std::optional<detail::ParameterCurves> curves;
      if (i < effects.automation.size() &&
          std::ranges::any_of(effects.automation[i].parameters,
                              [](const auto &lane) { return !lane.points.empty(); })) {
        curves.emplace(effects.automation[i], secondsPerBeat);
      }
      const MusicPitchStepper pitchStepper(instrument.pitchSequencer);
      for (std::size_t n = 0; n < track.notes.size(); ++n) {
        const auto noiseSeed = effects.noiseSeed
            ? deriveMusicSeed(*effects.noiseSeed, static_cast<std::uint32_t>(i),
                              static_cast<std::uint32_t>(n)) : 0u;
        detail::mixNote(target, track.notes[n], instrument, secondsPerBeat,
                        automated ? 1.0f : left * track.gain,
                        automated ? 0.0f : right * track.gain, filter,
                        offsets.empty() ? 0.0f : offsets[n], pitchStepper, noiseSeed, curves);
      }
      if (automated) {
        detail::applyTrackAutomation(scratch, track, effects.automation[i], secondsPerBeat);
      }
      if (ducked) applyDucking(scratch, sequence.tracks[duck->source], *duck, secondsPerBeat, wraps);
      if (delayed) synth::applyLoopDelay(scratch, delays[i]);
      if (!separate) continue;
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

} // namespace

} // namespace thengine::audio
