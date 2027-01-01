#include "thengine/audio/AudioManager.h"
#include "thengine/audio/LiveInstrument.h"
#include "thengine/audio/RealtimeMusic.h"
#include "audio/RealtimeMusicOutput.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <new>
#include <ranges>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace thengine::audio;

namespace {
thread_local bool forbidAllocation = false;
}

void *operator new(std::size_t size) {
  if (forbidAllocation) std::abort();
  if (auto *memory = std::malloc(size > 0 ? size : 1)) return memory;
  throw std::bad_alloc();
}

void *operator new[](std::size_t size) { return ::operator new(size); }

void operator delete[](void *memory) noexcept { std::free(memory); }
void operator delete[](void *memory, std::size_t) noexcept { std::free(memory); }
void operator delete(void *memory) noexcept { std::free(memory); }
void operator delete(void *memory, std::size_t) noexcept { std::free(memory); }

namespace {
#define CHECK(condition)                                                        \
  do {                                                                         \
    if (!(condition)) {                                                        \
      std::cerr << "FAIL line " << __LINE__ << ": " #condition << "\n";             \
      std::exit(1);                                                            \
    }                                                                          \
  } while (0)

constexpr std::size_t kRate = synth::kSampleRate;

void render(RealtimeMusic &player, std::span<synth::StereoFrame> out) {
  forbidAllocation = true;
  player.render(out);
  forbidAllocation = false;
}

MusicSequence score() {
  MusicSequence song;
  song.bpm = 60;
  song.loopBeats = .1;
  song.instruments = {{{.001f, 0, 1, .02f}, {{1, .2f}}}};
  song.tracks = {{0, 1, -1, {{0, .1, 69, 1}}}, {0, 0, 1, {{0, .1, 69, 1}}}};
  return song;
}

void modulationParity() {
  auto song = score();
  song.loopBeats = .3; // Keep release and filter tails inside the first loop.
  song.tracks.front().gain = .1f; // Avoid offline peak normalization and real-time clipping.
  auto &patch = song.instruments.front();
  auto &osc = patch.oscillators.emplace();
  osc.bEnabled = osc.ringMod = osc.hardSync = true;
  osc.b.partial = {1.4f, .2f, MusicWaveform::Pulse};
  osc.b.pwmDepth = .2f;
  osc.a.filterRouting.lfo = false;
  patch.filter = {.resonance = .4f, .keyTrack = .2f, .velocityResonance = .25f,
                  .lfoOctaves = 2, .bandPassHz = 500};
  RealtimeMusic player(song);
  std::vector<synth::StereoFrame> data(3 * kRate / 10);
  render(player, data);
  const auto offline = renderMusicLoop(song);
  for (std::size_t i = 0; i < data.size(); ++i) {
    CHECK(synth::floatToS16(data[i].left) == offline[2 * i]);
  }
}

void clockAndDelay() {
  auto song = score();
  song.tracks.resize(1);
  song.tracks.front().notes = {{.075, .05, 69, 1}};
  song.instruments[0].envelope.delay = .01f;
  song.instruments[0].oscillators = MusicOscillators{.bEnabled = true,
      .bEnvelope = synth::Adsr{.attack = .001f, .release = .02f, .delay = .06f}};
  RealtimeMusic player(song);
  std::vector<synth::StereoFrame> data(kRate / 5);
  render(player, data);
  const auto offline = renderMusicLoop(song);
  for (std::size_t frame = 0; frame < data.size(); ++frame) {
    if (frame < 4080) CHECK(data[frame].left == 0.0f);
    if (frame >= 3600 && frame < 8400) {
      CHECK(synth::floatToS16(data[frame].left) == offline[2 * (frame % (kRate / 10))]);
    }
  }
  CHECK(std::abs(data[4799].left - data[4800].left) < .07f);
  CHECK(std::abs(data[4801].left) > .001f);
  song.instruments[0].envelope.delay = .05f;
  const auto muted = renderMusicLoop(song);
  CHECK(std::ranges::all_of(muted, [](auto sample) { return sample == 0; }));
}

void seedAndBlockSize() {
  auto song = score();
  song.instruments[0].partials[0].waveform = MusicWaveform::Noise;
  song.instruments[0].filter = {.lowPassHz = 400, .lowPassPeakHz = 3200};
  song.instruments[0].filterEnvelope = synth::Adsr{.delay = .01f};
  RealtimeMusic whole(song, {.seed = 125, .reverb = {.wet = .2f}});
  RealtimeMusic split(song, {.seed = 125, .reverb = {.wet = .2f}});
  RealtimeMusic different(song, {.seed = 126, .reverb = {.wet = .2f}});
  std::vector<synth::StereoFrame> a(10000), b(a.size()), c(a.size());
  render(whole, a);
  for (std::size_t start = 0; start < b.size(); start += 137) {
    render(split, std::span(b).subspan(start, std::min<std::size_t>(137, b.size() - start)));
  }
  render(different, c);
  const auto equal = [](auto x, auto y) { return x.left == y.left && x.right == y.right; };
  CHECK(std::ranges::equal(a, b, equal));
  CHECK(!std::ranges::equal(a, c, equal));

  song.tracks[0].notes.front().duration = .035;
  RealtimeMusic live(song, {.seed = 125});
  const auto offline = renderMusicLoop(song, {.noiseSeed = 125});
  std::array<synth::StereoFrame, 2400> frames;
  render(live, frames);
  for (std::size_t i = 0; i < frames.size(); ++i) {
    CHECK(synth::floatToS16(frames[i].left) == offline[2 * i]);
    CHECK(synth::floatToS16(frames[i].right) == offline[2 * i + 1]);
  }
}

void mixerAndBudget() {
  auto song = score();
  RealtimeMusic both(song);
  std::array<synth::StereoFrame, 50> data;
  render(both, data);
  CHECK(both.crossfade(0, 1, 1, 20));
  render(both, data);
  CHECK(std::abs(data[0].left) > std::abs(data[0].right));
  CHECK(std::abs(data[10].left) < std::abs(data[10].right));
  CHECK(std::abs(data[19].left) < 1e-7f && std::abs(data[19].right) > 0.0f);
  CHECK(both.setTrackMix(1, {.muted = true}, 2));
  render(both, data);
  CHECK(std::abs(data[0].right) > 0.0f && data[1].right == 0.0f);
  unsigned accepted = 0;
  while (both.setTrackMix(0, {}, 0)) ++accepted;
  CHECK(accepted == 64 && both.stats().droppedCommands == 1);
  render(both, data);
  CHECK(both.setTrackMix(0, {}, 0));

  RealtimeMusic limited(song, {.voiceLimit = 1});
  render(limited, data);
  CHECK(limited.stats().stolenVoices == 1);
  CHECK(std::ranges::all_of(data, [](auto frame) { return frame.left == 0 && frame.right == 0; }));

  song.tracks[0].notes.push_back({.001, .001, 71, 1});
  song.tracks[1].notes = {{.002, .01, 70, 1}};
  song.instruments[0].partials.resize(2, {2, .15f});
  RealtimeMusic limitedSources(song, {.voiceLimit = 4, .oscillatorLimit = 4});
  std::array<synth::StereoFrame, 200> busy;
  render(limitedSources, busy);
  CHECK(limitedSources.stats().stolenVoices == 1);
}

void meterAndPingPong() {
  auto song = score();
  song.timeSignature = {7, 8};
  song.loopBars = 2;
  CHECK(musicBeatsPerBar(song.timeSignature) == 3.5);
  CHECK(musicStepsPerBar(song.timeSignature) == 14);
  CHECK(renderMusicLoop(song).size() == 14 * kRate);
  song.timeSignature = {7, 3};
  try {
    RealtimeMusic invalid(song);
    CHECK(false);
  } catch (const std::invalid_argument &) {
  }

  MusicPitchSequencer settings{true, 1000, {0, 12, 24}, true, true, true};
  MusicPitchStepper stepper(settings, 8000);
  for (const double value : {1, 2, 4, 2, 1, 2}) {
    for (int i = 0; i < 8; ++i) CHECK(stepper.nextMultiplier() == value);
  }
  settings.keySync = false;
  CHECK(parseMusicPitchSequencer(serializeMusicPitchSequencer(settings)).pingPong);
  stepper = MusicPitchStepper(settings, 8000);
  stepper.noteOn(30);
  CHECK(stepper.nextMultiplier() == 2 && stepper.nextMultiplier() == 2);
  CHECK(stepper.nextMultiplier() == 1);
  settings.rateHz = .125f;
  settings.steps = {12};
  stepper = MusicPitchStepper(settings, 8000);
  stepper.noteOn(9876543210);
  CHECK(stepper.nextMultiplier() == 2 && stepper.nextMultiplier() == 2);
}

void livePatches() {
  auto song = score();
  song.loopBeats = 1;
  song.tracks.resize(1);
  song.tracks[0].notes = {{0, .8, 69, 1}};
  auto &patch = song.instruments.front();
  patch.envelope.delay = .02f;
  patch.pitchSequencer = {true, 20, {0, 7}};
  RealtimeMusic live(song), reference(song);
  std::array<synth::StereoFrame, 3200> prelude;
  render(live, prelude);
  render(reference, prelude);
  CHECK(live.frame() == prelude.size());
  CHECK(!live.setInstrument(1, patch));
  patch.partials[0].gain *= .5f;
  CHECK(live.setInstrument(0, patch));
  std::array<synth::StereoFrame, 512> actual, expected;
  render(live, actual);
  render(reference, expected);
  CHECK(live.frame() == prelude.size() + actual.size());
  CHECK(actual.front().left == expected.front().left);
  // A retrigger would spend this entire block in the attack delay.
  for (std::size_t i = 192; i < actual.size(); ++i)
    CHECK(std::abs(actual[i].left - expected[i].left * .5f) < .00001f);
  patch.partials[0].gain = 0;
  CHECK(live.setInstrument(0, patch));
  render(live, actual);
  CHECK(std::ranges::all_of(std::span(actual).subspan(192), [](auto f) { return f.left == 0; }));
  patch.oscillators.emplace();
  patch.oscillators->a.vibrato.emplace();
  patch.filter = {.lowPassHz = 400, .lfoOctaves = 1};
  for (int i = 0; i < 8; ++i) CHECK(live.setInstrument(0, patch));
  CHECK(!live.setInstrument(0, patch));
  CHECK(live.stats().droppedCommands == 1);
  for (int i = 0; i < 32; ++i) {
    for (int block = 0; block < 3; ++block) render(live, std::span(actual).first(64));
    patch.oscillators->a.detuneCents = static_cast<float>(i);
    CHECK(live.setInstrument(0, patch));
  }
  CHECK(std::ranges::any_of(std::span(actual).first(64), [](auto f) { return std::abs(f.left) > .001f; }));
  patch.filter.resonance = 2;
  try {
    (void)live.setInstrument(0, patch);
    CHECK(false);
  } catch (const std::invalid_argument &) {}
}

void previewEffects() {
  auto song = score();
  song.tracks.resize(1);
  song.tracks[0].notes.front().duration = .02;
  MusicTrackAutomation lane{{{0, .2f, true}, {.02, .8f}}, {{0, -.5f}}};
  synth::DelaySettings echo{.seconds = .05f, .feedback = 0, .wet = .5f};
  RealtimeMusic player(song, {.loop = false, .delays = {echo}, .automation = {lane}});
  const auto offline = renderMusicLoop(song, {.delays = {echo}, .automation = {lane}});
  std::array<synth::StereoFrame, kRate / 10> data;
  render(player, data);
  for (std::size_t i = 0; i < data.size(); ++i) {
    CHECK(std::abs(synth::floatToS16(data[i].left) - offline[2 * i]) <= 1);
    CHECK(std::abs(synth::floatToS16(data[i].right) - offline[2 * i + 1]) <= 1);
  }
  CHECK(player.frame() == data.size());
  render(player, data);
  CHECK(player.frame() == data.size());
  CHECK(std::ranges::all_of(data, [](auto f) { return f.left == 0 && f.right == 0; }));
}

// Sweep every parameter in a looping score with tails that cross the boundary.
void parameterAutomation() {
  auto song = score();
  song.loopBeats = .2;
  MusicInstrument patch{.envelope = {.002f, .01f, .7f, .03f}};
  patch.oscillators = MusicOscillators{
      .a = {{1, .2f, MusicWaveform::Pulse, .5f}, 0, MusicVibrato{.rateHz = 25, .depthCents = 60}},
      .b = {{2, .1f, MusicWaveform::Saw}}, .bEnabled = true};
  patch.oscillators->b.filterRouting.resonance = false;
  patch.filter = {.lowPassHz = 900, .resonance = .2f};
  song.instruments = {patch};
  song.tracks = {{0, .8f, -1, {{0, .05, 57, 1}, {.15, .05, 64, .7f}}}, {0, .5f, 1, {{.02, .1, 45, 1}}}};
  MusicTrackAutomation lane;
  lane.parameters = {{MusicParameter::Pitch, {{0, -3, true}, {.1, 5}}},
                     {MusicParameter::FilterCutoff, {{.02, -1, true}, {.18, 2}}},
                     {MusicParameter::FilterResonance, {{.05, .6f}}},
                     {MusicParameter::PulseWidth, {{0, -.3f, true}, {.1, .3f}}},
                     {MusicParameter::VibratoDepth, {{0, 0, true}, {.15, 1}}},
                     {MusicParameter::OscillatorBLevel, {{.03, .2f}}}};
  const auto plain = renderMusicLoop(song);
  const auto offline = renderMusicLoop(song, {.automation = {lane}});
  RealtimeMusic player(song, {.automation = {lane}});
  std::vector<synth::StereoFrame> data(offline.size() / 2);
  // Tails wrap into the second cycle. Uneven blocks must not change the curve clock.
  for (int cycle = 0; cycle < 2; ++cycle)
    for (auto rest = std::span(data); !rest.empty(); rest = rest.subspan(std::min<std::size_t>(333, rest.size())))
      render(player, rest.first(std::min<std::size_t>(333, rest.size())));
  bool changed = false;
  for (std::size_t i = 0; i < data.size(); ++i) {
    CHECK(std::abs(synth::floatToS16(data[i].left) - offline[2 * i]) <= 1);
    CHECK(std::abs(synth::floatToS16(data[i].right) - offline[2 * i + 1]) <= 1);
    CHECK(offline[2 * i + 1] == plain[2 * i + 1]); // The shared patch is unchanged on track two.
    changed |= offline[2 * i] != plain[2 * i];
  }
  CHECK(changed);

  // Neutral lanes keep the patch's sound. Pitch and its phase accumulator are excluded.
  MusicTrackAutomation neutral;
  for (const auto parameter : {MusicParameter::FilterCutoff, MusicParameter::FilterResonance,
                               MusicParameter::PulseWidth, MusicParameter::VibratoDepth,
                               MusicParameter::OscillatorBLevel})
    neutral.parameters.push_back({parameter, {{0, musicParameterRange(parameter).neutral}}});
  CHECK(renderMusicLoop(song, {.automation = {neutral}}) == plain);

  // An octave lane matches notes written an octave higher.
  MusicSequence tone = score();
  tone.tracks.resize(1);
  auto octave = tone;
  octave.tracks[0].notes[0].pitch += 12;
  MusicTrackAutomation up;
  up.parameters = {{MusicParameter::Pitch, {{0, 12}}}};
  const auto bent = renderMusicLoop(tone, {.automation = {up}});
  const auto written = renderMusicLoop(octave);
  for (std::size_t i = 0; i < bent.size(); ++i) CHECK(std::abs(bent[i] - written[i]) <= 1);

  // Live patch edits keep the lanes running.
  patch.filter.lowPassHz = 1500;
  CHECK(player.setInstrument(0, patch));
  render(player, data);
  CHECK(std::ranges::all_of(data, [](auto f) { return std::isfinite(f.left) && std::abs(f.left) < 1; }));

  const auto rejects = [&](std::vector<MusicParameterLane> lanes) {
    MusicTrackAutomation invalid;
    invalid.parameters = std::move(lanes);
    int refused = 0;
    try { (void)renderMusicLoop(song, {.automation = {invalid}}); } catch (const std::invalid_argument &) { ++refused; }
    try { RealtimeMusic bad(song, {.automation = {invalid}}); } catch (const std::invalid_argument &) { ++refused; }
    return refused == 2;
  };
  CHECK(rejects({{MusicParameter::Pitch, {{0, 25}}}}));
  CHECK(rejects({{MusicParameter::VibratoDepth, {{0, -.1f}}}}));
  CHECK(rejects({{MusicParameter::Pitch, {{.1, 0}, {.1, 1}}}}));
  CHECK(rejects({{MusicParameter::Pitch, {{0, 0}}}, {MusicParameter::Pitch, {{0, 1}}}}));
  CHECK(rejects({{static_cast<MusicParameter>(99), {{0, 0}}}}));
}

// Largest difference between neighbouring samples, for finding clicks.
float largestStep(std::span<const synth::StereoFrame> data) {
  float result = 0;
  for (std::size_t i = 1; i < data.size(); ++i)
    result = std::max({result, std::abs(data[i].left - data[i - 1].left), std::abs(data[i].right - data[i - 1].right)});
  return result;
}

void liveMixer() {
  auto song = score();
  song.loopBeats = 2;
  song.tracks.resize(1);
  song.tracks[0] = {0, .5f, 0, {{0, 2, 69, 1}}};
  const auto level = [](std::span<const synth::StereoFrame> data, bool right = false) {
    float peak = 0;
    for (const auto &f : data) peak = std::max(peak, std::abs(right ? f.right : f.left));
    return peak;
  };
  const float centre = .2f * std::sqrt(.5f);
  std::array<synth::StereoFrame, 4800> data;

  // The lane holds 0.25 until 0.4 s, then returns to the track's own gain.
  MusicTrackAutomation lane{{{0, .25f}, {.4, .5f, false, true}}, {}};
  RealtimeMusic player(song, {.automation = {lane}});
  render(player, data);
  const float steady = largestStep(data);
  CHECK(std::abs(level(data) - .25f * centre) < .001f);
  CHECK(player.setTrackBaseMix(0, {1, 0}));
  render(player, data);
  CHECK(std::abs(level(data) - .25f * centre) < .001f);
  CHECK(player.setTrackBaseMix(0, {1, 1}));
  render(player, data);
  render(player, data);
  CHECK(level(data) < .001f && std::abs(level(data, true) - .25f * .2f) < .001f); // Pan has no lane.
  render(player, data);
  CHECK(std::abs(level(data, true) - .2f) < .001f);
  CHECK(player.setTrackBaseMix(0, {1, 1, true}));
  render(player, data);
  CHECK(largestStep(data) < steady * 8); // Four times the level, with no click.
  render(player, data);
  CHECK(level(data, true) == 0);
  // The mute also holds through the lane in the next cycle, and lifting it resumes the lane.
  for (int i = 0; i < 14; ++i) { render(player, data); CHECK(level(data, true) == 0); }
  CHECK(player.setTrackBaseMix(0, {1, 1}));
  render(player, data);
  render(player, data);
  CHECK(std::abs(level(data, true) - .25f * .2f) < .001f);

  // Without lanes it matches setTrackMix. An initial mute is silent from the first sample.
  RealtimeMusic plain(song, {.muted = {true}});
  render(plain, data);
  CHECK(level(data) == 0);
  CHECK(plain.setTrackBaseMix(0, {.5f, 0}));
  render(plain, data);
  render(plain, data);
  CHECK(std::abs(level(data) - .5f * centre) < .001f);
  CHECK(!plain.setTrackBaseMix(1, {}) && !plain.setTrackBaseMix(0, {2, 0}) && !plain.setTrackBaseMix(0, {1, 2}));
  CHECK(!plain.setTrackDelay(0, {.wet = .5f}) && !plain.setReverb({.wet = .5f}));

  // The point flag uses the track setting in offline renders too.
  auto absolute = lane;
  absolute.gain[1] = {.4, .5f};
  CHECK(renderMusicLoop(song, {.automation = {lane}}) == renderMusicLoop(song, {.automation = {absolute}}));
}

void liveEffects() {
  auto song = score();
  song.loopBeats = 1;
  song.tracks.resize(1);
  song.tracks[0].notes = {{0, .5, 69, 1}};
  const synth::DelaySettings echo{.seconds = .1f, .feedback = .4f, .wet = .5f};
  const synth::ReverbSettings room{.wet = .3f};
  // Reserved effects sound the same as fixed ones until they change.
  RealtimeMusic fixed(song, {.reverb = room, .delays = {echo}});
  RealtimeMusic adjustable(song, {.reverb = room, .delays = {echo}, .adjustableEffects = true});
  std::array<synth::StereoFrame, 4800> a, b;
  const auto compare = [&] {
    render(fixed, a);
    render(adjustable, b);
    return std::ranges::equal(a, b, [](auto x, auto y) { return x.left == y.left && x.right == y.right; });
  };
  for (int i = 0; i < 5; ++i) CHECK(compare());

  // Turning both off live reaches the dry signal, and every setting changes the sound.
  RealtimeMusic dry(song);
  RealtimeMusic wet(song, {.adjustableEffects = true});
  for (int i = 0; i < 2; ++i) { render(dry, a); render(wet, b); }
  CHECK(std::ranges::equal(a, b, [](auto x, auto y) { return x.left == y.left; }));
  const float steady = largestStep(a);
  const auto change = [&](bool sent) {
    CHECK(sent);
    render(dry, a);
    render(wet, b);
    CHECK(largestStep(b) < 3 * steady);
    return !std::ranges::equal(a, b, [](auto x, auto y) { return x.left == y.left; });
  };
  CHECK(change(wet.setTrackDelay(0, echo)));
  CHECK(change(wet.setReverb(room)));
  for (float seconds = .02f; seconds < .4f; seconds += .03f) CHECK(change(wet.setTrackDelay(0, {seconds, .4f, .5f})));
  for (float size = .5f; size <= 2; size += .25f) CHECK(change(wet.setReverb({size, 1 + size, 500 * size, .3f})));
  (void)change(wet.setTrackDelay(0, {}));
  (void)change(wet.setReverb({}));
  CHECK(!change(true));
  CHECK(!wet.setTrackDelay(1, {}) && !wet.setTrackDelay(0, {.seconds = 3}) && !wet.setReverb({.size = 3}));
}

bool matches(std::span<const synth::StereoFrame> a, std::span<const synth::StereoFrame> b, float tolerance = 0) {
  return std::ranges::equal(a, b, [&](auto x, auto y) {
    return std::abs(x.left - y.left) <= tolerance && std::abs(x.right - y.right) <= tolerance;
  });
}

bool silent(std::span<const synth::StereoFrame> data) {
  return std::ranges::all_of(data, [](auto f) { return f.left == 0 && f.right == 0; });
}

// One sustained sine at 60 BPM, so beats are seconds.
MusicSequence held(double duration = 2, double loopBeats = 2) {
  auto song = score();
  song.loopBeats = loopBeats;
  song.tracks.resize(1);
  song.tracks[0] = {0, 1, 0, {{0, duration, 69, 1}}};
  song.instruments[0].envelope = {.005f, 0, 1, .02f};
  return song;
}

void liveNotes() {
  std::array<synth::StereoFrame, 4800> a, b;
  // The same score again changes nothing, also with curves, effects and held voices.
  auto song = held(1.5);
  song.tracks[0].notes.push_back({.25, .5, 64, .4f});
  song.instruments[0].filter = {.lowPassHz = 900, .lfoOctaves = 1};
  MusicTrackAutomation lane{{{0, .2f, true}, {1, .9f}}, {}};
  lane.parameters = {{MusicParameter::FilterCutoff, {{0, -1, true}, {1.5, 1}}}};
  const RealtimeMusicOptions options{.reverb = {.wet = .2f}, .delays = {{.1f, .3f, .4f}}, .automation = {lane}};
  RealtimeMusic original(song, options), replaced(song, options);
  for (int i = 0; i < 45; ++i) {
    CHECK(replaced.setScore(song, {.automation = {lane}}));
    render(original, a);
    render(replaced, b);
    CHECK(matches(a, b, .00001f));
  }

  // A later note changes without touching the held one.
  song = held(.5);
  song.tracks[0].notes.push_back({1, .5, 60, 1});
  auto edited = song;
  edited.tracks[0].notes[1] = {1.2, .3, 72, .5f};
  RealtimeMusic player(song), reference(edited);
  render(player, a);
  render(reference, b);
  CHECK(player.setScore(edited));
  for (int i = 0; i < 40; ++i) {
    render(player, a);
    render(reference, b);
    CHECK(matches(a, b));
  }

  // Length edits of a sounding note move its end.
  for (const double duration : {.4, 1.3}) {
    RealtimeMusic changing(held(.8)), target(held(duration));
    render(changing, a);
    render(target, b);
    CHECK(changing.setScore(held(duration)));
    for (int i = 0; i < 18; ++i) {
      render(changing, a);
      render(target, b);
      CHECK(matches(a, b, .0001f));
    }
  }

  // A removed note is released without a click. Written back, it sounds at once.
  RealtimeMusic removed(held());
  render(removed, a);
  const float steady = largestStep(a);
  auto empty = held();
  empty.tracks[0].notes.clear();
  CHECK(removed.setScore(empty));
  render(removed, a);
  CHECK(largestStep(a) < 1.5f * steady && !silent(a));
  render(removed, a);
  CHECK(silent(a));
  try {
    RealtimeMusic refused(empty);
    CHECK(false);
  } catch (const std::invalid_argument &) {}
  RealtimeMusic waiting(empty, {.allowEmpty = true});
  render(waiting, a);
  CHECK(silent(a));
  CHECK(removed.setScore(held()));
  render(removed, a);
  CHECK(!silent(a) && largestStep(a) < 1.5f * steady);
  // It ends where the score says, and a new pitch also sounds at once.
  auto higher = held();
  higher.tracks[0].notes[0].pitch = 81;
  CHECK(removed.setScore(higher));
  render(removed, a);
  render(removed, a);
  const auto crossings = [&] {
    int count = 0;
    for (std::size_t i = 1; i < a.size(); ++i) count += a[i - 1].left < 0 && a[i].left >= 0;
    return count;
  };
  CHECK(std::abs(crossings() - 88) <= 1);
  // A velocity edit does not retrigger the sounding note.
  RealtimeMusic soft(held()), plain(held());
  render(soft, a);
  render(plain, b);
  auto quiet = held();
  quiet.tracks[0].notes[0].velocity = .1f;
  CHECK(soft.setScore(quiet));
  render(soft, a);
  render(plain, b);
  CHECK(matches(a, b));
}

void liveTempo() {
  // Short notes stay countable while the tempo changes in every block.
  auto song = held(.05, 4);
  song.tracks[0].notes.clear();
  song.instruments[0].envelope = {.001f, 0, 1, .001f};
  for (int i = 0; i < 16; ++i) song.tracks[0].notes.push_back({i * .25, .05, 69, 1});
  RealtimeMusic player(song);
  std::array<synth::StereoFrame, 64> block;
  int notes = 0, quiet = 1000, cycles = 0;
  double previous = 0;
  unsigned random = 7;
  while (cycles < 30) {
    song.bpm = 60 + (random = random * 1103515245u + 12345u) / 65536 % 200;
    CHECK(player.setScore(song));
    render(player, block);
    const double beat = player.beat();
    CHECK(beat < 4 && std::abs(std::remainder(beat - previous, 4.0)) < .01);
    if (beat < previous) ++cycles;
    previous = beat;
    for (const auto &f : block) {
      if (f.left == 0) ++quiet;
      else {
        if (quiet > 300) ++notes;
        quiet = 0;
      }
    }
  }
  // The first note of the cycle after the last one may have started.
  CHECK(notes == 30 * 16 || notes == 30 * 16 + 1);

  // A held note keeps its phase and ends at its beat.
  std::array<synth::StereoFrame, 4800> data;
  RealtimeMusic slow(held(1));
  render(slow, data);
  const float steady = largestStep(data);
  auto fast = held(1);
  fast.bpm = 120;
  CHECK(slow.setScore(fast));
  for (int i = 0; i < 4; ++i) {
    render(slow, data);
    CHECK(largestStep(data) < 1.1f * steady && std::abs(data.back().left) + std::abs(data[4760].left) > 0);
  }
  CHECK(std::abs(slow.beat() - .9) < .0001);
  render(slow, data);
  CHECK(data[2000].left != 0 && silent(std::span(data).subspan(2400 + 970)));

  // A shorter score wraps the position, and a one-shot goes to its end.
  CHECK(slow.setScore(held(.5, .5)));
  render(slow, data);
  CHECK(slow.beat() < .5);
  RealtimeMusic once(held(1), {.loop = false});
  for (int i = 0; i < 8; ++i) render(once, data);
  CHECK(!once.ended() && once.setScore(held(.5, .5)));
  render(once, data);
  CHECK(once.ended() && once.beat() == .5);
}

void liveAutomation() {
  std::array<synth::StereoFrame, 4800> data;
  RealtimeMusic player(held());
  render(player, data);
  const float steady = largestStep(data);
  const auto level = [&] {
    float peak = 0;
    for (const auto &f : data) peak = std::max(peak, std::abs(f.left));
    return peak;
  };
  const float full = level();
  const auto apply = [&](MusicTrackAutomation lane) {
    CHECK(player.setScore(held(), {.automation = {std::move(lane)}}));
    render(player, data);
    CHECK(largestStep(data) < 2.2f * steady);
    render(player, data);
  };
  apply({{{0, .25f}}, {}});
  CHECK(std::abs(level() - .25f * full) < .001f);
  // The track's own gain changes under the lane and applies when the lane goes away.
  CHECK(player.setTrackBaseMix(0, {.5f, 0}));
  apply({{{0, .75f}}, {}});
  CHECK(std::abs(level() - .75f * full) < .001f);
  apply({});
  CHECK(std::abs(level() - .5f * full) < .001f);
  MusicTrackAutomation pitch;
  pitch.parameters = {{MusicParameter::Pitch, {{0, 12}}}};
  apply(pitch);
  CHECK(std::abs(largestStep(data) - steady) < .1f * steady); // Half the level at twice the pitch.
  apply({});
  CHECK(std::abs(largestStep(data) - .5f * steady) < .05f * steady);
  // A manual override still wins over new curves.
  CHECK(player.setTrackMix(0, {1, 0}));
  apply({{{0, .1f}}, {}});
  CHECK(std::abs(level() - full) < .001f);
}

void liveTracks() {
  std::array<synth::StereoFrame, 4800> a, b;
  auto song = held();
  RealtimeMusic player(song, {.trackCapacity = 3, .instrumentCapacity = 2, .adjustableEffects = true});
  render(player, a);
  // A new track with a new instrument joins under the playhead with its own mix.
  auto wider = song;
  wider.instruments.push_back(song.instruments[0]);
  wider.instruments[1].partials = {{3, .1f}};
  wider.tracks.push_back({1, .5f, 1, {{0, 2, 69, 1}}});
  CHECK(!player.setTrackBaseMix(1, {}) && !player.setInstrument(1, wider.instruments[1]));
  CHECK(player.setScore(wider, {.delays = {{}, {.02f, 0, .5f}}}));
  CHECK(!player.setTrackBaseMix(1, {})); // Not rendered yet.
  auto louder = wider.instruments[1];
  louder.partials[0].gain = .2f;
  CHECK(player.setInstrument(1, louder)); // Applied after the score that adds it.
  render(player, a);
  render(player, a);
  float added = 0;
  for (const auto &f : std::span(a).subspan(2400)) added = std::max(added, std::abs(f.right - f.left));
  CHECK(std::abs(added - .0664f) < .002f); // The louder patch at half gain, partly cancelled by its echo.
  CHECK(player.setTrackBaseMix(1, {0, 0}) && player.setTrackDelay(1, {}));
  render(player, a);

  // A track changes its instrument during a note.
  RealtimeMusic routed(wider), direct(wider);
  render(routed, a);
  wider.tracks[0].instrument = 1;
  wider.tracks[1].notes.clear();
  CHECK(routed.setScore(wider));
  for (int i = 0; i < 20; ++i) render(routed, a);
  RealtimeMusic expected(wider);
  for (int i = 0; i < 21; ++i) render(expected, b);
  CHECK(matches(a, b, .0001f));

  const auto refused = [&](const MusicSequence &invalid, RealtimeScoreSettings settings = {}) {
    try { (void)player.setScore(invalid, std::move(settings)); } catch (const std::invalid_argument &) { return true; }
    return false;
  };
  CHECK(refused(song)); // Fewer tracks.
  auto invalid = wider;
  invalid.tracks.resize(4);
  CHECK(refused(invalid));
  invalid = wider;
  invalid.instruments.resize(3, song.instruments[0]);
  CHECK(refused(invalid));
  invalid = wider;
  invalid.tracks[0].notes = {{3, 1, 60, 1}};
  CHECK(refused(invalid));
  invalid.tracks[0].notes.assign(33, {0, 1, 60, 1});
  CHECK(refused(invalid));
  invalid = wider;
  invalid.bpm = 0;
  CHECK(refused(invalid));
  CHECK(refused(wider, {.automation = {MusicTrackAutomation{{{0, 2}}, {}}}}));
  for (int i = 0; i < 8; ++i) CHECK(player.setScore(wider));
  CHECK(!player.setScore(wider) && player.stats().droppedCommands == 1);
  render(player, a);
  CHECK(player.setScore(wider));
}

void oneShots() {
  auto song = held(.45, .5);
  song.tracks[0].gain = .3f;
  song.instruments[0].envelope.release = .2f;
  const synth::DelaySettings echo{.seconds = .15f, .feedback = .3f, .wet = .5f};
  const MusicLoopEffects effects{.delays = {echo}, .reverb = {.decaySeconds = .5f, .wet = .2f}};
  const auto offline = renderMusicOnce(song, effects);
  const double tail = musicTailSeconds(song, effects);
  CHECK(tail > .9 && offline.size() / 2 == static_cast<std::size_t>(std::llround((.5 + tail) * kRate)));
  CHECK(std::abs(offline[offline.size() - 2]) <= 1 && offline[0] == 0);
  const auto peak = [](auto samples) {
    int result = 0;
    for (const int sample : samples) result = std::max(result, std::abs(sample));
    return result;
  };
  CHECK(peak(std::span(offline).subspan(kRate + 9600, 9600)) > 100); // The tail sounds past the end.
  RealtimeMusic player(song, {.reverb = effects.reverb, .loop = false, .delays = {echo}, .ringOut = true});
  std::vector<synth::StereoFrame> data(offline.size() / 2);
  render(player, data);
  CHECK(player.ended() && player.frame() == kRate / 2 && player.beat() == .5);
  for (std::size_t i = 0; i < data.size(); ++i)
    CHECK(std::abs(synth::floatToS16(data[i].left) - offline[2 * i]) <= 2);
  CHECK(musicTailSeconds(held(.5, 2)) == 0);

  // The choice can change at any time, and an ended score starts again.
  player.setLoop(true);
  std::array<synth::StereoFrame, 4800> block;
  render(player, block);
  CHECK(!player.ended() && player.frame() == block.size());
  for (int i = 0; i < 5; ++i) render(player, block);
  CHECK(player.frame() == block.size());
  player.setLoop(false);
  for (int i = 0; i < 9; ++i) render(player, block);
  CHECK(player.ended());
}

// Editing a held preview note matches the same edit of a playing score note.
void liveNotePatches() {
  auto song = score();
  song.loopBeats = 2;
  song.tracks.resize(1);
  song.tracks[0] = {0, .8f, 0, {{0, 2, 60, .9f}}};
  auto patch = song.instruments.front();
  patch.partials[0].waveform = MusicWaveform::Saw;
  patch.filter = {.lowPassHz = 900};
  song.instruments = {patch};
  RealtimeMusic reference(song);
  LiveInstrument live;
  const auto id = live.noteOn(patch, 60, .9f);
  std::array<synth::StereoFrame, 4800> a, b;
  const auto same = [&] {
    render(reference, a);
    forbidAllocation = true;
    live.render(b);
    forbidAllocation = false;
    for (std::size_t i = 0; i < a.size(); ++i)
      if (std::abs(a[i].left - b[i].left) > .0001f) return false;
    return true;
  };
  CHECK(same());
  for (const float cutoff : {3000.f, 200.f, 5000.f}) {
    patch.filter.lowPassHz = cutoff;
    CHECK(live.setInstrument(id, patch) && reference.setInstrument(0, patch));
    CHECK(!live.setInstrument(id, patch)); // The previous edit is still pending.
    CHECK(same());
  }
  live.noteOff(id);
  for (int i = 0; i < 3; ++i) (void)same();
  CHECK(std::ranges::all_of(b, [](auto f) { return f.left == 0; }));
  CHECK(!live.setInstrument(id, patch) && !live.setInstrument(0, patch) && !live.setInstrument(99, patch));
  patch.filter.resonance = 2;
  try {
    (void)live.setInstrument(id, patch);
    CHECK(false);
  } catch (const std::invalid_argument &) {}
}

void heldNotes() {
  MusicInstrument patch{.envelope = {.01f, .02f, .5f, .03f}};
  patch.filter = {.lowPassHz = 2000};
  MusicSequence song;
  song.bpm = 60;
  song.loopBeats = .2;
  song.instruments = {patch};
  song.tracks = {{0, .8f, 0, {{0, .1, 60, .9f}}}};
  const auto offline = renderMusicLoop(song);
  LiveInstrument live;
  const auto id = live.noteOn(patch, 60, .9f);
  CHECK(id != 0);
  std::vector<synth::StereoFrame> data(offline.size() / 2);
  const auto part = [&](std::size_t from, std::size_t count) {
    forbidAllocation = true;
    live.render(std::span(data).subspan(from, count));
    forbidAllocation = false;
  };
  // Released at 0.1 s, it matches a written note of that length.
  part(0, kRate / 10);
  live.noteOff(id);
  part(kRate / 10, data.size() - kRate / 10);
  for (std::size_t i = 0; i < data.size(); ++i)
    CHECK(std::abs(synth::floatToS16(data[i].left) - offline[2 * i]) <= 1);

  // A held note keeps sounding, and voices are reused after their release.
  std::array<std::uint32_t, 16> ids{};
  for (auto &note : ids) CHECK((note = live.noteOn(patch, 60, .1f)) != 0);
  CHECK(live.noteOn(patch, 64, 1) == 0);
  for (int second = 0; second < 5; ++second) part(0, data.size());
  CHECK(std::ranges::any_of(data, [](auto f) { return std::abs(f.left) > .01f; }));
  live.allNotesOff();
  part(0, data.size());
  part(0, data.size());
  CHECK(std::ranges::all_of(data, [](auto f) { return f.left == 0; }));
  const auto tap = live.noteOn(patch, 64, 1);
  CHECK(tap != 0);
  live.noteOff(tap);
  part(0, data.size());
  CHECK(std::ranges::any_of(std::span(data).first(480), [](auto f) { return f.left != 0; }));
  CHECK(live.noteOn(patch, 128, 1) == 0);
}

void deviceFormats() {
  RealtimeMusic reference(score());
  std::array<synth::StereoFrame, 250> expected;
  render(reference, expected);
  detail::RealtimeMusicOutput adapter(score(), {});
  std::array<float, 400 * 4> output{};
  forbidAllocation = true;
  adapter.mix(output.data(), output.size(), 4, 96000, 0.5f);
  forbidAllocation = false;
  for (std::size_t i = 0; i < 400; ++i) {
    const auto sample = std::lerp(expected[i / 2].left, expected[i / 2 + 1].left,
                                  i % 2 ? 0.5f : 0.0f);
    CHECK(output[4 * i] == sample * 0.5f);
    CHECK(output[4 * i + 1] == 0.0f && output[4 * i + 2] == 0.0f && output[4 * i + 3] == 0.0f);
  }
  std::array<float, 50> mono{};
  adapter.mix(mono.data(), mono.size(), 1, 48000, 1.0f);
  for (std::size_t i = 0; i < mono.size(); ++i) {
    CHECK(mono[i] == 0.5f * expected[i + 200].left);
  }
}

void deviceCallback() {
  AudioManager audio;
  CHECK(audio.initialize());
  CHECK(audio.playRealtimeMusic(score(), {.voiceLimit = 1}));
  for (int i = 0; i < 100 && audio.realtimeMusicStats().stolenVoices == 0; ++i) {
    std::this_thread::sleep_for(std::chrono::milliseconds(10));
  }
  CHECK(audio.realtimeMusicStats().stolenVoices > 0);
  CHECK(audio.setRealtimeMusicInstrument(0, score().instruments.front()));
  CHECK(audio.crossfadeRealtimeMusic(0, 1, .5f));
  auto faster = score();
  faster.bpm = 120;
  CHECK(audio.setRealtimeMusicScore(faster) && audio.setRealtimeMusicLoop(false));
  for (int i = 0; i < 100 && !audio.realtimeMusicEnded(); ++i) std::this_thread::sleep_for(std::chrono::milliseconds(10));
  CHECK(audio.realtimeMusicEnded() && std::abs(audio.getRealtimeMusicBeat() - .1) < .001);
  const auto held = audio.startLiveNote(score().instruments.front(), 60);
  CHECK(held != 0);
  audio.stopLiveNote(held);
  for (int i = 0; i < 16; ++i) CHECK(audio.playRealtimeMusic(score()));
  CHECK(audio.playMusicLoop({1, 1, 0, 0}));
  CHECK(!audio.setRealtimeMusicInstrument(0, score().instruments.front()));
  CHECK(audio.getRealtimeMusicFrame() == 0);
  CHECK(!audio.setRealtimeMusicTrackMix(0, {}));
  CHECK(!audio.setRealtimeMusicScore(score()) && !audio.setRealtimeMusicLoop(true) && !audio.realtimeMusicEnded());
  audio.stopMusic();
}

/// A held tone on track 0, a silent trigger note on track 1.
MusicSequence pumped() {
  MusicSequence song;
  song.bpm = 120;
  song.loopBeats = 2;
  MusicInstrument tone;
  tone.envelope = {.001f, 0, 1, .001f};
  tone.partials = {{1, .25f, MusicWaveform::Pulse}};
  song.instruments = {tone};
  song.tracks = {{.instrument = 0, .notes = {{0, 2, 60, 1}}},
                 {.instrument = 0, .gain = 0, .notes = {{1, .25, 60, 1}}}};
  return song;
}

std::vector<synth::StereoFrame> play(RealtimeMusic &player, std::size_t count) {
  std::vector<synth::StereoFrame> out(count);
  render(player, out);
  return out;
}

float level(const std::vector<synth::StereoFrame> &out, std::size_t at) { return std::abs(out[at].left); }

void ducking() {
  const auto song = pumped();
  const MusicDucking duck{.track = 0, .source = 1, .depth = .5f, .attackSeconds = .01f, .releaseSeconds = .1f};
  MusicLoopEffects effects;
  effects.ducking = {duck};
  const auto plain = renderMusicLoop(song), pumping = renderMusicLoop(song, effects);
  const auto at = [](const auto &pcm, std::size_t frame) { return std::abs(pcm[2 * frame]); };
  CHECK(at(pumping, 20000) == at(plain, 20000));                          // Before the hit.
  CHECK(std::abs(at(pumping, 24480) - at(plain, 24480) / 2) <= 2);        // Full depth after the attack.
  CHECK(at(pumping, 31000) == at(plain, 31000));                          // Recovered.
  RealtimeMusic player(song, {.deriveNoiseSeed = false, .ducking = effects.ducking});
  const auto live = play(player, 48000);
  for (std::size_t i = 100; i < 47000; i += 97)
    CHECK(std::abs(live[i].left - static_cast<float>(at(pumping, i)) / 32767 * (live[i].left < 0 ? -1 : 1)) < .001f);
  // A new score replaces the ducking, and an invalid one is rejected.
  CHECK(player.setScore(song));
  CHECK(level(play(player, 48000), 24480) > level(live, 24480) * 1.5f);
  bool threw = false;
  try { (void)player.setScore(song, {.ducking = {{.track = 0, .source = 5}}}); }
  catch (const std::invalid_argument &) { threw = true; }
  CHECK(threw);
}

void loopStart() {
  auto song = pumped();
  song.tracks = {{.instrument = 0, .notes = {{0, .5, 60, 1}, {1, .25, 60, 1}}}};
  song.loopStartBeat = 1;
  RealtimeMusic player(song);
  const auto out = play(player, 96000);
  CHECK(level(out, 1000) > 0 && level(out, 25000) > 0);
  // After the end comes beat 1 again, without the intro's silence in between.
  CHECK(level(out, 49000) > 0 && level(out, 58000) == 0 && level(out, 73000) > 0);
  CHECK(player.frame() >= 24000 && player.frame() < 48000);
  bool threw = false;
  try { (void)renderMusicLoop(song); } catch (const std::invalid_argument &) { threw = true; }
  CHECK(threw);
  CHECK(!renderMusicOnce(song).empty());
  song.loopStartBeat = 2;
  threw = false;
  try { RealtimeMusic invalid(song); } catch (const std::invalid_argument &) { threw = true; }
  CHECK(threw);
}

void syncedDelay() {
  auto song = pumped();
  song.tracks = {{.instrument = 0, .notes = {{0, .1, 60, 1}}}};
  song.loopBeats = 8;
  const synth::DelaySettings echo{.seconds = 1.5f, .feedback = 0, .wet = 1};
  MusicLoopEffects effects;
  effects.delays = {echo};
  effects.delayBeats = {.5}; // A quarter of a second at 120 BPM.
  const auto pcm = renderMusicLoop(song, effects);
  CHECK(pcm[2 * 12100] != 0 && pcm[2 * 11900] == 0);
  RealtimeMusic player(song, {.delays = {echo}, .delayBeats = {.5}});
  CHECK(level(play(player, 24000), 12100) > 0);
  auto slower = song;
  slower.bpm = 60;
  CHECK(player.setScore(slower));
  (void)play(player, 8 * 48000 - 48000); // To the start of the next slow cycle.
  (void)play(player, 24000 + 4000);
  RealtimeMusic retimed(slower, {.delays = {echo}, .delayBeats = {.5}});
  const auto out = play(retimed, 48000);
  CHECK(level(out, 24100) > 0 && level(out, 12100) == 0);
  RealtimeMusic manual(song, {.adjustableEffects = true});
  CHECK(manual.setTrackSyncedDelay(0, echo, 1) && !manual.setTrackSyncedDelay(0, echo, 0));
  CHECK(level(play(manual, 48000), 24100) > 0);
}

void automationErrors() {
  auto song = pumped();
  MusicLoopEffects effects;
  effects.automation = {{}, {.gain = {{0, 1}, {9, 1}}}};
  std::string message;
  try { (void)renderMusicLoop(song, effects); } catch (const std::invalid_argument &error) { message = error.what(); }
  CHECK(message.find("track 1, gain lane, point 1") != std::string::npos);
  CHECK(message.find("outside the score") != std::string::npos);
}

void loudNoise() {
  auto song = pumped();
  auto &partial = song.instruments[0].partials[0];
  partial = {1, .2f, MusicWaveform::Noise};
  const auto quiet = renderMusicLoop(song);
  partial.gain = .8f;
  CHECK(std::abs(renderMusicLoop(song)[2000] - 4 * quiet[2000]) <= 4);
  partial.gain = 4;
  CHECK(!renderMusicLoop(song).empty());
  partial.waveform = MusicWaveform::Saw;
  partial.gain = 1.5f;
  bool threw = false;
  try { (void)renderMusicLoop(song); } catch (const std::invalid_argument &) { threw = true; }
  CHECK(threw);
}

} // namespace

int main() {
  modulationParity();
  clockAndDelay();
  seedAndBlockSize();
  mixerAndBudget();
  meterAndPingPong();
  livePatches();
  previewEffects();
  parameterAutomation();
  heldNotes();
  liveMixer();
  liveEffects();
  liveNotePatches();
  liveNotes();
  liveTempo();
  liveAutomation();
  liveTracks();
  oneShots();
  deviceFormats();
  deviceCallback();
  ducking();
  loopStart();
  syncedDelay();
  automationErrors();
  loudNoise();
}
