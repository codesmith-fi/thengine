#include "audio/MusicLoopStream.h"
#include "thengine/audio/MusicSequencer.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>

using namespace thengine::audio;

namespace {
#define CHECK(condition)                                                        \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::cerr << "FAIL line " << __LINE__ << ": " #condition "\n";             \
      std::exit(1);                                                            \
    }                                                                          \
  } while (0)

constexpr std::size_t kRate = synth::kSampleRate;

MusicSequence testScore() {
  MusicSequence score;
  score.bpm = 60;
  score.loopBeats = 2;
  score.instruments.push_back({{.01f, 0, 1, .2f}, {{1, 1}}});
  return score;
}

int risingCrossings(const std::vector<std::int16_t> &pcm, std::size_t channel,
                    std::size_t start = kRate / 20, std::size_t end = kRate / 4) {
  int count = 0;
  for (std::size_t frame = start; frame < end; ++frame) {
    if (pcm[2 * (frame - 1) + channel] <= 0 && pcm[2 * frame + channel] > 0) ++count;
  }
  return count;
}

void renderPitchTempoAndMix() {
  auto score = testScore();
  score.tracks = {{0, .6f, -1, {{0, .75, 69, 1}}},
                  {0, .6f, 1, {{0, .75, 57, .5f}, {1, .5, 65, .25f}}}};
  const auto pcm = renderMusicLoop(score);
  CHECK(pcm.size() == 4 * kRate);
  CHECK(risingCrossings(pcm, 0) == 88);
  CHECK(risingCrossings(pcm, 1) == 44);
  CHECK(std::abs(pcm[2 * 12006]) > std::abs(pcm[2 * 12006 + 1]));
  CHECK(pcm[2 * (kRate - 1)] == 0 && pcm[2 * (kRate - 1) + 1] == 0);
  CHECK(pcm[2 * kRate] == 0 && pcm[2 * kRate + 1] == 0);
  CHECK(pcm[2 * (kRate + 1201)] == 0 && pcm[2 * (kRate + 1201) + 1] != 0);

  score.bpm = 120;
  CHECK(renderMusicLoop(score).size() == 2 * kRate);
  score.tracks.front().notes.front().pitch = 128;
  bool rejected = false;
  try {
    (void)renderMusicLoop(score);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  CHECK(rejected);
}

void renderTailsAcrossLoopBoundary() {
  auto score = testScore();
  score.tracks = {{0, .4f, 0, {{0, .25, 60, 1}}}};
  auto expected = renderMusicLoop(score);
  score.tracks.front().notes.front().beat = 1.75;
  const auto wrapped = renderMusicLoop(score);

  const auto offset = static_cast<std::ptrdiff_t>(kRate / 2);
  std::rotate(expected.begin(), expected.begin() + offset, expected.end());
  CHECK(expected == wrapped);
  CHECK(wrapped[0] != 0);
  CHECK(std::abs(wrapped[0] - wrapped[wrapped.size() - 2]) < 400);
}

void renderOptionalEffects() {
  auto score = testScore();
  score.tracks = {{0, .3f, -1, {{0, .1, 69, 1}}},
                  {0, .3f, 1, {{0, .1, 57, 1}}}};
  const auto dry = renderMusicLoop(score);
  CHECK(dry == renderMusicLoop(score, {}));

  MusicLoopEffects effects;
  effects.delays = {{.seconds = .5f, .feedback = 0, .wet = .6f}};
  const auto echoed = renderMusicLoop(score, effects);
  CHECK(std::equal(echoed.begin(), echoed.begin() + kRate, dry.begin()));
  const auto frame = 2 * (kRate / 2 + 1201);
  CHECK(dry[frame] == 0 && echoed[frame] != 0 && echoed[frame + 1] == 0);

  effects.filters = {{.lowPassHz = 100.0f, .lowPassPeakHz = 300.0f}};
  effects.reverb = {.size = .9f, .decaySeconds = .9f, .dampingHz = 3500.0f, .wet = .35f};
  const auto processed = renderMusicLoop(score, effects);
  CHECK(processed.size() == dry.size() && processed != echoed);
  CHECK(processed[frame + 1] != 0);
}

void renderPartialWaveforms() {
  auto score = testScore();
  score.tracks = {{0, .35f, -1, {{0, .5, 69, 1}}}};
  const auto sine = renderMusicLoop(score);
  auto &partial = score.instruments.front().partials.front();
  partial.waveform = MusicWaveform::Sine;
  CHECK(renderMusicLoop(score) == sine);

  std::vector<std::vector<std::int16_t>> waveforms{sine};
  for (const auto waveform : {MusicWaveform::Triangle, MusicWaveform::Saw,
                              MusicWaveform::Pulse, MusicWaveform::Noise}) {
    partial.waveform = waveform;
    auto pcm = renderMusicLoop(score);
    CHECK(std::ranges::any_of(pcm, [](auto sample) { return sample != 0; }));
    CHECK(std::ranges::find(waveforms, pcm) == waveforms.end());
    if (waveform != MusicWaveform::Noise) CHECK(risingCrossings(pcm, 0) == 88);
    waveforms.push_back(std::move(pcm));
  }
  CHECK(renderMusicLoop(score) == waveforms.back());
  partial.ratio = 3.0f;
  CHECK(renderMusicLoop(score) == waveforms.back());

  partial = {1, 1, MusicWaveform::Pulse, .25f};
  CHECK(renderMusicLoop(score) != waveforms[3]);
  score.instruments.front().partials.push_back({1, .2f, MusicWaveform::Noise});
  const auto combined = renderMusicLoop(score);
  CHECK(combined == renderMusicLoop(score));
  score.instruments.front().partials.pop_back();
  CHECK(combined != renderMusicLoop(score));

  score.tracks.front().notes.front().pitch = 127;
  score.instruments.front().partials.front() = {16, 1, MusicWaveform::Pulse};
  const auto aboveNyquist = renderMusicLoop(score);
  CHECK(std::ranges::all_of(aboveNyquist, [](auto sample) { return sample == 0; }));
}

double energy(const std::vector<std::int16_t> &pcm, double start, double end) {
  double total = 0;
  for (auto frame = static_cast<std::size_t>(start * kRate); frame < end * kRate; ++frame) {
    const double sample = pcm[2 * frame];
    total += sample * sample;
  }
  return total;
}

void renderDualOscillators() {
  auto score = testScore();
  score.tracks = {{0, .35f, -1, {{0, .5, 69, 1}}}};
  const auto legacy = renderMusicLoop(score);
  auto &instrument = score.instruments.front();
  auto &osc = instrument.oscillators.emplace();
  osc.b.partial = {.ratio = 2, .gain = .3f, .waveform = MusicWaveform::Pulse, .pulseWidth = .2f};
  instrument.partials.clear();
  CHECK(renderMusicLoop(score) == legacy);
  osc.bEnabled = true;
  const auto both = renderMusicLoop(score);
  CHECK(both != legacy);
  osc.a.partial.waveform = MusicWaveform::Triangle;
  CHECK(renderMusicLoop(score) != both);
  osc.a.partial.gain = 0;
  osc.b.partial = {};
  const auto tuned = renderMusicLoop(score);
  CHECK(risingCrossings(tuned, 0) == 88);
  osc.b.detuneCents = 100;
  CHECK(risingCrossings(renderMusicLoop(score), 0) == 93);
  osc.b.detuneCents = 0;

  osc.bEnvelope = synth::Adsr{.attack = .15f, .decay = 0, .sustain = 1, .release = .4f};
  const auto withEnvelope = renderMusicLoop(score);
  CHECK(energy(withEnvelope, .02, .04) < .1 * energy(tuned, .02, .04));
  CHECK(energy(withEnvelope, .75, .85) > 0 && energy(tuned, .75, .85) == 0);

  auto &note = score.tracks.front().notes.front();
  note.beat = 1.75;
  auto rotated = withEnvelope;
  std::rotate(rotated.begin(), rotated.begin() + kRate / 2, rotated.end());
  CHECK(renderMusicLoop(score) == rotated);
  note.beat = 0;
  note.velocity = .5f;
  const auto fixedBlend = renderMusicLoop(score);
  osc.bVelocityAmount = 1;
  const auto dynamicBlend = renderMusicLoop(score);
  const double fixedEnergy = energy(fixedBlend, .2, .4);
  const double dynamicEnergy = energy(dynamicBlend, .2, .4);
  CHECK(dynamicEnergy > .24 * fixedEnergy && dynamicEnergy < .26 * fixedEnergy);

  osc.bVelocityAmount = 1.1f;
  bool rejected = false;
  try {
    (void)renderMusicLoop(score);
  } catch (const std::invalid_argument &) {
    rejected = true;
  }
  CHECK(rejected);
}

void renderOscillatorVibrato() {
  auto score = testScore();
  score.tracks = {{0, .35f, -1, {{0, .5, 69, 1}}}};
  auto &osc = score.instruments.front().oscillators.emplace();
  const auto dry = renderMusicLoop(score);
  osc.a.vibrato = MusicVibrato{.waveform = MusicWaveform::Pulse, .rateHz = 1};
  CHECK(renderMusicLoop(score) == dry);
  osc.a.vibrato->depthCents = 200;
  const auto slowPulse = renderMusicLoop(score);
  CHECK(risingCrossings(slowPulse, 0) > 95);
  osc.a.vibrato->rateHz = 10;
  const auto fastPulse = renderMusicLoop(score);
  CHECK(risingCrossings(fastPulse, 0) < 92);
  osc.a.vibrato->pulseWidth = .2f;
  CHECK(renderMusicLoop(score) != fastPulse);

  std::vector<std::vector<std::int16_t>> waveforms{dry, fastPulse};
  for (const auto waveform : {MusicWaveform::Sine, MusicWaveform::Triangle,
                              MusicWaveform::Saw, MusicWaveform::Noise}) {
    osc.a.vibrato->waveform = waveform;
    auto pcm = renderMusicLoop(score);
    CHECK(std::ranges::find(waveforms, pcm) == waveforms.end());
    CHECK(pcm == renderMusicLoop(score));
    waveforms.push_back(std::move(pcm));
  }
  osc.a.partial.gain = 0;
  osc.bEnabled = true;
  osc.b.vibrato = osc.a.vibrato;
  CHECK(renderMusicLoop(score) != dry);
  osc.b.vibrato.reset();
  CHECK(renderMusicLoop(score) == dry);
}

void renderLegatoPortamento() {
  auto score = testScore();
  auto &instrument = score.instruments.front();
  instrument.envelope.release = .001f;
  score.tracks = {{0, .35f, -1, {{0, .5, 57, 1}, {.5, .6, 69, 1}}}};
  const auto straight = renderMusicLoop(score);
  instrument.portamento = {.enabled = true, .seconds = .3f};
  const auto gliding = renderMusicLoop(score);
  CHECK(risingCrossings(gliding, 0, .55 * kRate, .65 * kRate) < 33);
  CHECK(risingCrossings(straight, 0, .55 * kRate, .65 * kRate) == 44);
  CHECK(risingCrossings(gliding, 0, .9 * kRate, kRate) == 44);
  instrument.oscillators.emplace();
  CHECK(renderMusicLoop(score) == gliding);

  auto &notes = score.tracks.front().notes;
  notes[0].beat = 1.5;
  notes[1].beat = 0;
  auto wrapped = gliding;
  std::rotate(wrapped.begin(), wrapped.begin() + kRate, wrapped.end());
  CHECK(renderMusicLoop(score) == wrapped);
  std::swap(notes[0], notes[1]);
  CHECK(renderMusicLoop(score) == wrapped);

  notes[1].duration = .4;
  const auto detached = renderMusicLoop(score);
  instrument.portamento.enabled = false;
  CHECK(renderMusicLoop(score) == detached);
}

void renderIndependentFilterEnvelope() {
  auto score = testScore();
  score.tracks = {{0, .35f, -1, {{0, .75, 69, 1}}}};
  auto &instrument = score.instruments.front();
  instrument.filter = {.lowPassHz = 30, .lowPassPeakHz = 5000};
  const auto amplitudeDriven = renderMusicLoop(score);
  instrument.filterEnvelope = synth::Adsr{.attack = .6f, .decay = 0, .sustain = 1, .release = .1f};
  const auto openingLowPass = renderMusicLoop(score);
  CHECK(energy(openingLowPass, .02, .04) < .5 * energy(amplitudeDriven, .02, .04));
  CHECK(energy(openingLowPass, .62, .64) > .99 * energy(amplitudeDriven, .62, .64));

  instrument.filter = {.highPassHz = 30, .highPassPeakHz = 8000};
  const auto openingHighPass = renderMusicLoop(score);
  CHECK(energy(openingHighPass, .62, .64) < .1 * energy(openingHighPass, .02, .04));

  instrument.filter.lowPassHz = 9000;
  instrument.filter.lowPassPeakHz = 8500;
  CHECK(renderMusicLoop(score) != openingHighPass);
  const MusicLoopEffects bypass{.filters = {{}}};
  const auto overridden = renderMusicLoop(score, bypass);
  instrument.filter = {};
  CHECK(renderMusicLoop(score) == overridden);
}

constexpr int kPeriod = 331;
struct Capture {
  int frames = 0; // Audio callback thread only.
  std::atomic<int> checked{0};
  std::atomic<bool> bad{false};
};

void SDLCALL capture(void *data, const SDL_AudioSpec *spec, float *buffer, int bytes) {
  auto &state = *static_cast<Capture *>(data);
  if (spec->freq != static_cast<int>(kRate) || spec->channels != 2) {
    state.bad = true;
    return;
  }
  const int frames = bytes / (2 * sizeof(float));
  for (int i = 0; i < frames; ++i) {
    const float expected = float(3000 + state.frames % kPeriod) / 32768.f * .5f;
    if (std::abs(buffer[i * 2] - expected) > .0001f ||
        std::abs(buffer[i * 2 + 1] + expected) > .0001f) state.bad = true;
    ++state.frames;
  }
  state.checked = state.frames;
}

void checkDeviceDrivenPlayback() {
  CHECK(SDL_InitSubSystem(SDL_INIT_AUDIO));
  const SDL_AudioSpec spec{SDL_AUDIO_S16, 2, static_cast<int>(kRate)};
  const auto device = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
  CHECK(device != 0);
  CHECK(SDL_PauseAudioDevice(device));
  Capture samples;
  CHECK(SDL_SetAudioPostmixCallback(device, capture, &samples));

  std::vector<std::int16_t> pcm;
  for (int i = 0; i < kPeriod; ++i) {
    pcm.push_back(static_cast<std::int16_t>(3000 + i));
    pcm.push_back(static_cast<std::int16_t>(-3000 - i));
  }
  MusicLoopStream player;
  player.setVolume(50);
  CHECK(player.play(device, std::move(pcm)));
  CHECK(SDL_ResumeAudioDevice(device));
  // No game updates. Check across several loop wraps and device callbacks.
  for (int attempt = 0; attempt < 100 && samples.checked < 8192; ++attempt) SDL_Delay(10);
  CHECK(SDL_PauseAudioDevice(device));
  CHECK(samples.checked >= 8192 && !samples.bad);
  player.stop();
  SDL_CloseAudioDevice(device);
  SDL_QuitSubSystem(SDL_INIT_AUDIO);
}
} // namespace

int main() {
  renderPitchTempoAndMix();
  renderTailsAcrossLoopBoundary();
  renderOptionalEffects();
  renderPartialWaveforms();
  renderDualOscillators();
  renderOscillatorVibrato();
  renderLegatoPortamento();
  renderIndependentFilterEnvelope();
  checkDeviceDrivenPlayback();
}
