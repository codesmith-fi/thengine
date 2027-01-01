#pragma once

#include "thengine/audio/RealtimeMusic.h"

#include <cstdint>
#include <memory>
#include <span>

namespace thengine::audio {

/** Notes that sound until released, for keyboards and previews. Up to 16 at a
 * time, centred, at the level of a sequencer track with gain 0.8. Call the note
 * functions from one producer thread and render() from one audio consumer.
 * Rendering is lock-free and allocation-free.
 */
class LiveInstrument {
public:
  LiveInstrument();
  ~LiveInstrument();
  LiveInstrument(const LiveInstrument &) = delete;
  LiveInstrument &operator=(const LiveInstrument &) = delete;

  /// Start a note with a copy of the instrument. Returns its ID, or zero for an
  /// invalid pitch or velocity or when every voice is busy. Throws
  /// std::invalid_argument for invalid synthesis settings.
  std::uint32_t noteOn(const MusicInstrument &instrument, int pitch, float velocity = 1.0f);
  /// Change the sound of one note without restarting it. Throws for invalid synthesis
  /// settings. False for an unknown or ended note, or while its previous change is
  /// pending, when the latest edit should be retried later.
  bool setInstrument(std::uint32_t id, const MusicInstrument &instrument);
  /// Begin the release of one note. A tap sounds for at least 10 ms. Unknown IDs are ignored.
  void noteOff(std::uint32_t id) noexcept;
  void allNotesOff() noexcept;

  /// Overwrite a block of 48 kHz stereo frames.
  void render(std::span<synth::StereoFrame> output) noexcept;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace thengine::audio
