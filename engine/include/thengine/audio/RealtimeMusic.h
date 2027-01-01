#pragma once

#include "thengine/audio/MusicSequencer.h"

#include <memory>
#include <span>

namespace thengine::audio {

struct RealtimeMusicOptions {
  std::size_t trackCapacity = 4; ///< 1–32 mixer channels, independent of the 16 patch slots.
  std::size_t voiceLimit = 16; ///< 1–16 concurrent notes.
  std::size_t oscillatorLimit = 32; ///< 1–32 concurrent sources, counting additive partials.
  std::uint32_t seed = 0; ///< Derives deterministic noise streams per track and note.
  synth::ReverbSettings reverb{}; ///< One master effect, bypassed at zero wet gain.
};

struct MusicTrackMix {
  float gain = 1.0f; ///< 0–1, replacing the track's initial gain.
  float pan = 0.0f; ///< -1 (left) to +1 (right).
  bool muted = false;
};

struct RealtimeMusicStats {
  std::uint32_t stolenVoices = 0;
  std::uint32_t droppedCommands = 0;
  std::uint32_t callbackOverruns = 0; ///< Device callback exceeded its buffer time.
};

/** Sample-clock transport. Construction owns and prepares the score, and throws
 * std::invalid_argument for invalid scores or limits. Render from exactly one
 * audio consumer. Enqueue mixes from exactly one producer. Rendering and mix
 * updates are lock-free and allocation-free after construction.
 */
class RealtimeMusic {
public:
  explicit RealtimeMusic(MusicSequence sequence, RealtimeMusicOptions options = {});
  ~RealtimeMusic();
  RealtimeMusic(const RealtimeMusic &) = delete;
  RealtimeMusic &operator=(const RealtimeMusic &) = delete;

  /// Overwrite a block of 48 kHz stereo frames, continuing the same sample clock.
  void render(std::span<synth::StereoFrame> output) noexcept;

  /// False for invalid arguments or a full queue. Ramp length is in 48 kHz frames.
  /// A later update starts from the channel's current gain, including during a ramp.
  bool setTrackMix(std::size_t track, MusicTrackMix mix, std::uint32_t rampFrames = 480) noexcept;

  /// Submit both track changes together. Pan is preserved, incoming gain is explicit.
  bool crossfade(std::size_t outgoing, std::size_t incoming, float incomingGain,
                 std::uint32_t rampFrames = 4800) noexcept;

  [[nodiscard]] RealtimeMusicStats stats() const noexcept;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace thengine::audio
