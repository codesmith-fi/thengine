#include "thengine/audio/SynthEffects.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace thengine::audio::synth {
namespace {

bool inRange(float value, float low, float high) noexcept {
  return value >= low && value <= high;
}

void checkSampleRate(int sampleRate) {
  if (sampleRate < 8000 || sampleRate > 192000) {
    throw std::invalid_argument("Invalid effect sample rate");
  }
}

bool cutoffValid(float hz, int sampleRate) noexcept {
  return hz == 0.0f || inRange(hz, 20.0f, std::min(20000.0f, sampleRate * .49f));
}

std::size_t framesFor(double seconds, int sampleRate) noexcept {
  return static_cast<std::size_t>(std::llround(seconds * sampleRate));
}

std::size_t delayLength(DelaySettings settings, int sampleRate) {
  checkSampleRate(sampleRate);
  if (!Delay::valid(settings)) {
    throw std::invalid_argument("Invalid delay time, feedback or wet gain");
  }
  return framesFor(settings.seconds, sampleRate);
}

void checkReverb(ReverbSettings settings, int sampleRate) {
  checkSampleRate(sampleRate);
  if (!Reverb::valid(settings, sampleRate)) {
    throw std::invalid_argument("Invalid reverb size, decay, damping or wet gain");
  }
}

constexpr float kLargestRoom = 2.0f;

unsigned rampFrames(int sampleRate) noexcept { return static_cast<unsigned>(sampleRate / 100); }

/// The index written `length` samples before `next` in a ring of `size`.
std::size_t tap(std::size_t next, std::size_t length, std::size_t size) noexcept {
  return next >= length ? next - length : next + size - length;
}

class DelayLine {
public:
  DelayLine(std::size_t length, std::size_t capacity)
      : data_(std::max(length, capacity)), length_(length), previous_(length), requested_(length) {}

  [[nodiscard]] float read() const noexcept {
    const float value = data_[tap(next_, length_, data_.size())];
    if (fade_ == 0) return value;
    return std::lerp(value, data_[tap(next_, previous_, data_.size())],
                     static_cast<float>(fade_) / fadeFrames_);
  }

  void write(float value) noexcept {
    data_[next_] = value;
    if (++next_ == data_.size()) next_ = 0;
    if (fade_ > 0) --fade_;
    if (fade_ == 0 && requested_ != length_) startFade();
  }

  /// The capacity must cover the length. A change during a fade waits for its end.
  void resize(std::size_t length, unsigned fadeFrames) noexcept {
    requested_ = length;
    fadeFrames_ = fadeFrames;
    if (fade_ == 0 && requested_ != length_) startFade();
  }

  void reset() noexcept {
    std::ranges::fill(data_, 0.0f);
    next_ = 0;
  }

private:
  void startFade() noexcept {
    previous_ = length_;
    length_ = requested_;
    fade_ = fadeFrames_;
  }

  std::vector<float> data_;
  std::size_t next_ = 0;
  std::size_t length_, previous_, requested_;
  unsigned fade_ = 0, fadeFrames_ = 1;
};

struct Comb {
  DelayLine line;
  OnePoleLPF damping;
  EffectRamp feedback;
  float cutoff;

  static float gain(double seconds, ReverbSettings settings) noexcept {
    return static_cast<float>(std::pow(.001, seconds / settings.decaySeconds));
  }

  Comb(double unitSeconds, ReverbSettings settings, int sampleRate, float capacity)
      : line(framesFor(unitSeconds * settings.size, sampleRate), framesFor(unitSeconds * capacity, sampleRate)),
        damping(sampleRate),
        feedback(gain(unitSeconds * settings.size, settings)),
        cutoff(settings.dampingHz) {}

  void set(double unitSeconds, ReverbSettings settings, int sampleRate) noexcept {
    const auto ramp = rampFrames(sampleRate);
    line.resize(framesFor(unitSeconds * settings.size, sampleRate), ramp);
    feedback.set(gain(unitSeconds * settings.size, settings), ramp);
    cutoff = settings.dampingHz;
  }

  float process(float sample) noexcept {
    const float echo = line.read();
    line.write(sample + feedback.advance() * damping.process(echo, cutoff));
    return echo;
  }

  void reset() noexcept {
    line.reset();
    damping.reset();
  }
};

constexpr std::array kCombSeconds{0.0297, 0.0371, 0.0411, 0.0531};
constexpr std::array kDiffusionSeconds{.0049, .0091};

struct ReverbChannel {
  std::array<Comb, 4> combs;
  std::array<DelayLine, 2> diffusion;

  double offset;

  /// Capacity is the largest size that set() can reach. Zero keeps the initial size only.
  ReverbChannel(ReverbSettings settings, int sampleRate, double stereoOffset, float capacity)
      : combs{{
          {kCombSeconds[0] + stereoOffset, settings, sampleRate, capacity},
          {kCombSeconds[1] + stereoOffset, settings, sampleRate, capacity},
          {kCombSeconds[2] + stereoOffset, settings, sampleRate, capacity},
          {kCombSeconds[3] + stereoOffset, settings, sampleRate, capacity}
        }},
        diffusion{{
          DelayLine(framesFor((kDiffusionSeconds[0] + stereoOffset) * settings.size, sampleRate),
                    framesFor((kDiffusionSeconds[0] + stereoOffset) * capacity, sampleRate)),
          DelayLine(framesFor((kDiffusionSeconds[1] + stereoOffset) * settings.size, sampleRate),
                    framesFor((kDiffusionSeconds[1] + stereoOffset) * capacity, sampleRate))
        }},
        offset(stereoOffset) {}

  void set(ReverbSettings settings, int sampleRate) noexcept {
    for (std::size_t i = 0; i < combs.size(); ++i)
      combs[i].set(kCombSeconds[i] + offset, settings, sampleRate);
    for (std::size_t i = 0; i < diffusion.size(); ++i)
      diffusion[i].resize(framesFor((kDiffusionSeconds[i] + offset) * settings.size, sampleRate),
                          rampFrames(sampleRate));
  }

  float process(float sample) noexcept {
    float wet = 0.0f;
    for (auto &comb : combs) wet += comb.process(sample);
    wet *= .25f;

    // All-pass stages scatter the echoes while retaining their frequency balance.
    constexpr float gain = .55f;
    for (auto &line : diffusion) {
      const float output = line.read() - gain * wet;
      line.write(wet + gain * output);
      wet = output;
    }
    return wet;
  }

  void reset() noexcept {
    for (auto &comb : combs) comb.reset();
    for (auto &line : diffusion) line.reset();
  }
};

template <typename Effect>
void processLoop(std::span<StereoFrame> frames, Effect &effect, std::size_t warmup) {
  std::size_t cursor = (frames.size() - warmup % frames.size()) % frames.size();
  for (std::size_t i = 0; i < warmup; ++i) {
    (void)effect.process(frames[cursor]);
    if (++cursor == frames.size()) cursor = 0;
  }
  for (auto &frame : frames) frame = effect.process(frame);
}

} // namespace

VoiceFilter::VoiceFilter(VoiceFilterSettings settings, int sampleRate)
    : settings_(settings), highPass_(sampleRate), lowPass_(sampleRate),
      radiansPerHz_(static_cast<float>(kTwoPi * .5) / std::max(1, sampleRate)),
      maxHz_(std::min(20000.f, .49f * sampleRate)), resonance_(settings.resonance) {
  checkSampleRate(sampleRate);
  if (!inRange(settings.keyTrack, -1, 1) || !inRange(settings.velocityOctaves, -4, 4) ||
      !inRange(settings.velocityResonance, -1, 1) || !inRange(settings.lfoHz, .01f, 30) ||
      !inRange(settings.lfoOctaves, 0, 4)) throw std::invalid_argument("Invalid filter modulation");
  if (!inRange(settings.resonance, 0, 1)) throw std::invalid_argument("Invalid filter resonance");
  if (!cutoffValid(settings.bandPassHz, sampleRate) ||
      !cutoffValid(settings.bandPassPeakHz, sampleRate) ||
      (settings.bandPassHz == 0 && settings.bandPassPeakHz != 0) ||
      !cutoffValid(settings.highPassHz, sampleRate) ||
      !cutoffValid(settings.lowPassHz, sampleRate) ||
      !cutoffValid(settings.lowPassPeakHz, sampleRate) ||
      !cutoffValid(settings.highPassPeakHz, sampleRate) ||
      (settings.highPassHz == 0.0f && settings.highPassPeakHz != 0.0f) ||
      (settings.lowPassHz == 0.0f && settings.lowPassPeakHz != 0.0f)) {
    throw std::invalid_argument("Invalid voice filter cutoff");
  }
}

void VoiceFilter::noteOn(int pitch, float velocity, FilterRouting routing) noexcept {
  reset();
  bypass_ = !routing.enabled;
  const float v = std::isfinite(velocity) ? std::clamp(velocity, 0.f, 1.f) : 0.f;
  const float octaves = (std::clamp(pitch, 0, 127) - 60) / 12.f;
  scale_ = std::exp2((routing.keyTrack ? settings_.keyTrack * octaves : 0.f) +
                     (routing.velocityCutoff ? settings_.velocityOctaves * v : 0.f));
  resonanceRouted_ = routing.resonance;
  resonance_ = routing.resonance ? std::clamp(settings_.resonance +
      (routing.velocityResonance ? settings_.velocityResonance * v : 0.f), 0.f, 1.f) : 0.f;
  phaseStep_ = routing.lfo && settings_.lfoOctaves > 0 ? 2 * radiansPerHz_ * settings_.lfoHz : 0;
}

// Trapezoidal state-variable filter, with independent integrators per stage.
float VoiceFilter::StateVariable::process(float input, float g, float damping, bool bandPass) noexcept {
  const float b = (band + g * (input - low)) / (1 + g * (g + damping));
  const float l = low + g * b;
  band = 2 * b - band;
  low = 2 * l - low;
  return bandPass ? b : l;
}

void VoiceFilter::resumeFrom(const VoiceFilter &previous) noexcept {
  if (previous.radiansPerHz_ != radiansPerHz_ || previous.bypass_ || bypass_) return;
  phase_ = previous.phase_;
  if (settings_.highPassHz && previous.settings_.highPassHz) highPass_ = previous.highPass_;
  if (settings_.lowPassHz && previous.settings_.lowPassHz) {
    lowPass_ = previous.lowPass_;
    if (resonance_ && previous.resonance_) lp_ = previous.lp_;
  }
  if (settings_.bandPassHz && previous.settings_.bandPassHz) bp_ = previous.bp_;
}

float VoiceFilter::process(float sample, float envelopeLevel) noexcept {
  return processStages(sample, envelopeLevel, scale_, resonance_, resonance_ > 0);
}

float VoiceFilter::process(float sample, float envelopeLevel, float cutoffScale,
                           float resonanceOffset) noexcept {
  const float resonance = resonanceRouted_ ? std::clamp(resonance_ + resonanceOffset, 0.f, 1.f) : 0.f;
  // Keep the resonant stage running at zero so a later rise starts from current history.
  return processStages(sample, envelopeLevel, scale_ * cutoffScale, resonance, resonanceRouted_);
}

float VoiceFilter::processStages(float sample, float envelopeLevel, float scale, float resonance,
                                 bool resonant) noexcept {
  if (bypass_) return sample;
  if (phaseStep_ > 0) {
    scale *= std::exp2(settings_.lfoOctaves * std::sin(phase_));
    phase_ += phaseStep_;
    if (phase_ >= kTwoPi) phase_ -= static_cast<float>(kTwoPi);
  }
  if (settings_.highPassHz != 0.0f) {
    const float cutoff = settings_.highPassPeakHz == 0.0f ? settings_.highPassHz
        : std::lerp(settings_.highPassHz, settings_.highPassPeakHz, std::clamp(envelopeLevel, 0.0f, 1.0f));
    sample = highPass_.process(sample, std::clamp(cutoff * scale, 20.f, maxHz_));
  }
  const float damping = std::lerp(1.414214f, .25f, resonance);
  if (settings_.bandPassHz != 0) {
    const float centre = settings_.bandPassPeakHz == 0 ? settings_.bandPassHz
        : std::lerp(settings_.bandPassHz, settings_.bandPassPeakHz, std::clamp(envelopeLevel, 0.f, 1.f));
    const float g = std::tan(radiansPerHz_ * std::clamp(centre * scale, 20.f, maxHz_));
    sample = bp_.process(sample, g, damping, true);
  }
  if (settings_.lowPassHz != 0.0f) {
    float cutoff = settings_.lowPassPeakHz == 0.0f ? settings_.lowPassHz
        : std::lerp(settings_.lowPassHz, settings_.lowPassPeakHz, std::clamp(envelopeLevel, 0.0f, 1.0f));
    cutoff = std::clamp(cutoff * scale, 20.f, maxHz_);
    const float dry = sample;
    sample = lowPass_.process(sample, cutoff);
    if (resonant) {
      const float low = lp_.process(dry, std::tan(radiansPerHz_ * cutoff), damping, false);
      sample = std::lerp(sample, low, resonance);
    }
  }
  return sample;
}

void VoiceFilter::reset() noexcept {
  highPass_.reset();
  lowPass_.reset();
  phase_ = 0;
  bp_ = lp_ = {};
}

Delay::Delay(DelaySettings settings, int sampleRate)
    : Delay(settings, sampleRate, EffectCapacity::Fixed) {}

Delay::Delay(DelaySettings settings, int sampleRate, EffectCapacity capacity)
    : length_(delayLength(settings, sampleRate)), previous_(length_), requested_(length_),
      fadeFrames_(rampFrames(sampleRate)), feedback_(settings.feedback), wet_(settings.wet),
      sampleRate_(sampleRate), adjustable_(capacity == EffectCapacity::Adjustable) {
  history_.resize(adjustable_ ? framesFor(2.0, sampleRate) : length_);
}

bool Delay::valid(DelaySettings settings) noexcept {
  return inRange(settings.seconds, .005f, 2.0f) && inRange(settings.feedback, 0.0f, .8f) &&
         inRange(settings.wet, 0.0f, 1.0f);
}

bool Delay::set(DelaySettings settings) noexcept {
  if (!adjustable_ || !valid(settings)) return false;
  requested_ = framesFor(settings.seconds, sampleRate_);
  feedback_.set(settings.feedback, fadeFrames_);
  wet_.set(settings.wet, fadeFrames_);
  return true;
}

StereoFrame Delay::process(StereoFrame dry) noexcept {
  if (!adjustable_ && wet_.value == 0.0f) return dry;
  // A time change during a fade waits for its end.
  if (fade_ == 0 && requested_ != length_) {
    previous_ = length_;
    length_ = requested_;
    fade_ = fadeFrames_;
  }
  auto echo = history_[tap(next_, length_, history_.size())];
  if (fade_ > 0) {
    const auto old = history_[tap(next_, previous_, history_.size())];
    const float amount = static_cast<float>(fade_--) / fadeFrames_;
    echo = {std::lerp(echo.left, old.left, amount), std::lerp(echo.right, old.right, amount)};
  }
  const float feedback = feedback_.advance();
  const float wet = wet_.advance();
  history_[next_] = {dry.left + echo.left * feedback, dry.right + echo.right * feedback};
  if (++next_ == history_.size()) next_ = 0;
  return {dry.left + echo.left * wet, dry.right + echo.right * wet};
}

void Delay::reset() noexcept {
  std::ranges::fill(history_, StereoFrame{});
  next_ = 0;
}

struct Reverb::Impl {
  ReverbChannel left;
  ReverbChannel right;
  EffectRamp wet;
  int sampleRate;
  bool adjustable;

  Impl(ReverbSettings settings, int rate, bool canAdjust)
      : left(settings, rate, 0.0, canAdjust ? kLargestRoom : 0),
        right(settings, rate, .0017, canAdjust ? kLargestRoom : 0), wet(settings.wet),
        sampleRate(rate), adjustable(canAdjust) {}
};

Reverb::Reverb(ReverbSettings settings, int sampleRate)
    : Reverb(settings, sampleRate, EffectCapacity::Fixed) {}

Reverb::Reverb(ReverbSettings settings, int sampleRate, EffectCapacity capacity) {
  checkReverb(settings, sampleRate);
  const bool adjustable = capacity == EffectCapacity::Adjustable;
  if (adjustable || settings.wet > 0.0f) impl_ = std::make_unique<Impl>(settings, sampleRate, adjustable);
}

Reverb::~Reverb() = default;

bool Reverb::valid(ReverbSettings settings, int sampleRate) noexcept {
  return inRange(settings.size, .5f, kLargestRoom) && inRange(settings.decaySeconds, .2f, 8.0f) &&
         settings.dampingHz != 0.0f && cutoffValid(settings.dampingHz, sampleRate) &&
         inRange(settings.wet, 0.0f, 1.0f);
}

bool Reverb::set(ReverbSettings settings) noexcept {
  if (!impl_ || !impl_->adjustable || !valid(settings, impl_->sampleRate)) return false;
  impl_->left.set(settings, impl_->sampleRate);
  impl_->right.set(settings, impl_->sampleRate);
  impl_->wet.set(settings.wet, rampFrames(impl_->sampleRate));
  return true;
}

StereoFrame Reverb::process(StereoFrame dry) noexcept {
  if (!impl_) return dry;
  const float left = impl_->left.process(.8f * dry.left + .2f * dry.right);
  const float right = impl_->right.process(.8f * dry.right + .2f * dry.left);
  const float wet = impl_->wet.advance();
  return {dry.left + left * wet, dry.right + right * wet};
}

void Reverb::reset() noexcept {
  if (!impl_) return;
  impl_->left.reset();
  impl_->right.reset();
}

void applyLoopDelay(std::span<StereoFrame> frames, DelaySettings settings, int sampleRate) {
  const auto length = delayLength(settings, sampleRate);
  if (frames.empty() || settings.wet == 0.0f) return;
  Delay delay(settings, sampleRate);
  // Prime until the omitted echoes fall 120 dB below the incoming signal.
  const auto repeats = settings.feedback == 0.0f ? std::size_t{1}
      : static_cast<std::size_t>(std::ceil(std::log(1e-6) / std::log(settings.feedback))) + 1;
  processLoop(frames, delay, repeats * length);
}

void applyLoopReverb(std::span<StereoFrame> frames, ReverbSettings settings, int sampleRate) {
  checkReverb(settings, sampleRate);
  if (frames.empty() || settings.wet == 0.0f) return;
  Reverb reverb(settings, sampleRate);
  // Two decay times put the omitted history below 16-bit PCM precision.
  processLoop(frames, reverb, framesFor(2.0 * settings.decaySeconds + 0.5, sampleRate));
}

} // namespace thengine::audio::synth
