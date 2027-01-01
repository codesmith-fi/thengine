#include "thengine/audio/MusicPitchSequencer.h"

#include "thengine/nlohmann/json.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace thengine::audio {
namespace {

// All float rates between 0.125 and 1000 are exact in this clock's fixed-point units.
constexpr std::uint64_t kRateUnits = std::uint64_t{1} << 26;

void validate(const MusicPitchSequencer &settings) {
  if (!(settings.rateHz >= .125f && settings.rateHz <= 1000) || settings.steps.size() > 32 ||
      (settings.pingPong && !settings.loop) ||
      (settings.enabled && settings.steps.empty()) ||
      !std::ranges::all_of(settings.steps, [](int step) { return step >= -48 && step <= 48; })) {
    throw std::invalid_argument("Invalid music pitch sequencer rate or steps");
  }
}

std::uint64_t clockPhase(std::uint64_t sample, std::uint64_t increment, std::uint64_t cycle) noexcept {
  if (sample <= std::numeric_limits<std::uint64_t>::max() / increment) {
    return (sample * increment) % cycle;
  }
  // Reduce each term before multiplying when the absolute clock is very large.
  std::uint64_t phase = 0;
  while (sample != 0) {
    if (sample & 1u) phase = (phase + increment) % cycle;
    increment = (increment * 2) % cycle;
    sample >>= 1;
  }
  return phase;
}

} // namespace

MusicPitchStepper::MusicPitchStepper(const MusicPitchSequencer &settings, int sampleRate)
    : loop_(settings.loop), keySync_(settings.keySync) {
  validate(settings);
  if (sampleRate < 8000 || sampleRate > 192000) {
    throw std::invalid_argument("Invalid music pitch sequencer sample rate");
  }
  if (!settings.enabled || std::ranges::all_of(settings.steps, [](int step) { return step == 0; })) return;

  size_ = settings.steps.size();
  cycleSteps_ = settings.pingPong && size_ > 1 ? 2 * (size_ - 1) : size_;
  period_ = kRateUnits * static_cast<std::uint64_t>(sampleRate);
  increment_ = static_cast<std::uint64_t>(settings.rateHz * static_cast<double>(kRateUnits));
  for (std::size_t i = 0; i < size_; ++i) {
    multipliers_[i] = std::exp2(settings.steps[i] / 12.0);
  }
}

void MusicPitchStepper::noteOn(std::uint64_t absoluteSample) noexcept {
  resume(absoluteSample, 0);
}

void MusicPitchStepper::resume(std::uint64_t absoluteSample, std::uint64_t age) noexcept {
  phase_ = 0;
  step_ = 0;
  if (!active()) return;
  if (keySync_) absoluteSample = age;

  const auto lastStep = period_ * (size_ - 1);
  if (!loop_ && absoluteSample >= (lastStep + increment_ - 1) / increment_) {
    step_ = size_ - 1;
    return;
  }
  const auto phase = clockPhase(absoluteSample, increment_, period_ * cycleSteps_);
  step_ = static_cast<std::size_t>(phase / period_);
  phase_ = phase % period_;
}

double MusicPitchStepper::nextMultiplier() noexcept {
  if (!active()) return 1.0;
  const double multiplier = multipliers_[step_ < size_ ? step_ : cycleSteps_ - step_];
  if (loop_ || step_ + 1 < size_) {
    phase_ += increment_;
    if (phase_ >= period_) {
      phase_ -= period_;
      if (++step_ == cycleSteps_) step_ = 0;
    }
  }
  return multiplier;
}

MusicPitchSequencer parseMusicPitchSequencer(std::string_view text) {
  using nlohmann::json;
  try {
    const auto object = json::parse(text.begin(), text.end());
    if (!object.is_object()) throw std::invalid_argument("Expected a music pitch sequencer object");
    MusicPitchSequencer result;
    for (const auto &field : object.items()) {
      const auto &key = field.key();
      const auto &value = field.value();
      if (key == "enabled") result.enabled = value.get<bool>();
      else if (key == "loop") result.loop = value.get<bool>();
      else if (key == "pingPong") result.pingPong = value.get<bool>();
      else if (key == "keySync") result.keySync = value.get<bool>();
      else if (key == "rateHz") {
        const double rate = value.get<double>();
        if (!(rate >= .125 && rate <= 1000)) throw std::invalid_argument("Invalid pitch sequencer rateHz");
        result.rateHz = static_cast<float>(rate);
      } else if (key == "steps") {
        if (!value.is_array() || value.size() > 32) throw std::invalid_argument("Expected up to 32 pitch steps");
        for (const auto &entry : value) {
          if (!entry.is_number_integer()) throw std::invalid_argument("Expected an integer pitch step");
          const double semitones = entry.get<double>();
          if (semitones < -48 || semitones > 48) {
            throw std::invalid_argument("Expected pitch steps from -48 to +48 semitones");
          }
          result.steps.push_back(static_cast<int>(semitones));
        }
      } else {
        throw std::invalid_argument("Unknown pitch sequencer field: " + key);
      }
    }
    validate(result);
    return result;
  } catch (const json::exception &error) {
    throw std::invalid_argument(std::string("Invalid music pitch sequencer JSON: ") + error.what());
  }
}

std::string serializeMusicPitchSequencer(const MusicPitchSequencer &settings) {
  validate(settings);
  nlohmann::json object{{"enabled", settings.enabled}, {"rateHz", settings.rateHz},
                        {"steps", settings.steps}, {"loop", settings.loop},
                        {"keySync", settings.keySync}};
  if (settings.pingPong) object["pingPong"] = true;
  return object.dump();
}

} // namespace thengine::audio
