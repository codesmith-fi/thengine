// Headless checks of the DSP primitives in thengine/audio/Synth.h.
#include "thengine/audio/Synth.h"

#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <vector>

namespace synth = thengine::audio::synth;

namespace {

int g_failures = 0;

#define CHECK(cond)                                                            \
  do {                                                                         \
    if (!(cond)) {                                                             \
      std::cerr << "FAIL line " << __LINE__ << ": " #cond "\n";                \
      ++g_failures;                                                            \
    }                                                                          \
  } while (0)

bool near(float a, float b, float tolerance = 1.0e-4f) {
  return std::abs(a - b) <= tolerance;
}

bool bounded(float v) { return std::isfinite(v) && std::abs(v) <= 1.0f; }

void testOscillators() {
  for (int i = -2000; i < 2000; ++i) {
    const double phase = i * 0.0137;
    CHECK(bounded(synth::sine(phase)));
    CHECK(bounded(synth::triangle(phase)));
    CHECK(bounded(synth::saw(phase)));
    CHECK(bounded(synth::pulse(phase, 0.3f)));
  }
  CHECK(near(synth::sine(synth::kTwoPi * 0.25), 1.0f));
  CHECK(near(synth::triangle(0.0), 1.0f));
  CHECK(near(synth::triangle(synth::kTwoPi * 0.5), -1.0f));
  CHECK(near(synth::saw(0.0), -1.0f));
  CHECK(near(synth::saw(synth::kTwoPi * 0.5), 0.0f));
  CHECK(synth::pulse(synth::kTwoPi * 0.29, 0.3f) == 1.0f);
  CHECK(synth::pulse(synth::kTwoPi * 0.31, 0.3f) == -1.0f);
}

void testNoise() {
  synth::LfsrNoise a(0x1234), b(0x1234), c(0x4321), zero(0), standard;
  bool differs = false;
  float sum = 0.0f;
  for (int i = 0; i < 65535; ++i) {
    const float v = a.next();
    CHECK(v == b.next());
    CHECK(bounded(v));
    differs = differs || v != c.next();
    CHECK(zero.next() == standard.next());
    sum += v;
  }
  CHECK(differs);
  CHECK(std::abs(sum / 65535.0f) < 0.01f);
}

/** Gain for a sine at `hz` (from RMS), after the filter has settled. */
template <typename Filter> float response(Filter filter, double hz) {
  double squares = 0.0;
  for (int i = 0; i < synth::kSampleRate; ++i) {
    const float out =
        filter(synth::sine(synth::kTwoPi * hz * i / synth::kSampleRate));
    CHECK(std::isfinite(out));
    if (i > synth::kSampleRate / 2) {
      squares += static_cast<double>(out) * out;
    }
  }
  const int measured = synth::kSampleRate - synth::kSampleRate / 2 - 1;
  return static_cast<float>(std::sqrt(2.0 * squares / measured));
}

void testFilters() {
  synth::OnePoleLPF low;
  synth::OnePoleHPF high;
  synth::OnePoleBandpass band;
  const auto lowAt = [&](float x) { return low.process(x, 500.0f); };
  const auto highAt = [&](float x) { return high.process(x, 500.0f); };
  const auto bandAt = [&](float x) { return band.process(x, 300.0f, 3000.0f); };
  CHECK(response(lowAt, 50.0) > 0.9f);
  CHECK(response(lowAt, 8000.0) < 0.15f);
  CHECK(response(highAt, 50.0) < 0.15f);
  CHECK(response(highAt, 8000.0) > 0.9f);
  CHECK(response(bandAt, 1000.0) > 0.7f);
  CHECK(response(bandAt, 30.0) < 0.15f);
  CHECK(response(bandAt, 16000.0) < 0.35f);

  // A constant input passes the low-pass and dies out of the high-pass.
  low.reset();
  high.reset();
  float lowOut = 0.0f, highOut = 1.0f;
  for (int i = 0; i < synth::kSampleRate; ++i) {
    lowOut = low.process(1.0f, 500.0f);
    highOut = high.process(1.0f, 500.0f);
  }
  CHECK(near(lowOut, 1.0f, 1.0e-3f));
  CHECK(near(highOut, 0.0f, 1.0e-3f));
}

void testEnvelopes() {
  CHECK(synth::expDecay(-1.0f, 0.1f) == 1.0f);
  CHECK(near(synth::expDecay(0.1f, 0.1f), std::exp(-1.0f)));
  CHECK(synth::expDecay(0.1f, 0.0f) == 0.0f);
  CHECK(synth::attackDecay(-0.1f, 0.01f, 0.1f) == 0.0f);
  CHECK(near(synth::attackDecay(0.005f, 0.01f, 0.1f), 0.5f));
  CHECK(near(synth::attackDecay(0.01f, 0.01f, 0.1f), 1.0f));
  CHECK(synth::attackDecay(0.0f, 0.0f, 0.1f) == 1.0f);

  const synth::Adsr env{0.1f, 0.2f, 0.5f, 0.4f};
  CHECK(env.level(-0.01f, 1.0f) == 0.0f);
  CHECK(env.level(0.0f, 1.0f) == 0.0f);
  CHECK(near(env.level(0.05f, 1.0f), 0.5f));
  CHECK(near(env.level(0.1f, 1.0f), 1.0f));
  CHECK(near(env.level(0.2f, 1.0f), 0.75f));
  CHECK(near(env.level(0.6f, 1.0f), 0.5f));
  CHECK(near(env.level(1.0f, 1.0f), 0.5f));
  CHECK(near(env.level(1.2f, 1.0f), 0.25f));
  CHECK(env.level(1.41f, 1.0f) == 0.0f);
  // Released during the attack: fades from the level reached.
  CHECK(near(env.level(0.25f, 0.05f), 0.25f));

  const synth::Adsr instant{0.0f, 0.0f, 0.8f, 0.0f};
  CHECK(near(instant.level(0.0f, 1.0f), 0.8f));
  CHECK(instant.level(1.0f, 1.0f) == 0.0f);
}

void testDynamicsAndStereo() {
  float previous = -1.0f;
  for (int i = -500; i <= 500; ++i) {
    const float y = synth::fastTanh(i * 0.01f);
    CHECK(bounded(y));
    CHECK(y >= previous - 1.0e-6f);
    previous = y;
  }
  CHECK(synth::fastTanh(0.0f) == 0.0f);
  CHECK(near(synth::fastTanh(1.0f), std::tanh(1.0f), 0.03f));

  for (int i = -15; i <= 15; ++i) {
    float l = 0.0f, r = 0.0f;
    synth::constantPowerGains(i * 0.1f, l, r);
    CHECK(near(l * l + r * r, 1.0f));
  }
  float l = 0.0f, r = 0.0f;
  synth::constantPowerGains(-1.0f, l, r);
  CHECK(near(l, 1.0f) && near(r, 0.0f));
  synth::constantPowerGains(1.0f, l, r);
  CHECK(near(l, 0.0f) && near(r, 1.0f));
}

void testPcm() {
  CHECK(synth::floatToS16(0.0f) == 0);
  CHECK(synth::floatToS16(1.0f) == 32767);
  CHECK(synth::floatToS16(5.0f) == 32767);
  CHECK(synth::floatToS16(-5.0f) == -32767);
  CHECK(synth::floatToS16(std::numeric_limits<float>::infinity()) == 32767);
  CHECK(synth::floatToS16(std::numeric_limits<float>::quiet_NaN()) == 0);

  std::array<float, 3> target{0.1f, 0.2f, 0.3f};
  const std::array<float, 3> source{1.0f, -1.0f, 0.5f};
  synth::mixInto(target.data(), source.data(), target.size(), 0.5f);
  CHECK(near(target[0], 0.6f) && near(target[1], -0.3f) &&
        near(target[2], 0.55f));

  // On a ramp the step over the loop seam equals a normal step.
  std::vector<float> ramp(1000);
  for (size_t i = 0; i < ramp.size(); ++i) {
    ramp[i] = static_cast<float>(i) * 0.001f;
  }
  const size_t length = synth::crossfadeLoop(ramp.data(), ramp.size(), 100);
  CHECK(length == 900);
  CHECK(near(ramp[0] - ramp[length - 1], 0.001f));
  CHECK(near(ramp[100], 0.1f));
  CHECK(synth::crossfadeLoop(ramp.data(), 10, 100) == 5);
  CHECK(synth::crossfadeLoop(ramp.data(), 10, 0) == 10);
  CHECK(synth::crossfadeLoop(nullptr, 10, 2) == 0);
}

} // namespace

int main() {
  testOscillators();
  testNoise();
  testFilters();
  testEnvelopes();
  testDynamicsAndStereo();
  testPcm();
  if (g_failures != 0) {
    std::cerr << g_failures << " check(s) failed\n";
    return 1;
  }
  std::cout << "Synth tests passed\n";
  return 0;
}
