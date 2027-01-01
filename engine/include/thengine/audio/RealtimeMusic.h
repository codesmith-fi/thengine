#pragma once

#include "thengine/audio/MusicSequencer.h"

#include <memory>
#include <span>

namespace thengine::audio {

struct RealtimeMusicOptions {
  std::size_t trackCapacity = 4; ///< 1–32 mixer channels.
  std::size_t voiceLimit = 16; ///< 1–64 concurrent notes.
  std::size_t oscillatorLimit = 32; ///< 1–128 concurrent sources, counting additive partials.
  std::uint32_t seed = 0; ///< Derives deterministic noise streams per track and note.
  synth::ReverbSettings reverb{}; ///< One master effect, bypassed at zero wet gain.
  bool loop = true;
  std::size_t instrumentCapacity = 16; ///< 1–32 prepared patches.
  std::vector<synth::DelaySettings> delays{}; ///< Optional delay by track index.
  std::vector<MusicTrackAutomation> automation{}; ///< Optional mix and parameter curves by track index.
  bool deriveNoiseSeed = true; ///< False uses the original offline noise sequence.
  std::vector<bool> muted{}; ///< Optional initial mute by track index. See setTrackBaseMix.
  /// Reserve a delay for every track and the reverb, so setTrackDelay and setReverb work.
  bool adjustableEffects = false;
  /// After its length, a one-shot continues with releases and echoes in place of silence.
  bool ringOut = false;
  bool allowEmpty = false; ///< Start without notes, which setScore can add later.
  /// Tempo-synced delay times by track index. See MusicLoopEffects::delayBeats.
  std::vector<double> delayBeats{};
  std::vector<MusicDucking> ducking{}; ///< See MusicLoopEffects::ducking.
};

/// The parts of RealtimeMusicOptions that belong to a replacement score.
struct RealtimeScoreSettings {
  std::vector<MusicTrackAutomation> automation{}; ///< Replaces the curves of every track.
  std::vector<synth::DelaySettings> delays{}; ///< By track index. Read for added tracks only.
  std::vector<bool> muted{}; ///< By track index. Read for added tracks only.
  std::vector<double> delayBeats{}; ///< By track index. Read for added tracks only.
  std::vector<MusicDucking> ducking{}; ///< Replaces the ducking of every track.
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

  /// Prepare on the producer thread. Throws for invalid synthesis settings.
  /// False on invalid index, excess sources or full queue. Includes held notes.
  bool setInstrument(std::size_t index, MusicInstrument instrument);

  /** Replace notes, automation, tempo, length and each track's instrument during
   * playback. Prepare on the producer thread. Playback keeps its beat position, or
   * wraps when the score becomes shorter. A sounding note continues while its track,
   * instrument, beat and pitch stay the same, and is released otherwise. New notes
   * under the playhead start at once.
   *
   * Tracks and instruments keep their index. Give at least as many as in the
   * previous score, and leave the notes of a removed track empty. Extra ones are
   * added up to the capacities. Existing tracks keep their mix and delay, and
   * existing instruments keep their patch, so use the setters to change those.
   * Setters for an added track return false until the renderer has the new score.
   *
   * Throws std::invalid_argument for an invalid score, and playback continues
   * unchanged. A score without notes is valid here. False when the queue shared with setInstrument is full.
   */
  bool setScore(MusicSequence sequence, RealtimeScoreSettings settings = {});
  /// Choose what happens at the end of the score. Looping an ended score restarts it.
  void setLoop(bool loop) noexcept;
  /// Rendered position in quarter-note beats, including tempo changes.
  [[nodiscard]] double beat() const noexcept;
  /// True when a one-shot has reached its length. Its tail may still sound.
  [[nodiscard]] bool ended() const noexcept;

  /// Rendered 48 kHz frames in this cycle. A one-shot stops at its length.
  [[nodiscard]] std::uint32_t frame() const noexcept;

  /// False for invalid arguments or a full queue. Ramp length is in 48 kHz frames.
  /// A later update starts from the channel's current gain, including during a ramp.
  bool setTrackMix(std::size_t track, MusicTrackMix mix, std::uint32_t rampFrames = 480) noexcept;

  /// Change the track's own gain, pan and mute, and keep its automation. Gain and pan
  /// lanes replace those settings where they apply, and mute silences the track
  /// regardless. Ends an override from setTrackMix. Otherwise like setTrackMix.
  bool setTrackBaseMix(std::size_t track, MusicTrackMix mix, std::uint32_t rampFrames = 480) noexcept;

  /// Need `adjustableEffects`. Existing echoes and tails continue through the change.
  /// False without that option, for invalid settings or a full queue.
  bool setTrackDelay(std::size_t track, synth::DelaySettings settings) noexcept;
  bool setReverb(synth::ReverbSettings settings) noexcept;
  /// Like setTrackDelay, with a time in beats that follows later tempo changes.
  /// `settings.seconds` is ignored. setTrackDelay ends the tempo sync.
  bool setTrackSyncedDelay(std::size_t track, synth::DelaySettings settings, double beats) noexcept;

  /// Submit both track changes together. Pan is preserved, incoming gain is explicit.
  bool crossfade(std::size_t outgoing, std::size_t incoming, float incomingGain,
                 std::uint32_t rampFrames = 4800) noexcept;

  [[nodiscard]] RealtimeMusicStats stats() const noexcept;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace thengine::audio
