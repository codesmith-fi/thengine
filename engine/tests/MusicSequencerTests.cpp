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

int risingCrossings(const std::vector<std::int16_t> &pcm, std::size_t channel) {
  int count = 0;
  for (std::size_t frame = kRate / 20; frame < kRate / 4; ++frame) {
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
  checkDeviceDrivenPlayback();
}
