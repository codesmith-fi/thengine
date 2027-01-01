#pragma once

#include "thengine/audio/RealtimeMusic.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace thengine::audio {

/**
 * Procedural laser / impact SFX synthesizer (Voidroid-style).
 *
 * Coexists with thengine::AudioSystem + Sound, which load/play WAV assets.
 * Prefer AudioManager for synthesized arcade SFX; use AudioSystem for files.
 *
 * Public header is intentionally SDL-free (PIMPL keeps SDL in the .cpp).
 *
 * API boundary note (Architecture.md §6): The sci-fi procedural synthesizer
 * methods below are frozen legacy APIs kept for existing dependent games. Do
 * not add new game-specific SFX synthesizers to AudioManager.
 */
enum class LaserType : uint8_t {
  PulseLaser = 1,
  TwinBlaster = 2,
  ScatterCannon = 3,
  HeavyPlasma = 4,
  EmpShockwave = 5,
  NovaBurst = 6,
  PerimeterField = 7,
  RicochetLaser = 8,
  SeekerMissile = 9,
  HeavyBeam = 10,
  RefractorBeam = 11,
};

/** Hull size class for procedural ship engine hum profiles. */
enum class EngineSoundClass : uint8_t {
  Small = 0,  // Fighters / interceptors (~90–130 Hz turbine hum)
  Medium = 1, // Corvettes / cruisers (~65–95 Hz warm detuned growl)
  Large = 2,  // Capitals / dreadnoughts (~38–58 Hz deep sub-bass rumble)
};

class AudioManager {
public:
  AudioManager();
  ~AudioManager();

  AudioManager(const AudioManager &) = delete;
  AudioManager &operator=(const AudioManager &) = delete;
  AudioManager(AudioManager &&) = delete;
  AudioManager &operator=(AudioManager &&) = delete;

  /** Open the default playback device (S16LE stereo @ 48 kHz). Safe if no device. */
  bool initialize();
  /// Request 256, 512, 1024 or 2048 frames when opening the device. Actual size depends on the backend.
  bool initializeWithBufferFrames(int frames);
  void shutdown() noexcept;
  [[nodiscard]] bool isInitialized() const noexcept;

  void playLaser(LaserType type = LaserType::PulseLaser,
                 float pan = 0.0f) noexcept;
  void playExplosion(float scale = 1.0f, float pan = 0.0f) noexcept;
  void playCollision(float intensity = 1.0f, float pan = 0.0f) noexcept;
  /** Sharp metallic snap for structural link breaks. */
  void playMetalSnap(float pan = 0.0f) noexcept;
  /**
   * Short bubble-pop blip. `pitch` scales base frequency (1 = default;
   * larger cluster pops typically use ~1.1–1.8).
   */
  void playPop(float pitch = 1.0f, float pan = 0.0f) noexcept;
  void playShieldHit(float pan = 0.0f) noexcept;
  void playShieldBreak(float pan = 0.0f) noexcept;
  void playTransferPulse(float pan = 0.0f) noexcept;
  void playTransferSuccess() noexcept;
  void playTransferFail() noexcept;
  void playNemesisPulse(float pan = 0.0f) noexcept;
  /**
   * Short radiation / heat-alarm beep-hum. `intensity` in [0, 1] raises
   * pitch and loudness — call on a cooldown while inside a star corona.
   */
  void playRadiationAlarm(float intensity = 0.5f,
                          float pan = 0.0f) noexcept;

  /**
   * HUDAlert SFX bus (dedicated stream). `stopHudAlert()` clears it so a
   * new alert can replace a lingering lower-priority tone without stopAll().
   * Wrappers map to transfer-fail / radiation-alarm / klaxon character.
   */
  void stopHudAlert() noexcept;
  /** ActionDenied — low double-buzz (fuel / cargo / invalid). */
  void playHudAlertActionDenied() noexcept;
  /** Warning — sharp high-pitch proximity beep. */
  void playHudAlertWarning() noexcept;
  /** Critical — urgent dual-tone klaxon (hull / overload). */
  void playHudAlertCritical() noexcept;
  /**
   * Domain rank-up milestone fanfare on the HUD-alert bus (not muffled by
   * combat SFX streams). Bright ascending procedural stinger.
   */
  void playDomainLevelUpFanfare() noexcept;

  /**
   * Continuous mining / drilling SFX while the mining laser is held.
   * Queues a short procedural loop chunk on a dedicated stream; call each
   * frame while active. `pan` follows the beam hit position.
   */
  void playMiningDrillLoopSegment(float pan = 0.0f) noexcept;
  /** Stop the mining drill loop (call when the mining button is released). */
  void stopMiningDrillLoop() noexcept;

  /**
   * Sustained hyperdrive / warp transition hum. Call each frame while
   * `intensity` > 0 (e.g. sector jump in progress); stops when
   * stopWarpDriveLoop() is called. `intensity` in [0, 1] scales loudness and
   * brightness — match gameplay warp blend so the hum ramps with the jump.
   */
  void playWarpDriveLoopSegment(float intensity = 1.0f) noexcept;
  void stopWarpDriveLoop() noexcept;

  /**
   * Subtle hull-class-scaled ship reactor/engine hum.
   * Call each frame while active; `thrustIntensity` in [0, 1] smoothly raises
   * pitch and presence from a near-silent idle to active thrust.
   */
  void playEngineHumLoopSegment(
      float thrustIntensity = 0.0f,
      EngineSoundClass soundClass = EngineSoundClass::Small) noexcept;
  void stopEngineHumLoop() noexcept;

  static constexpr size_t kNpcEngineSlotCount = 2;

  /**
   * Spatial procedural engine hum for nearby NPC ships (slots 0..1).
   * `intensity` in [0, 1] scales distance loudness, `throttle` in [0, 1]
   * raises pitch from low idle to full thrust, `pan` in [-1, 1] applies
   * constant-power stereo panning.
   */
  void playNpcEngineLoopSegment(
      size_t slot, float intensity, float throttle, float pan = 0.0f,
      EngineSoundClass soundClass = EngineSoundClass::Small) noexcept;
  void stopNpcEngineLoop(size_t slot) noexcept;
  void stopAllNpcEngineLoops() noexcept;

  /**
   * Spatial low-frequency space-station reactor hum.
   * Call each frame while a station is within audible range; `intensity` in
   * [0, 1] scales loudness/presence, `pan` in [-1, 1] applies constant-power
   * stereo panning, `pitchMultiplier` shifts fundamental pitch by station
   * archetype (e.g. 0.85–1.15), and `interiorBlend` in [0, 1] crossfades from
   * exterior reactor drone (0) to a slower pulsing docked interior sine hum (1).
   */
  void playStationHumLoopSegment(float intensity, float pan = 0.0f,
                                 float pitchMultiplier = 1.0f,
                                 float interiorBlend = 0.0f) noexcept;
  void stopStationHumLoop() noexcept;

  /**
   * Soft echoed radar ping / telemetry beacon from a nearby space station.
   * `intensity` in [0, 1] scales loudness; `pan` in [-1, 1] places the ping
   * in the stereo field; `pitchMultiplier` varies beacon tone by archetype.
   */
  void playStationBeaconPing(float intensity = 1.0f, float pan = 0.0f,
                             float pitchMultiplier = 1.0f) noexcept;

  /**
   * Spatial low-frequency gravitational wormhole anomaly hum.
   * Call each frame while a wormhole is within audible range; `intensity` in
   * [0, 1] scales loudness, `pan` in [-1, 1] applies constant-power stereo
   * panning, and `proximity` in [0, 1] applies gravitational redshift as the
   * player nears the anomaly core.
   */
  void playWormholeHumLoopSegment(float intensity, float pan = 0.0f,
                                  float proximity = 0.0f) noexcept;
  void stopWormholeHumLoop() noexcept;

  /**
   * Ethereal rising harmonic spacetime-anomaly pulse (glass-harmonica chord +
   * subtle filtered sensor crackle) from a nearby wormhole.
   */
  void playWormholeAnomalyPulse(float intensity = 1.0f,
                                float pan = 0.0f) noexcept;

  /**
   * Push mono 16-bit PCM @ 48 kHz. Expanded to interleaved stereo with
   * constant-power pan in [-1, 1] (left … right).
   */
  void playBuffer(const int16_t *monoData, size_t sampleCount,
                  float pan = 0.0f, bool clearStreams = false) noexcept;

  /**
   * As above, with a gain [0, 4] and playback speed [0.25, 4] for this play
   * only. They combine with the SFX volume and time dilation.
   */
  void playBuffer(const int16_t *monoData, size_t sampleCount, float pan,
                  float gain, float pitchRatio = 1.0f,
                  bool clearStreams = false) noexcept;

  /** Loop slots for game-rendered ambient beds and sustained sounds. */
  static constexpr size_t kCustomLoopCount = 4;

  /**
   * Append the next mono 16-bit 48 kHz segment of a loop. Call every frame
   * while the loop should sound. Returns false, and queues nothing, while
   * enough is still waiting (over half a segment, or about 85 ms if that is
   * longer), or if the slot or data is invalid or there is no device. Render the
   * next segment only after a true return, or check getLoopQueuedBytes()
   * first. `gain` [0, 4] applies to the whole slot, as setLoopGain() does.
   */
  bool queueLoopSegment(size_t slot, const int16_t *monoData,
                        size_t sampleCount, float gain = 1.0f,
                        float pan = 0.0f) noexcept;
  /** Bytes still waiting in a slot (stereo 16-bit: 4 per mono sample). */
  [[nodiscard]] size_t getLoopQueuedBytes(size_t slot) const noexcept;
  void setLoopGain(size_t slot, float gain) noexcept;
  void stopLoop(size_t slot) noexcept;
  void stopAllLoops() noexcept;

  /** Volume 0–100 of the loop slots, independent of the SFX volume. */
  void setAmbientVolume(int volume) noexcept;
  [[nodiscard]] int getAmbientVolume() const noexcept;

  /**
   * Play one cycle of interleaved stereo S16 at 48 kHz on a dedicated bus.
   * Takes ownership of the buffer. Playback follows the audio device clock,
   * continues without per-frame updates, and wraps at the sample boundary.
   * Returns false for empty or misaligned data or without a playback device.
   */
  bool playMusicLoop(std::vector<int16_t> stereo) noexcept;
  /// Play stereo S16 PCM at 48 kHz, optionally stopping at the end of one cycle.
  bool playMusicBuffer(std::vector<int16_t> stereo, bool loop) noexcept;
  /// Source frames queued to the device in the current cycle. May lead audible playback.
  [[nodiscard]] std::uint32_t getMusicBufferFrame() const noexcept;
  /** Prepare and start a live score on the sound device's callback clock.
   * Call from the main thread. Invalid scores throw before changing playback.
   * Returns false if the audio device or its postmix callback is unavailable.
   */
  bool playRealtimeMusic(MusicSequence score, RealtimeMusicOptions options = {});
  /// Main-thread updates to a running transport. See RealtimeMusic::setInstrument.
  bool setRealtimeMusicInstrument(std::size_t index, MusicInstrument instrument);
  /// See RealtimeMusic::setScore, setLoop, beat and ended.
  bool setRealtimeMusicScore(MusicSequence score, RealtimeScoreSettings settings = {});
  bool setRealtimeMusicLoop(bool loop) noexcept;
  [[nodiscard]] double getRealtimeMusicBeat() const noexcept;
  [[nodiscard]] bool realtimeMusicEnded() const noexcept;
  [[nodiscard]] std::uint32_t getRealtimeMusicFrame() const noexcept;
  bool setRealtimeMusicTrackMix(std::size_t track, MusicTrackMix mix,
                                std::uint32_t rampFrames = 480) noexcept;
  /// See the RealtimeMusic methods of the same names.
  bool setRealtimeMusicTrackBaseMix(std::size_t track, MusicTrackMix mix,
                                    std::uint32_t rampFrames = 480) noexcept;
  bool setRealtimeMusicTrackDelay(std::size_t track, synth::DelaySettings settings) noexcept;
  bool setRealtimeMusicReverb(synth::ReverbSettings settings) noexcept;
  bool setRealtimeMusicTrackSyncedDelay(std::size_t track, synth::DelaySettings settings,
                                        double beats) noexcept;
  bool crossfadeRealtimeMusic(std::size_t outgoing, std::size_t incoming, float incomingGain,
                              std::uint32_t rampFrames = 4800) noexcept;
  [[nodiscard]] RealtimeMusicStats realtimeMusicStats() const noexcept;
  /// Play a held note over any music, at the music volume. See LiveInstrument::noteOn.
  /// Also returns zero when the device or its postmix callback is unavailable.
  /// stopMusic() leaves these notes sounding and stopAll() releases them.
  std::uint32_t startLiveNote(const MusicInstrument &instrument, int pitch, float velocity = 1.0f);
  /// Change a sounding held note. See LiveInstrument::setInstrument.
  bool setLiveNoteInstrument(std::uint32_t id, const MusicInstrument &instrument);
  void stopLiveNote(std::uint32_t id) noexcept;
  void stopMusic() noexcept;
  /** Music bus volume in [0, 100], independent of SFX and ambient loops. */
  void setMusicVolume(int volume) noexcept;
  [[nodiscard]] int getMusicVolume() const noexcept;

  void stopAll() noexcept;

  /** SFX volume 0–100. */
  void setSfxVolume(int volume) noexcept;
  [[nodiscard]] int getSfxVolume() const noexcept;

  /** Alias for setSfxVolume — master bus for procedural SFX. */
  void setMasterVolume(int volume) noexcept { setSfxVolume(volume); }
  [[nodiscard]] int getMasterVolume() const noexcept { return getSfxVolume(); }

  /**
   * Gravitational time dilation in [0.25, 1.0].
   * Scales pitch/speed ratio and applies dynamic low-pass filter cutoff.
   */
  void setTimeDilation(float dilation) noexcept;
  [[nodiscard]] float getTimeDilation() const noexcept;

  /** Hotplug recovery / per-frame maintenance. */
  void update(float dt = 0.016f) noexcept;

  /**
   * Map world X into constant-power pan [-1, 1] across [arenaMinX, arenaMaxX].
   */
  [[nodiscard]] static float worldToPan(float worldX, float arenaMinX,
                                       float arenaMaxX) noexcept;

private:
  struct Impl;
  std::unique_ptr<Impl> m_impl;
};

} // namespace thengine::audio
