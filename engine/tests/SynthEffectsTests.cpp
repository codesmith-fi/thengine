#include "thengine/audio/SynthEffects.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <vector>

using namespace thengine::audio::synth;

namespace {

#define CHECK(condition)                                                        \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::cerr << "FAIL line " << __LINE__ << ": " #condition "\n";             \
      std::exit(1);                                                            \
    }                                                                          \
  } while (0)

float filteredRms(VoiceFilterSettings settings, float frequency, float envelope) {
  VoiceFilter filter(settings);
  double energy = 0.0;
  for (int i = 0; i < 8192; ++i) {
    const float sample = sine(kTwoPi * i * frequency / kSampleRate);
    const float filtered = filter.process(sample, envelope);
    if (i >= 4096) energy += filtered * filtered;
  }
  return static_cast<float>(std::sqrt(energy / 4096.0));
}

void filterResponse() {
  const float high = filteredRms({}, 4000, 0);
  const VoiceFilterSettings swept{.lowPassHz = 250, .lowPassPeakHz = 8000};
  CHECK(filteredRms(swept, 4000, 0) < high * .1f);
  CHECK(filteredRms(swept, 4000, 1) > high * .6f);
  const float low = filteredRms({}, 60, 0);
  CHECK(filteredRms({.highPassHz = 1200}, 60, 0) < low * .1f);
  CHECK(filteredRms({.highPassHz = 1200}, 4000, 0) > high * .85f);
  const VoiceFilterSettings resonant{.lowPassHz = 4000, .resonance = 1};
  CHECK(filteredRms(resonant, 4000, 0) > high * 3);
  const VoiceFilterSettings bp{.bandPassHz = 1000};
  CHECK(filteredRms(bp, 1000, 0) > 5 * filteredRms(bp, 100, 0));
  CHECK(filteredRms(bp, 1000, 0) > 5 * filteredRms(bp, 10000, 0));
  VoiceFilter filter(resonant);
  const auto first = filter.process(1.0f);
  (void)filter.process(0.5f);
  filter.reset();
  CHECK(filter.process(1.0f) == first);
}

void delayImpulse() {
  Delay echo({.seconds = .01f, .feedback = .5f, .wet = .4f});
  for (int i = 0; i <= 1440; ++i) {
    const auto frame = echo.process({i == 0 ? 1.0f : 0.0f, 0.0f});
    const float expected = i == 0 ? 1.0f : i == 480 ? .4f : i == 960 ? .2f : i == 1440 ? .1f : 0.0f;
    CHECK(std::abs(frame.left - expected) < .00001f);
    CHECK(frame.right == 0.0f);
  }
  echo.reset();
  for (int i = 0; i < 960; ++i) CHECK(echo.process({}).left == 0.0f);
}

void delayWrapsAndBypasses() {
  std::vector<StereoFrame> loop(4800);
  loop.back().left = .8f;
  applyLoopDelay(loop, {.seconds = .01f, .feedback = 0, .wet = .5f});
  CHECK(loop.back().left == .8f);
  CHECK(loop[479].left == .4f);
  CHECK(loop[480].left == 0.0f);
  applyLoopReverb(loop, {});
  CHECK(loop[479].left == .4f && loop[480].left == 0.0f);
}

double energyBetween(const std::vector<StereoFrame> &frames, std::size_t first, std::size_t last) {
  double energy = 0.0;
  for (std::size_t i = first; i < last; ++i) {
    energy += frames[i].left * frames[i].left + frames[i].right * frames[i].right;
  }
  return energy;
}

void reverbDecaysAndCarriesThroughLoop() {
  constexpr std::size_t length = 48000;
  std::vector<StereoFrame> dry(length);
  dry[length - 100] = {1, 0};
  const ReverbSettings settings{.size = 1, .decaySeconds = 1.6f, .dampingHz = 3500, .wet = .8f};
  auto wrap = dry;
  applyLoopReverb(wrap, settings);
  CHECK(energyBetween(wrap, 1000, 15000) > .001);
  CHECK(std::ranges::any_of(wrap, [](const auto &frame) { return std::abs(frame.right) > .005f; }));

  auto shifted = dry;
  std::rotate(shifted.begin(), shifted.begin() + 12000, shifted.end());
  applyLoopReverb(shifted, settings);
  for (std::size_t i = 0; i < length; ++i) {
    const auto expected = wrap[(i + 12000) % length];
    CHECK(std::abs(shifted[i].left - expected.left) < .00001f);
    CHECK(std::abs(shifted[i].right - expected.right) < .00001f);
  }

  auto shorter = dry;
  auto shortSettings = settings;
  shortSettings.decaySeconds = .3f;
  applyLoopReverb(shorter, shortSettings);
  CHECK(energyBetween(shorter, 15000, 30000) < energyBetween(wrap, 15000, 30000) * .1);
}

template <typename Make>
void rejects(Make make) {
  try {
    make();
  } catch (const std::invalid_argument &) {
    return;
  }
  CHECK(false);
}

} // namespace

int main() {
  filterResponse();
  delayImpulse();
  delayWrapsAndBypasses();
  reverbDecaysAndCarriesThroughLoop();
  rejects([] { (void)VoiceFilter({.bandPassPeakHz = 500}); });
  rejects([] { (void)VoiceFilter({.lfoOctaves = -1}); });
  rejects([] { (void)VoiceFilter({.resonance = 1.1f}); });
  rejects([] { (void)VoiceFilter({.lowPassPeakHz = 4000}); });
  rejects([] { (void)Delay({.feedback = 1}); });
  rejects([] { (void)Reverb({.dampingHz = std::numeric_limits<float>::quiet_NaN()}); });
}
