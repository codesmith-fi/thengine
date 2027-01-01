#pragma once

#include "thengine/audio/Synth.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace thengine::audio {

struct MusicPitchSequencer {
  bool enabled = false;
  float rateHz = 50.0f; ///< 0.125–1000 steps per second.
  std::vector<int> steps{}; ///< Up to 32 offsets, each from -48 to +48 semitones.
  bool loop = true; ///< Hold the last step when false.
  bool keySync = true; ///< Start at step zero on each note when true.
  bool pingPong = false; ///< Alternate directions without repeating endpoints. Requires loop.
};

/** Per-voice sample clock. Construction validates and copies the settings.
 *  noteOn() and nextMultiplier() are allocation-free. Use one cursor per voice.
 */
class MusicPitchStepper {
public:
  explicit MusicPitchStepper(const MusicPitchSequencer &settings,
                             int sampleRate = synth::kSampleRate);
  /** Position the cursor for a note beginning at this index on the shared sample clock. */
  void noteOn(std::uint64_t absoluteSample = 0) noexcept;
  /// Resume a held note, using its age for key sync or the current transport otherwise.
  void resume(std::uint64_t absoluteSample, std::uint64_t age) noexcept;
  /** Return the multiplier for the current sample, then advance by one sample. */
  [[nodiscard]] double nextMultiplier() noexcept;
  [[nodiscard]] bool active() const noexcept { return size_ != 0; }

private:
  std::array<double, 32> multipliers_{};
  std::size_t size_ = 0;
  std::size_t step_ = 0;
  std::size_t cycleSteps_ = 0;
  std::uint64_t phase_ = 0;
  std::uint64_t period_ = 0;
  std::uint64_t increment_ = 0;
  bool loop_ = true;
  bool keySync_ = true;
};

/** Read or write the JSON object stored under an instrument's pitchSequencer key.
 *  Invalid settings or JSON throw std::invalid_argument. Call outside audio processing.
 */
[[nodiscard]] MusicPitchSequencer parseMusicPitchSequencer(std::string_view json);
[[nodiscard]] std::string serializeMusicPitchSequencer(const MusicPitchSequencer &settings);

} // namespace thengine::audio
