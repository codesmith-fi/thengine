#include "thengine/audio/AudioManager.h"
#include "thengine/audio/Synth.h"
#include "thengine/DebugLogger.h"
#include "audio/MusicLoopStream.h"
#include "audio/RealtimeMusicOutput.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace thengine::audio {

namespace {

using synth::constantPowerGains;
using synth::fastTanh;
using synth::kPi;
using synth::kSampleRate;
using synth::kTwoPi;
using synth::OnePoleLPF;

SDL_AudioSpec makeDeviceSpec() noexcept {
  SDL_AudioSpec spec{};
  spec.format = SDL_AUDIO_S16LE;
  spec.channels = 2;
  spec.freq = kSampleRate;
  return spec;
}

float sanitizeGain(float gain) noexcept {
  return std::isfinite(gain) ? std::clamp(gain, 0.0f, 4.0f) : 0.0f;
}

void panToStereo(const int16_t *monoData, size_t sampleCount, float pan,
                 std::vector<int16_t> &stereo) {
  float gainL = 0.0f;
  float gainR = 0.0f;
  constantPowerGains(pan, gainL, gainR);
  stereo.resize(sampleCount * 2);
  for (size_t i = 0; i < sampleCount; ++i) {
    const float s = static_cast<float>(monoData[i]);
    stereo[i * 2] =
        static_cast<int16_t>(std::clamp(s * gainL, -32768.0f, 32767.0f));
    stereo[i * 2 + 1] =
        static_cast<int16_t>(std::clamp(s * gainR, -32768.0f, 32767.0f));
  }
}

struct EngineVoiceState {
  SDL_AudioStream *stream = nullptr;
  double phaseA = 0.0;
  double phaseB = 0.0;
  uint32_t sampleIdx = 0;
  float lastIntensity = 0.0f;
  float lastThrottle = 0.0f;
  float lastPan = 0.0f;
  OnePoleLPF lpf;
  OnePoleLPF noiseLpf;

  void resetState() noexcept {
    phaseA = 0.0;
    phaseB = 0.0;
    sampleIdx = 0;
    lastIntensity = 0.0f;
    lastThrottle = 0.0f;
    lastPan = 0.0f;
    lpf.reset();
    noiseLpf.reset();
  }
};

void renderEngineVoiceSegment(EngineVoiceState &voice, float intensity,
                              float throttle, float pan,
                              EngineSoundClass soundClass,
                              float masterGainScale) noexcept {
  if (!voice.stream) {
    return;
  }
  const float targetIntensity = std::clamp(intensity, 0.0f, 1.0f);
  const float targetThrottle = std::clamp(throttle, 0.0f, 1.0f);
  const float targetPan = std::clamp(pan, -1.0f, 1.0f);

  if (targetIntensity <= 1.0e-4f && voice.lastIntensity <= 1.0e-4f) {
    SDL_LockAudioStream(voice.stream);
    SDL_ClearAudioStream(voice.stream);
    SDL_UnlockAudioStream(voice.stream);
    voice.resetState();
    return;
  }

  constexpr int kSegmentSamples = 4096;
  constexpr int kHalfSegment = kSegmentSamples / 2;
  constexpr uint32_t kQueuedTarget =
      static_cast<uint32_t>(kHalfSegment * sizeof(int16_t) * 2);

  if (SDL_GetAudioStreamQueued(voice.stream) > static_cast<int>(kQueuedTarget)) {
    return;
  }

  const float startIntensity = voice.lastIntensity;
  const float startThrottle = voice.lastThrottle;
  const float startPan = voice.lastPan;
  double phaseA = voice.phaseA;
  double phaseB = voice.phaseB;
  const double t0 = static_cast<double>(voice.sampleIdx) / kSampleRate;
  synth::LfsrNoise airNoise(static_cast<uint16_t>(0x6A3Du ^ voice.sampleIdx));

  std::array<int16_t, static_cast<size_t>(kSegmentSamples) * 2> stereo{};
  constexpr float kInvSeg = 1.0f / static_cast<float>(kSegmentSamples);
  float startGainL = 0.0f, startGainR = 0.0f;
  float targetGainL = 0.0f, targetGainR = 0.0f;
  constantPowerGains(startPan, startGainL, startGainR);
  constantPowerGains(targetPan, targetGainL, targetGainR);

  for (int i = 0; i < kSegmentSamples; ++i) {
    const float u = static_cast<float>(i) * kInvSeg;
    const float curIntensity = std::lerp(startIntensity, targetIntensity, u);
    const float curThrottle = std::lerp(startThrottle, targetThrottle, u);
    const double t = t0 + static_cast<double>(i) / kSampleRate;

    float baseFreq = 90.0f;
    float secondMult = 2.0f;
    float lpfCut = 220.0f;
    float raw = 0.0f;

    switch (soundClass) {
    case EngineSoundClass::Small: {
      // Fighter turbine (~90-130 Hz): crisp sine/triangle + subtle filtered air
      // rush on thrust.
      baseFreq = 90.0f + 40.0f * curThrottle;
      secondMult = 2.0f;
      lpfCut = 210.0f + 190.0f * curThrottle;
      const float mod =
          0.95f + 0.05f * static_cast<float>(std::sin(kTwoPi * 2.1 * t));
      const float tone =
          0.62f * synth::sine(phaseA) + 0.30f * synth::triangle(phaseB);
      const float air =
          voice.noiseLpf.process(airNoise.next(),
                                 280.0f + 260.0f * curThrottle) *
          (0.14f * curThrottle);
      raw = tone * mod + air;
      break;
    }
    case EngineSoundClass::Medium: {
      // Corvette/cruiser (~65-95 Hz): two slightly detuned warm waves.
      baseFreq = 65.0f + 30.0f * curThrottle;
      secondMult = 1.015f;
      lpfCut = 175.0f + 155.0f * curThrottle;
      const float mod =
          0.93f + 0.07f * static_cast<float>(std::sin(kTwoPi * 1.15 * t));
      raw = (0.52f * synth::sine(phaseA) + 0.34f * synth::triangle(phaseB) +
             0.22f * synth::sine(phaseA * 2.0)) *
            mod;
      break;
    }
    case EngineSoundClass::Large: {
      // Capital/dreadnought (~38-58 Hz): slow, heavy sub-bass + warm octave so
      // it carries on both subwoofers and desktop speakers.
      baseFreq = 38.0f + 20.0f * curThrottle;
      secondMult = 1.008f;
      lpfCut = 125.0f + 115.0f * curThrottle;
      const float mod =
          0.90f + 0.10f * static_cast<float>(std::sin(kTwoPi * 0.65 * t));
      raw = (0.58f * synth::sine(phaseA) + 0.34f * synth::sine(phaseB) +
             0.28f * synth::triangle(phaseA * 2.0) +
             0.16f * synth::sine(phaseA * 3.0)) *
            mod;
      break;
    }
    }

    const float filtered = voice.lpf.process(raw, lpfCut);
    const float warm = fastTanh(filtered * 1.15f);
    const float pcm = warm * (masterGainScale * curIntensity) * 28000.0f;

    const float gainL = std::lerp(startGainL, targetGainL, u);
    const float gainR = std::lerp(startGainR, targetGainR, u);
    stereo[static_cast<size_t>(i) * 2] =
        static_cast<int16_t>(std::clamp(pcm * gainL, -32768.0f, 32767.0f));
    stereo[static_cast<size_t>(i) * 2 + 1] =
        static_cast<int16_t>(std::clamp(pcm * gainR, -32768.0f, 32767.0f));

    const double stepA = kTwoPi * static_cast<double>(baseFreq) / kSampleRate;
    const double stepB =
        kTwoPi * static_cast<double>(baseFreq * secondMult) / kSampleRate;
    phaseA += stepA;
    if (phaseA >= kTwoPi) {
      phaseA -= kTwoPi;
    }
    phaseB += stepB;
    if (phaseB >= kTwoPi) {
      phaseB -= kTwoPi;
    }
  }

  voice.phaseA = phaseA;
  voice.phaseB = phaseB;
  voice.sampleIdx += static_cast<uint32_t>(kSegmentSamples);
  voice.lastIntensity = targetIntensity;
  voice.lastThrottle = targetThrottle;
  voice.lastPan = targetPan;

  SDL_LockAudioStream(voice.stream);
  SDL_PutAudioStreamData(
      voice.stream, stereo.data(),
      static_cast<int>(stereo.size() * sizeof(int16_t)));
  SDL_UnlockAudioStream(voice.stream);
}

} // namespace

struct AudioManager::Impl {
  SDL_AudioDeviceID deviceId = 0;
  const char *bufferHint = "2048";
  MusicLoopStream music;
  std::unique_ptr<detail::RealtimeMusicOutput> realtimeMusic;
  std::atomic<detail::RealtimeMusicOutput *> realtimeInCallback{nullptr};
  std::atomic<bool> realtimeReading{false};
  std::atomic<int> realtimeVolume{100};
  // Created on first use and kept until the callback is removed in shutdown().
  std::unique_ptr<detail::LiveInstrumentOutput> liveInstrument;
  std::atomic<detail::LiveInstrumentOutput *> liveInCallback{nullptr};
  bool postmixInstalled = false;

  static_assert(decltype(realtimeInCallback)::is_always_lock_free);
  static_assert(decltype(realtimeReading)::is_always_lock_free);
  static_assert(decltype(realtimeVolume)::is_always_lock_free);
  static_assert(std::atomic<float>::is_always_lock_free);

  void suspendRealtimeMusic() noexcept {
    realtimeInCallback.store(nullptr);
    // Sequential consistency pairs this with the callback's reader flag and pointer reload.
    while (realtimeReading.load()) std::this_thread::yield();
  }

  void stopRealtimeMusic() noexcept {
    suspendRealtimeMusic();
    realtimeMusic.reset();
  }
  static constexpr size_t kChannelCount = 8;
  std::array<SDL_AudioStream *, kChannelCount> streams{};
  /** Dedicated stream for continuous mining drill loop (not mixed with one-shot SFX). */
  SDL_AudioStream *miningDrillStream = nullptr;
  uint32_t miningDrillPhase = 0;
  SDL_AudioStream *warpDriveStream = nullptr;
  uint32_t warpDrivePhase = 0;
  EngineVoiceState playerEngine;
  std::array<EngineVoiceState, AudioManager::kNpcEngineSlotCount> npcEngines{};
  SDL_AudioStream *stationAmbientStream = nullptr;
  double stationHumPhaseAcc = 0.0;
  double stationHumDetunePhaseAcc = 0.0;
  double stationHumFifthPhaseAcc = 0.0;
  double stationHumInteriorPhaseAcc = 0.0;
  uint32_t stationHumSampleIdx = 0;
  float stationHumLastIntensity = 0.0f;
  float stationHumLastPan = 0.0f;
  float stationHumLastInterior = 0.0f;
  OnePoleLPF stationHumLpf;
  OnePoleLPF stationHumAirLpf;
  OnePoleLPF stationHumInteriorLpf;
  SDL_AudioStream *wormholeAmbientStream = nullptr;
  double wormholePhaseA = 0.0;
  double wormholePhaseB = 0.0;
  double wormholeHarmPhase = 0.0;
  uint32_t wormholeSampleIdx = 0;
  float wormholeLastIntensity = 0.0f;
  float wormholeLastPan = 0.0f;
  float wormholeLastProximity = 0.0f;
  OnePoleLPF wormholeLpf;
  uint32_t wormholePulseSeq = 0;
  /** Dedicated one-shot bus for HUDAlert tones (clearable without stopAll). */
  SDL_AudioStream *hudAlertStream = nullptr;
  size_t roundRobinIdx = 0;
  /** Per-play gain and pitch of each one-shot channel. */
  std::array<float, kChannelCount> voiceGain = filled(1.0f);
  std::array<float, kChannelCount> voicePitch = filled(1.0f);
  /** Game-driven loop slots, on the ambient volume bus. */
  std::array<SDL_AudioStream *, AudioManager::kCustomLoopCount> loopStreams{};
  std::array<float, AudioManager::kCustomLoopCount> loopGain{};
  int ambientVolume = 100;
  float ambientGain = 1.0f;
  int sfxVolume = 100;
  float sfxGain = 1.0f;
  float timeDilation = 1.0f;
  std::atomic<float> lowPassCutoff{22000.0f};
  float lpfState[2] = {0.0f, 0.0f};
  float reconnectTimer = 0.0f;
  bool initialized = false;
  bool subsystemOwned = false;
  std::vector<int16_t> stereoScratch;

  static std::array<float, kChannelCount> filled(float value) noexcept {
    std::array<float, kChannelCount> values{};
    values.fill(value);
    return values;
  }

  [[nodiscard]] float dilationPitch() const noexcept {
    return std::lerp(0.6f, 1.0f, timeDilation);
  }

  void applyLoopGain(size_t slot) noexcept {
    if (loopStreams[slot]) {
      SDL_SetAudioStreamGain(loopStreams[slot], ambientGain * loopGain[slot]);
    }
  }

  void applyFrequencyRatio() noexcept {
    const float pitch = dilationPitch();
    for (size_t i = 0; i < kChannelCount; ++i) {
      if (streams[i]) {
        SDL_SetAudioStreamFrequencyRatio(streams[i], pitch * voicePitch[i]);
      }
    }
    for (auto *s : loopStreams) {
      if (s) {
        SDL_SetAudioStreamFrequencyRatio(s, pitch);
      }
    }
    if (miningDrillStream) {
      SDL_SetAudioStreamFrequencyRatio(miningDrillStream, pitch);
    }
    if (warpDriveStream) {
      SDL_SetAudioStreamFrequencyRatio(warpDriveStream, pitch);
    }
    if (playerEngine.stream) {
      SDL_SetAudioStreamFrequencyRatio(playerEngine.stream, pitch);
    }
    for (auto &npc : npcEngines) {
      if (npc.stream) {
        SDL_SetAudioStreamFrequencyRatio(npc.stream, pitch);
      }
    }
    if (stationAmbientStream) {
      SDL_SetAudioStreamFrequencyRatio(stationAmbientStream, pitch);
    }
    if (wormholeAmbientStream) {
      SDL_SetAudioStreamFrequencyRatio(wormholeAmbientStream, pitch);
    }
    if (hudAlertStream) {
      SDL_SetAudioStreamFrequencyRatio(hudAlertStream, pitch);
    }
  }

  size_t getAvailableChannel() noexcept {
    for (size_t i = 0; i < kChannelCount; ++i) {
      if (streams[i] && SDL_GetAudioStreamQueued(streams[i]) == 0) {
        return i;
      }
    }
    for (size_t attempt = 0; attempt < kChannelCount; ++attempt) {
      const size_t i = (roundRobinIdx++) % kChannelCount;
      if (streams[i]) {
        SDL_LockAudioStream(streams[i]);
        SDL_ClearAudioStream(streams[i]);
        SDL_UnlockAudioStream(streams[i]);
        return i;
      }
    }
    return 0;
  }

  void applySfxGain() noexcept {
    for (size_t i = 0; i < kChannelCount; ++i) {
      if (streams[i]) {
        SDL_SetAudioStreamGain(streams[i], sfxGain * voiceGain[i]);
      }
    }
    if (miningDrillStream) {
      SDL_SetAudioStreamGain(miningDrillStream, sfxGain);
    }
    if (warpDriveStream) {
      SDL_SetAudioStreamGain(warpDriveStream, sfxGain);
    }
    if (playerEngine.stream) {
      SDL_SetAudioStreamGain(playerEngine.stream, sfxGain);
    }
    for (auto &npc : npcEngines) {
      if (npc.stream) {
        SDL_SetAudioStreamGain(npc.stream, sfxGain);
      }
    }
    if (stationAmbientStream) {
      SDL_SetAudioStreamGain(stationAmbientStream, sfxGain);
    }
    if (wormholeAmbientStream) {
      SDL_SetAudioStreamGain(wormholeAmbientStream, sfxGain);
    }
    if (hudAlertStream) {
      SDL_SetAudioStreamGain(hudAlertStream, sfxGain);
    }
  }

  void destroyStreams() noexcept {
    music.unbind();
    for (auto *&s : streams) {
      if (s) {
        SDL_DestroyAudioStream(s);
        s = nullptr;
      }
    }
    voiceGain.fill(1.0f);
    voicePitch.fill(1.0f);
    for (auto *&s : loopStreams) {
      if (s) {
        SDL_DestroyAudioStream(s);
        s = nullptr;
      }
    }
    if (miningDrillStream) {
      SDL_DestroyAudioStream(miningDrillStream);
      miningDrillStream = nullptr;
    }
    miningDrillPhase = 0;
    if (warpDriveStream) {
      SDL_DestroyAudioStream(warpDriveStream);
      warpDriveStream = nullptr;
    }
    warpDrivePhase = 0;
    if (playerEngine.stream) {
      SDL_DestroyAudioStream(playerEngine.stream);
      playerEngine.stream = nullptr;
    }
    playerEngine.resetState();
    for (auto &npc : npcEngines) {
      if (npc.stream) {
        SDL_DestroyAudioStream(npc.stream);
        npc.stream = nullptr;
      }
      npc.resetState();
    }
    if (stationAmbientStream) {
      SDL_DestroyAudioStream(stationAmbientStream);
      stationAmbientStream = nullptr;
    }
    stationHumPhaseAcc = 0.0;
    stationHumDetunePhaseAcc = 0.0;
    stationHumFifthPhaseAcc = 0.0;
    stationHumInteriorPhaseAcc = 0.0;
    stationHumSampleIdx = 0;
    stationHumLastIntensity = 0.0f;
    stationHumLastPan = 0.0f;
    stationHumLastInterior = 0.0f;
    stationHumLpf.reset();
    stationHumAirLpf.reset();
    stationHumInteriorLpf.reset();
    if (wormholeAmbientStream) {
      SDL_DestroyAudioStream(wormholeAmbientStream);
      wormholeAmbientStream = nullptr;
    }
    wormholePhaseA = 0.0;
    wormholePhaseB = 0.0;
    wormholeHarmPhase = 0.0;
    wormholeSampleIdx = 0;
    wormholeLastIntensity = 0.0f;
    wormholeLastPan = 0.0f;
    wormholeLastProximity = 0.0f;
    wormholeLpf.reset();
    if (hudAlertStream) {
      SDL_DestroyAudioStream(hudAlertStream);
      hudAlertStream = nullptr;
    }
  }

  bool createAndBindStreams(const SDL_AudioSpec &spec) noexcept {
    destroyStreams();
    for (size_t i = 0; i < kChannelCount; ++i) {
      streams[i] = SDL_CreateAudioStream(&spec, &spec);
      if (!streams[i]) {
        LOG_ERROR() << "AudioManager: Failed to create audio stream: "
                    << SDL_GetError();
        destroyStreams();
        return false;
      }
      SDL_SetAudioStreamGain(streams[i], sfxGain);
      if (!SDL_BindAudioStream(deviceId, streams[i])) {
        LOG_ERROR() << "AudioManager: Failed to bind audio stream: "
                    << SDL_GetError();
        destroyStreams();
        return false;
      }
    }
    miningDrillStream = SDL_CreateAudioStream(&spec, &spec);
    if (!miningDrillStream) {
      LOG_ERROR() << "AudioManager: Failed to create mining drill stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    SDL_SetAudioStreamGain(miningDrillStream, sfxGain);
    if (!SDL_BindAudioStream(deviceId, miningDrillStream)) {
      LOG_ERROR() << "AudioManager: Failed to bind mining drill stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    warpDriveStream = SDL_CreateAudioStream(&spec, &spec);
    if (!warpDriveStream) {
      LOG_ERROR() << "AudioManager: Failed to create warp drive stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    SDL_SetAudioStreamGain(warpDriveStream, sfxGain);
    if (!SDL_BindAudioStream(deviceId, warpDriveStream)) {
      LOG_ERROR() << "AudioManager: Failed to bind warp drive stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    hudAlertStream = SDL_CreateAudioStream(&spec, &spec);
    if (!hudAlertStream) {
      LOG_ERROR() << "AudioManager: Failed to create HUD alert stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    SDL_SetAudioStreamGain(hudAlertStream, sfxGain);
    if (!SDL_BindAudioStream(deviceId, hudAlertStream)) {
      LOG_ERROR() << "AudioManager: Failed to bind HUD alert stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    playerEngine.stream = SDL_CreateAudioStream(&spec, &spec);
    if (!playerEngine.stream) {
      LOG_ERROR() << "AudioManager: Failed to create engine hum stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    SDL_SetAudioStreamGain(playerEngine.stream, sfxGain);
    if (!SDL_BindAudioStream(deviceId, playerEngine.stream)) {
      LOG_ERROR() << "AudioManager: Failed to bind engine hum stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    for (auto &npc : npcEngines) {
      npc.stream = SDL_CreateAudioStream(&spec, &spec);
      if (!npc.stream) {
        LOG_ERROR() << "AudioManager: Failed to create NPC engine stream: "
                    << SDL_GetError();
        destroyStreams();
        return false;
      }
      SDL_SetAudioStreamGain(npc.stream, sfxGain);
      if (!SDL_BindAudioStream(deviceId, npc.stream)) {
        LOG_ERROR() << "AudioManager: Failed to bind NPC engine stream: "
                    << SDL_GetError();
        destroyStreams();
        return false;
      }
    }
    stationAmbientStream = SDL_CreateAudioStream(&spec, &spec);
    if (!stationAmbientStream) {
      LOG_ERROR() << "AudioManager: Failed to create station ambient stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    SDL_SetAudioStreamGain(stationAmbientStream, sfxGain);
    if (!SDL_BindAudioStream(deviceId, stationAmbientStream)) {
      LOG_ERROR() << "AudioManager: Failed to bind station ambient stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    wormholeAmbientStream = SDL_CreateAudioStream(&spec, &spec);
    if (!wormholeAmbientStream) {
      LOG_ERROR() << "AudioManager: Failed to create wormhole ambient stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    SDL_SetAudioStreamGain(wormholeAmbientStream, sfxGain);
    if (!SDL_BindAudioStream(deviceId, wormholeAmbientStream)) {
      LOG_ERROR() << "AudioManager: Failed to bind wormhole ambient stream: "
                  << SDL_GetError();
      destroyStreams();
      return false;
    }
    for (size_t i = 0; i < AudioManager::kCustomLoopCount; ++i) {
      loopStreams[i] = SDL_CreateAudioStream(&spec, &spec);
      if (!loopStreams[i]) {
        LOG_ERROR() << "AudioManager: Failed to create loop stream: "
                    << SDL_GetError();
        destroyStreams();
        return false;
      }
      applyLoopGain(i);
      if (!SDL_BindAudioStream(deviceId, loopStreams[i])) {
        LOG_ERROR() << "AudioManager: Failed to bind loop stream: "
                    << SDL_GetError();
        destroyStreams();
        return false;
      }
    }
    applyFrequencyRatio();
    if (!music.bind(deviceId)) {
      LOG_WARN() << "AudioManager: Could not restore music playback: " << SDL_GetError();
    }
    return true;
  }

  void playHudAlertBuffer(const int16_t *monoData, size_t sampleCount) noexcept {
    if (!initialized || !hudAlertStream || !monoData || sampleCount == 0) {
      return;
    }
    float gainL = 0.0f;
    float gainR = 0.0f;
    constantPowerGains(0.0f, gainL, gainR);
    stereoScratch.resize(sampleCount * 2);
    for (size_t i = 0; i < sampleCount; ++i) {
      const float s = static_cast<float>(monoData[i]);
      stereoScratch[i * 2] =
          static_cast<int16_t>(std::clamp(s * gainL, -32768.0f, 32767.0f));
      stereoScratch[i * 2 + 1] =
          static_cast<int16_t>(std::clamp(s * gainR, -32768.0f, 32767.0f));
    }
    SDL_LockAudioStream(hudAlertStream);
    SDL_ClearAudioStream(hudAlertStream);
    SDL_PutAudioStreamData(hudAlertStream, stereoScratch.data(),
                           static_cast<int>(stereoScratch.size() * sizeof(int16_t)));
    SDL_UnlockAudioStream(hudAlertStream);
  }

  [[nodiscard]] bool isDeviceLost() const noexcept {
    if (!initialized) {
      return false;
    }
    if (deviceId == 0) {
      return true;
    }
    if (streams[0] && SDL_GetAudioStreamDevice(streams[0]) == 0) {
      return true;
    }
    return false;
  }

  bool reopenDevice() noexcept {
    postmixInstalled = false;
    if (deviceId != 0) {
      SDL_CloseAudioDevice(deviceId);
      deviceId = 0;
    }

    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, bufferHint,
                            SDL_HINT_OVERRIDE);
    const SDL_AudioSpec spec = makeDeviceSpec();
    deviceId = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
    if (!deviceId) {
      LOG_WARN() << "AudioManager: Failed to reopen playback device: "
                 << SDL_GetError();
      initialized = false;
      return false;
    }

    if (!createAndBindStreams(spec)) {
      SDL_CloseAudioDevice(deviceId);
      deviceId = 0;
      initialized = false;
      return false;
    }

    postmixInstalled = SDL_SetAudioPostmixCallback(deviceId, Impl::postmixCallback, this);
    SDL_ResumeAudioDevice(deviceId);
    initialized = true;

    int deviceSampleFrames = 0;
    SDL_AudioSpec obtainedSpec{};
    if (SDL_GetAudioDeviceFormat(deviceId, &obtainedSpec, &deviceSampleFrames)) {
      LOG_INFO() << "AudioManager: Playback device restored (ID=" << deviceId
                 << ", " << obtainedSpec.freq << " Hz, buffer="
                 << deviceSampleFrames << " frames).";
    } else {
      LOG_INFO() << "AudioManager: Playback device restored (ID=" << deviceId
                 << ").";
    }
    return true;
  }

  static void SDLCALL postmixCallback(void *userdata, const SDL_AudioSpec *spec,
                                      float *buffer, int buflen) noexcept {
    auto *impl = static_cast<AudioManager::Impl *>(userdata);
    if (!impl || !buffer) return;
    const int sampleCount = buflen / static_cast<int>(sizeof(float));
    if (spec && impl->realtimeInCallback.load()) {
      impl->realtimeReading.store(true);
      if (auto *live = impl->realtimeInCallback.load()) {
        live->mix(buffer, sampleCount, spec->channels, spec->freq,
                  impl->realtimeVolume.load(std::memory_order_relaxed) / 100.0f);
      }
      impl->realtimeReading.store(false);
    }
    if (spec) {
      if (auto *keys = impl->liveInCallback.load(std::memory_order_acquire)) {
        keys->mix(buffer, sampleCount, spec->channels, spec->freq,
                  impl->realtimeVolume.load(std::memory_order_relaxed) / 100.0f);
      }
    }
    const float cutoff = impl->lowPassCutoff.load(std::memory_order_relaxed);
    if (cutoff >= 18000.0f) return;
    const int channels = (spec && spec->channels > 0) ? spec->channels : 2;
    const float sampleRate = (spec && spec->freq > 0)
                                 ? static_cast<float>(spec->freq)
                                 : static_cast<float>(kSampleRate);
    const float dt = 1.0f / sampleRate;
    const float rc = 1.0f / (static_cast<float>(kTwoPi) * std::max(20.0f, cutoff));
    const float alpha = std::clamp(dt / (rc + dt), 0.001f, 1.0f);

    for (int i = 0; i < sampleCount; ++i) {
      int ch = (channels > 1) ? (i % channels) : 0;
      if (ch >= 2) ch = 1;
      impl->lpfState[ch] += alpha * (buffer[i] - impl->lpfState[ch]);
      buffer[i] = impl->lpfState[ch];
    }
  }
};

AudioManager::AudioManager() : m_impl(std::make_unique<Impl>()) {}

AudioManager::~AudioManager() { shutdown(); }

bool AudioManager::initialize() { return initializeWithBufferFrames(2048); }

bool AudioManager::initializeWithBufferFrames(int frames) {
  if (frames != 256 && frames != 512 && frames != 1024 && frames != 2048) return false;
  if (m_impl->initialized) {
    return true;
  }

  // Ignore SDL's internal duplicate-audio-device assert popup (dual audio init).
  SDL_SetAssertionHandler(
      [](const SDL_AssertData *data, void *userdata) -> SDL_AssertState {
        if (data && data->function &&
            std::string_view(data->function) == "SDL_AddAudioDevice") {
          return SDL_ASSERTION_IGNORE;
        }
        return SDL_GetDefaultAssertionHandler()(data, userdata);
      },
      nullptr);

  if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
    LOG_WARN() << "AudioManager: SDL_InitSubSystem(SDL_INIT_AUDIO) failed: "
               << SDL_GetError();
    return false;
  }
  m_impl->subsystemOwned = true;

  m_impl->bufferHint = frames == 256 ? "256" : frames == 512 ? "512" : frames == 1024 ? "1024" : "2048";
  SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, m_impl->bufferHint,
                          SDL_HINT_OVERRIDE);

  const SDL_AudioSpec spec = makeDeviceSpec();
  m_impl->deviceId =
      SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
  if (!m_impl->deviceId) {
    LOG_WARN() << "AudioManager: No playback device (" << SDL_GetError()
               << ") — SFX disabled.";
    return false;
  }

  if (!m_impl->createAndBindStreams(spec)) {
    SDL_CloseAudioDevice(m_impl->deviceId);
    m_impl->deviceId = 0;
    return false;
  }

  m_impl->postmixInstalled = SDL_SetAudioPostmixCallback(m_impl->deviceId, Impl::postmixCallback, m_impl.get());
  SDL_ResumeAudioDevice(m_impl->deviceId);
  m_impl->initialized = true;

  int deviceSampleFrames = 0;
  SDL_AudioSpec obtainedSpec{};
  if (SDL_GetAudioDeviceFormat(m_impl->deviceId, &obtainedSpec, &deviceSampleFrames)) {
    LOG_INFO() << "AudioManager initialized (S16LE stereo @ " << obtainedSpec.freq
               << " Hz, " << Impl::kChannelCount << " channels, buffer="
               << deviceSampleFrames << " frames).";
  } else {
    LOG_INFO() << "AudioManager initialized (S16LE stereo @ " << kSampleRate
               << " Hz, " << Impl::kChannelCount << " channels).";
  }
  return true;
}

void AudioManager::shutdown() noexcept {
  if (!m_impl) {
    return;
  }

  stopAll();
  stopMusic();
  m_impl->destroyStreams();

  if (m_impl->deviceId != 0) {
    SDL_SetAudioPostmixCallback(m_impl->deviceId, nullptr, nullptr);
    m_impl->liveInCallback.store(nullptr);
    m_impl->liveInstrument.reset();
    SDL_CloseAudioDevice(m_impl->deviceId);
    m_impl->deviceId = 0;
  }

  if (m_impl->subsystemOwned) {
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    m_impl->subsystemOwned = false;
  }

  m_impl->initialized = false;
}

bool AudioManager::isInitialized() const noexcept {
  return m_impl && m_impl->initialized;
}

float AudioManager::worldToPan(float worldX, float arenaMinX,
                               float arenaMaxX) noexcept {
  const float span = arenaMaxX - arenaMinX;
  if (span <= 1e-6f) {
    return 0.0f;
  }
  const float t = (worldX - arenaMinX) / span;
  return std::clamp(t * 2.0f - 1.0f, -1.0f, 1.0f);
}

void AudioManager::setSfxVolume(int volume) noexcept {
  m_impl->sfxVolume = std::clamp(volume, 0, 100);
  m_impl->sfxGain = static_cast<float>(m_impl->sfxVolume) / 100.0f;
  m_impl->applySfxGain();
}

int AudioManager::getSfxVolume() const noexcept { return m_impl->sfxVolume; }

void AudioManager::stopAll() noexcept {
  if (m_impl->liveInstrument) m_impl->liveInstrument->player.allNotesOff();
  if (!m_impl) {
    return;
  }
  if (m_impl->miningDrillStream) {
    SDL_LockAudioStream(m_impl->miningDrillStream);
    SDL_ClearAudioStream(m_impl->miningDrillStream);
    SDL_UnlockAudioStream(m_impl->miningDrillStream);
  }
  m_impl->miningDrillPhase = 0;
  if (m_impl->warpDriveStream) {
    SDL_LockAudioStream(m_impl->warpDriveStream);
    SDL_ClearAudioStream(m_impl->warpDriveStream);
    SDL_UnlockAudioStream(m_impl->warpDriveStream);
  }
  if (m_impl->hudAlertStream) {
    SDL_LockAudioStream(m_impl->hudAlertStream);
    SDL_ClearAudioStream(m_impl->hudAlertStream);
    SDL_UnlockAudioStream(m_impl->hudAlertStream);
  }
  m_impl->warpDrivePhase = 0;
  if (m_impl->playerEngine.stream) {
    SDL_LockAudioStream(m_impl->playerEngine.stream);
    SDL_ClearAudioStream(m_impl->playerEngine.stream);
    SDL_UnlockAudioStream(m_impl->playerEngine.stream);
  }
  m_impl->playerEngine.resetState();
  for (auto &npc : m_impl->npcEngines) {
    if (npc.stream) {
      SDL_LockAudioStream(npc.stream);
      SDL_ClearAudioStream(npc.stream);
      SDL_UnlockAudioStream(npc.stream);
    }
    npc.resetState();
  }
  if (m_impl->stationAmbientStream) {
    SDL_LockAudioStream(m_impl->stationAmbientStream);
    SDL_ClearAudioStream(m_impl->stationAmbientStream);
    SDL_UnlockAudioStream(m_impl->stationAmbientStream);
  }
  m_impl->stationHumPhaseAcc = 0.0;
  m_impl->stationHumDetunePhaseAcc = 0.0;
  m_impl->stationHumFifthPhaseAcc = 0.0;
  m_impl->stationHumInteriorPhaseAcc = 0.0;
  m_impl->stationHumSampleIdx = 0;
  m_impl->stationHumLastIntensity = 0.0f;
  m_impl->stationHumLastPan = 0.0f;
  m_impl->stationHumLastInterior = 0.0f;
  m_impl->stationHumLpf.reset();
  m_impl->stationHumAirLpf.reset();
  m_impl->stationHumInteriorLpf.reset();
  if (m_impl->wormholeAmbientStream) {
    SDL_LockAudioStream(m_impl->wormholeAmbientStream);
    SDL_ClearAudioStream(m_impl->wormholeAmbientStream);
    SDL_UnlockAudioStream(m_impl->wormholeAmbientStream);
  }
  m_impl->wormholePhaseA = 0.0;
  m_impl->wormholePhaseB = 0.0;
  m_impl->wormholeHarmPhase = 0.0;
  m_impl->wormholeSampleIdx = 0;
  m_impl->wormholeLastIntensity = 0.0f;
  m_impl->wormholeLastPan = 0.0f;
  m_impl->wormholeLastProximity = 0.0f;
  m_impl->wormholeLpf.reset();
  stopAllLoops();
  for (auto *s : m_impl->streams) {
    if (s) {
      SDL_LockAudioStream(s);
      SDL_ClearAudioStream(s);
      SDL_UnlockAudioStream(s);
    }
  }
}

void AudioManager::playBuffer(const int16_t *monoData, size_t sampleCount,
                              float pan, bool clearStreams) noexcept {
  playBuffer(monoData, sampleCount, pan, 1.0f, 1.0f, clearStreams);
}

void AudioManager::playBuffer(const int16_t *monoData, size_t sampleCount,
                              float pan, float gain, float pitchRatio,
                              bool clearStreams) noexcept {
  if (!m_impl->initialized || !monoData || sampleCount == 0) {
    return;
  }

  if (clearStreams) {
    stopAll();
  }

  const size_t channel = m_impl->getAvailableChannel();
  SDL_AudioStream *stream = m_impl->streams[channel];
  if (!stream) {
    return;
  }

  // Channels are reused, so both are set on every play.
  m_impl->voiceGain[channel] = sanitizeGain(gain);
  m_impl->voicePitch[channel] =
      std::isfinite(pitchRatio) ? std::clamp(pitchRatio, 0.25f, 4.0f) : 1.0f;
  SDL_SetAudioStreamGain(stream, m_impl->sfxGain * m_impl->voiceGain[channel]);
  SDL_SetAudioStreamFrequencyRatio(
      stream, m_impl->dilationPitch() * m_impl->voicePitch[channel]);

  auto &stereo = m_impl->stereoScratch;
  panToStereo(monoData, sampleCount, pan, stereo);

  SDL_LockAudioStream(stream);
  SDL_PutAudioStreamData(stream, stereo.data(),
                         static_cast<int>(stereo.size() * sizeof(int16_t)));
  SDL_UnlockAudioStream(stream);
}

bool AudioManager::queueLoopSegment(size_t slot, const int16_t *monoData,
                                    size_t sampleCount, float gain,
                                    float pan) noexcept {
  if (!m_impl->initialized || slot >= kCustomLoopCount || !monoData ||
      sampleCount == 0 || !m_impl->loopStreams[slot]) {
    return false;
  }

  setLoopGain(slot, gain);

  // Accept while at most half a segment is waiting, but never less than two
  // device buffers, so that short segments do not leave gaps.
  constexpr size_t kMinQueuedFrames = 4096;
  const size_t targetBytes =
      std::max(sampleCount / 2, kMinQueuedFrames) * sizeof(int16_t) * 2;
  if (getLoopQueuedBytes(slot) > targetBytes) {
    return false;
  }

  SDL_AudioStream *stream = m_impl->loopStreams[slot];
  auto &stereo = m_impl->stereoScratch;
  panToStereo(monoData, sampleCount, pan, stereo);

  SDL_LockAudioStream(stream);
  const bool queued = SDL_PutAudioStreamData(
      stream, stereo.data(),
      static_cast<int>(stereo.size() * sizeof(int16_t)));
  SDL_UnlockAudioStream(stream);
  return queued;
}

size_t AudioManager::getLoopQueuedBytes(size_t slot) const noexcept {
  if (slot >= kCustomLoopCount || !m_impl->loopStreams[slot]) {
    return 0;
  }
  return static_cast<size_t>(
      std::max(0, SDL_GetAudioStreamQueued(m_impl->loopStreams[slot])));
}

void AudioManager::setLoopGain(size_t slot, float gain) noexcept {
  if (slot >= kCustomLoopCount) {
    return;
  }
  m_impl->loopGain[slot] = sanitizeGain(gain);
  m_impl->applyLoopGain(slot);
}

void AudioManager::stopLoop(size_t slot) noexcept {
  if (slot >= kCustomLoopCount || !m_impl->loopStreams[slot]) {
    return;
  }
  SDL_LockAudioStream(m_impl->loopStreams[slot]);
  SDL_ClearAudioStream(m_impl->loopStreams[slot]);
  SDL_UnlockAudioStream(m_impl->loopStreams[slot]);
}

void AudioManager::stopAllLoops() noexcept {
  for (size_t i = 0; i < kCustomLoopCount; ++i) {
    stopLoop(i);
  }
}

bool AudioManager::playMusicLoop(std::vector<int16_t> stereo) noexcept {
  return playMusicBuffer(std::move(stereo), true);
}

bool AudioManager::playMusicBuffer(std::vector<int16_t> stereo, bool loop) noexcept {
  if (!m_impl->initialized || stereo.empty() || stereo.size() % 2 != 0) return false;
  m_impl->suspendRealtimeMusic();
  if (!m_impl->music.play(m_impl->deviceId, std::move(stereo), loop)) {
    m_impl->realtimeInCallback.store(m_impl->realtimeMusic.get());
    return false;
  }
  m_impl->realtimeMusic.reset();
  return true;
}

std::uint32_t AudioManager::getMusicBufferFrame() const noexcept {
  return m_impl->music.frame();
}

bool AudioManager::playRealtimeMusic(MusicSequence score, RealtimeMusicOptions options) {
  if (!m_impl->initialized || !m_impl->postmixInstalled) return false;
  auto prepared = std::make_unique<detail::RealtimeMusicOutput>(std::move(score), std::move(options));
  m_impl->stopRealtimeMusic();
  m_impl->music.stop();
  m_impl->realtimeMusic = std::move(prepared);
  m_impl->realtimeInCallback.store(m_impl->realtimeMusic.get());
  return true;
}

bool AudioManager::setRealtimeMusicInstrument(std::size_t index, MusicInstrument instrument) {
  const auto &live = m_impl->realtimeMusic;
  return live && live->player.setInstrument(index, std::move(instrument));
}

bool AudioManager::setRealtimeMusicScore(MusicSequence score, RealtimeScoreSettings settings) {
  const auto &live = m_impl->realtimeMusic;
  return live && live->player.setScore(std::move(score), std::move(settings));
}

bool AudioManager::setRealtimeMusicLoop(bool loop) noexcept {
  const auto &live = m_impl->realtimeMusic;
  if (live) live->player.setLoop(loop);
  return live != nullptr;
}

double AudioManager::getRealtimeMusicBeat() const noexcept {
  const auto &live = m_impl->realtimeMusic;
  return live ? live->player.beat() : 0;
}

bool AudioManager::realtimeMusicEnded() const noexcept {
  const auto &live = m_impl->realtimeMusic;
  return live && live->player.ended();
}

std::uint32_t AudioManager::getRealtimeMusicFrame() const noexcept {
  const auto &live = m_impl->realtimeMusic;
  return live ? live->player.frame() : 0;
}

bool AudioManager::setRealtimeMusicTrackMix(std::size_t track, MusicTrackMix mix,
                                            std::uint32_t rampFrames) noexcept {
  const auto &live = m_impl->realtimeMusic;
  return live && live->player.setTrackMix(track, mix, rampFrames);
}

bool AudioManager::setRealtimeMusicTrackBaseMix(std::size_t track, MusicTrackMix mix,
                                                std::uint32_t rampFrames) noexcept {
  const auto &live = m_impl->realtimeMusic;
  return live && live->player.setTrackBaseMix(track, mix, rampFrames);
}

bool AudioManager::setRealtimeMusicTrackDelay(std::size_t track, synth::DelaySettings settings) noexcept {
  const auto &live = m_impl->realtimeMusic;
  return live && live->player.setTrackDelay(track, settings);
}

bool AudioManager::setRealtimeMusicReverb(synth::ReverbSettings settings) noexcept {
  const auto &live = m_impl->realtimeMusic;
  return live && live->player.setReverb(settings);
}

bool AudioManager::setRealtimeMusicTrackSyncedDelay(std::size_t track, synth::DelaySettings settings,
                                                    double beats) noexcept {
  const auto &live = m_impl->realtimeMusic;
  return live && live->player.setTrackSyncedDelay(track, settings, beats);
}

bool AudioManager::crossfadeRealtimeMusic(std::size_t outgoing, std::size_t incoming,
                                         float incomingGain, std::uint32_t rampFrames) noexcept {
  const auto &live = m_impl->realtimeMusic;
  return live && live->player.crossfade(outgoing, incoming, incomingGain, rampFrames);
}

RealtimeMusicStats AudioManager::realtimeMusicStats() const noexcept {
  const auto &live = m_impl->realtimeMusic;
  if (!live) return {};
  auto stats = live->player.stats();
  stats.callbackOverruns = live->overruns.load(std::memory_order_relaxed);
  return stats;
}

std::uint32_t AudioManager::startLiveNote(const MusicInstrument &instrument, int pitch, float velocity) {
  if (!m_impl->initialized || !m_impl->postmixInstalled) return 0;
  if (!m_impl->liveInstrument) {
    m_impl->liveInstrument = std::make_unique<detail::LiveInstrumentOutput>();
    m_impl->liveInCallback.store(m_impl->liveInstrument.get(), std::memory_order_release);
  }
  return m_impl->liveInstrument->player.noteOn(instrument, pitch, velocity);
}

bool AudioManager::setLiveNoteInstrument(std::uint32_t id, const MusicInstrument &instrument) {
  return m_impl->liveInstrument && m_impl->liveInstrument->player.setInstrument(id, instrument);
}

void AudioManager::stopLiveNote(std::uint32_t id) noexcept {
  if (m_impl->liveInstrument) m_impl->liveInstrument->player.noteOff(id);
}

void AudioManager::stopMusic() noexcept {
  m_impl->stopRealtimeMusic();
  m_impl->music.stop();
}

void AudioManager::setMusicVolume(int volume) noexcept {
  m_impl->music.setVolume(volume);
  m_impl->realtimeVolume.store(m_impl->music.volume(), std::memory_order_relaxed);
}

int AudioManager::getMusicVolume() const noexcept { return m_impl->music.volume(); }

void AudioManager::setAmbientVolume(int volume) noexcept {
  m_impl->ambientVolume = std::clamp(volume, 0, 100);
  m_impl->ambientGain = static_cast<float>(m_impl->ambientVolume) / 100.0f;
  for (size_t i = 0; i < kCustomLoopCount; ++i) {
    m_impl->applyLoopGain(i);
  }
}

int AudioManager::getAmbientVolume() const noexcept {
  return m_impl->ambientVolume;
}

void AudioManager::playLaser(LaserType type, float pan) noexcept {
  if (!m_impl->initialized) {
    return;
  }

  constexpr float kMaxDuration = 0.18f;
  constexpr int kMaxSamples = static_cast<int>(kSampleRate * kMaxDuration);
  std::array<int16_t, kMaxSamples> buffer{};

  int actualSamples = 0;
  double phase1 = 0.0;
  double phase2 = 0.0;
  synth::LfsrNoise noise(0x5678);
  OnePoleLPF lpf;

  switch (type) {
  case LaserType::PulseLaser: {
    constexpr float dur = 0.075f;
    actualSamples = static_cast<int>(kSampleRate * dur);
    for (int i = 0; i < actualSamples; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
      float p = t / dur;
      float freq = 1800.0f * std::pow(140.0f / 1800.0f, p);
      phase1 += kTwoPi * freq / kSampleRate;
      if (phase1 > kTwoPi)
        phase1 -= kTwoPi;

      float wave =
          0.85f * synth::pulse(phase1, 0.25f) + 0.15f * synth::saw(phase1 * 2.0);
      float env = (t < 0.003f) ? (t / 0.003f) : std::exp(-(t - 0.003f) / 0.025f);
      buffer[i] =
          static_cast<int16_t>(std::clamp(wave * env, -1.0f, 1.0f) * 26000.0f);
    }
    break;
  }
  case LaserType::TwinBlaster: {
    constexpr float dur = 0.085f;
    actualSamples = static_cast<int>(kSampleRate * dur);
    for (int i = 0; i < actualSamples; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
      float p = t / dur;
      float freq1 = 1600.0f * std::pow(160.0f / 1600.0f, p);
      float freq2 = freq1 * 1.045f;
      phase1 += kTwoPi * freq1 / kSampleRate;
      phase2 += kTwoPi * freq2 / kSampleRate;
      if (phase1 > kTwoPi)
        phase1 -= kTwoPi;
      if (phase2 > kTwoPi)
        phase2 -= kTwoPi;

      float wave = 0.50f * synth::pulse(phase1, 0.35f) +
                   0.50f * synth::pulse(phase2, 0.35f);
      float env = (t < 0.002f) ? (t / 0.002f) : std::exp(-(t - 0.002f) / 0.030f);
      buffer[i] =
          static_cast<int16_t>(std::clamp(wave * env, -1.0f, 1.0f) * 27000.0f);
    }
    break;
  }
  case LaserType::ScatterCannon: {
    constexpr float dur = 0.095f;
    actualSamples = static_cast<int>(kSampleRate * dur);
    for (int i = 0; i < actualSamples; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
      float p = t / dur;
      float freq = 1250.0f * std::pow(90.0f / 1250.0f, p);
      phase1 += kTwoPi * freq / kSampleRate;
      if (phase1 > kTwoPi)
        phase1 -= kTwoPi;

      float saw = synth::saw(phase1);
      float n = lpf.process(noise.next(), 2400.0f * (1.0f - p * 0.7f));
      float wave = 0.60f * saw + 0.40f * n;
      float env = (t < 0.002f) ? (t / 0.002f) : std::exp(-(t - 0.002f) / 0.028f);
      buffer[i] =
          static_cast<int16_t>(std::clamp(wave * env, -1.0f, 1.0f) * 28000.0f);
    }
    break;
  }
  case LaserType::HeavyPlasma: {
    constexpr float dur = 0.135f;
    actualSamples = static_cast<int>(kSampleRate * dur);
    for (int i = 0; i < actualSamples; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
      float p = t / dur;
      float mod = 1.0f + 0.08f * std::sin(kTwoPi * 45.0 * t);
      float freq = 850.0f * std::pow(50.0f / 850.0f, p) * mod;
      phase1 += kTwoPi * freq / kSampleRate;
      phase2 += kTwoPi * (freq * 0.5f) / kSampleRate;
      if (phase1 > kTwoPi)
        phase1 -= kTwoPi;
      if (phase2 > kTwoPi)
        phase2 -= kTwoPi;

      float wave = 0.55f * synth::saw(phase1) + 0.35f * synth::triangle(phase2) +
                   0.10f * noise.next();
      float env = (t < 0.004f) ? (t / 0.004f) : std::exp(-(t - 0.004f) / 0.045f);
      buffer[i] =
          static_cast<int16_t>(std::clamp(wave * env, -1.0f, 1.0f) * 28000.0f);
    }
    break;
  }
  case LaserType::EmpShockwave: {
    constexpr float dur = 0.150f;
    actualSamples = static_cast<int>(kSampleRate * dur);
    for (int i = 0; i < actualSamples; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
      float p = t / dur;
      float am = 0.8f + 0.2f * std::sin(kTwoPi * 75.0 * t);
      float freq = 880.0f * std::pow(70.0f / 880.0f, p);
      phase1 += kTwoPi * freq / kSampleRate;
      phase2 += kTwoPi * (freq * 1.5f) / kSampleRate;
      if (phase1 > kTwoPi)
        phase1 -= kTwoPi;
      if (phase2 > kTwoPi)
        phase2 -= kTwoPi;

      float wave = 0.60f * synth::pulse(phase1, 0.20f) +
                   0.25f * synth::saw(phase2) + 0.15f * noise.next();
      float filtered = lpf.process(wave * am, 3500.0f * (1.0f - p * 0.6f));
      float env = (t < 0.005f) ? (t / 0.005f) : (1.0f - p * 0.85f);
      buffer[i] = static_cast<int16_t>(
          std::clamp(filtered * env, -1.0f, 1.0f) * 27000.0f);
    }
    break;
  }
  case LaserType::NovaBurst: {
    constexpr float dur = 0.160f;
    actualSamples = static_cast<int>(kSampleRate * dur);
    for (int i = 0; i < actualSamples; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
      float p = t / dur;
      float freq = 380.0f * std::pow(32.0f / 380.0f, p);
      phase1 += kTwoPi * freq / kSampleRate;
      if (phase1 > kTwoPi)
        phase1 -= kTwoPi;

      float wave = 0.50f * synth::saw(phase1) + 0.50f * noise.next();
      float filtered = lpf.process(wave, 1200.0f * (1.0f - p * 0.8f) + 80.0f);
      float env = (t < 0.003f) ? (t / 0.003f) : std::exp(-(t - 0.003f) / 0.055f);
      buffer[i] = static_cast<int16_t>(
          std::clamp(filtered * env, -1.0f, 1.0f) * 29000.0f);
    }
    break;
  }
  case LaserType::PerimeterField: {
    constexpr float dur = 0.140f;
    actualSamples = static_cast<int>(kSampleRate * dur);
    for (int i = 0; i < actualSamples; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
      float p = t / dur;
      float lfo = 1.0f + 0.15f * std::sin(kTwoPi * 32.0 * t);
      float freq1 = 440.0f * lfo;
      float freq2 = 880.0f * lfo;
      phase1 += kTwoPi * freq1 / kSampleRate;
      phase2 += kTwoPi * freq2 / kSampleRate;
      if (phase1 > kTwoPi)
        phase1 -= kTwoPi;
      if (phase2 > kTwoPi)
        phase2 -= kTwoPi;

      float wave = 0.40f * synth::saw(phase1) +
                   0.40f * synth::pulse(phase2, 0.40f) + 0.20f * noise.next();
      float filtered = lpf.process(wave, 2400.0f);
      float env = (t < 0.006f) ? (t / 0.006f) : (1.0f - p * 0.7f);
      buffer[i] = static_cast<int16_t>(
          std::clamp(filtered * env, -1.0f, 1.0f) * 26000.0f);
    }
    break;
  }
  case LaserType::RicochetLaser: {
    constexpr float dur = 0.070f;
    actualSamples = static_cast<int>(kSampleRate * dur);
    for (int i = 0; i < actualSamples; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
      float p = t / dur;
      float freq = 1400.0f * std::pow(350.0f / 1400.0f, p);
      phase1 += kTwoPi * freq / kSampleRate;
      if (phase1 > kTwoPi)
        phase1 -= kTwoPi;

      float wave =
          0.70f * synth::pulse(phase1, 0.25f) + 0.30f * synth::triangle(phase1);
      float env = (t < 0.002f) ? (t / 0.002f) : (1.0f - p);
      buffer[i] =
          static_cast<int16_t>(std::clamp(wave * env, -1.0f, 1.0f) * 28000.0f);
    }
    break;
  }
  case LaserType::SeekerMissile: {
    constexpr float dur = 0.130f;
    actualSamples = static_cast<int>(kSampleRate * dur);
    for (int i = 0; i < actualSamples; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
      float p = t / dur;
      float freq = 220.0f + 180.0f * p;
      phase1 += kTwoPi * freq / kSampleRate;
      if (phase1 > kTwoPi)
        phase1 -= kTwoPi;

      float wave = 0.45f * synth::saw(phase1) + 0.55f * noise.next();
      float filtered = lpf.process(wave, 1800.0f * (1.0f - p * 0.4f));
      float env = (t < 0.015f) ? (t / 0.015f) : (1.0f - p * 0.8f);
      buffer[i] = static_cast<int16_t>(
          std::clamp(filtered * env, -1.0f, 1.0f) * 27000.0f);
    }
    break;
  }
  case LaserType::HeavyBeam: {
    constexpr float dur = 0.080f;
    actualSamples = static_cast<int>(kSampleRate * dur);
    for (int i = 0; i < actualSamples; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
      float p = t / dur;
      float freq = 160.0f + 20.0f * std::sin(kTwoPi * 45.0 * t);
      phase1 += kTwoPi * freq / kSampleRate;
      if (phase1 > kTwoPi)
        phase1 -= kTwoPi;

      float wave = 0.60f * synth::saw(phase1) +
                   0.20f * synth::pulse(phase1, 0.15f) + 0.20f * noise.next();
      float filtered = lpf.process(wave, 1600.0f);
      float env = (t < 0.005f) ? (t / 0.005f) : (1.0f - p * 0.4f);
      buffer[i] = static_cast<int16_t>(
          std::clamp(filtered * env, -1.0f, 1.0f) * 26000.0f);
    }
    break;
  }
  case LaserType::RefractorBeam: {
    constexpr float dur = 0.075f;
    actualSamples = static_cast<int>(kSampleRate * dur);
    for (int i = 0; i < actualSamples; ++i) {
      float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
      float p = t / dur;
      float freq1 = 980.0f + 50.0f * std::sin(kTwoPi * 60.0 * t);
      float freq2 = 1960.0f;
      phase1 += kTwoPi * freq1 / kSampleRate;
      phase2 += kTwoPi * freq2 / kSampleRate;
      if (phase1 > kTwoPi)
        phase1 -= kTwoPi;
      if (phase2 > kTwoPi)
        phase2 -= kTwoPi;

      float wave = 0.50f * synth::triangle(phase1) +
                   0.30f * synth::pulse(phase2, 0.30f) + 0.20f * noise.next();
      float filtered = lpf.process(wave, 3600.0f);
      float env = (t < 0.004f) ? (t / 0.004f) : (1.0f - p * 0.5f);
      buffer[i] = static_cast<int16_t>(
          std::clamp(filtered * env, -1.0f, 1.0f) * 27000.0f);
    }
    break;
  }
  }

  playBuffer(buffer.data(), static_cast<size_t>(actualSamples), pan);
}

void AudioManager::playExplosion(float scale, float pan) noexcept {
  if (!m_impl->initialized) {
    return;
  }

  const float s = std::clamp(scale, 0.5f, 2.0f);
  const float dur = std::clamp(0.22f * s, 0.15f, 0.55f);
  const int actualSamples = static_cast<int>(kSampleRate * dur);
  std::vector<int16_t> buffer(static_cast<size_t>(actualSamples));

  synth::LfsrNoise noise(0x9A4F);
  OnePoleLPF lpf;
  double subPhase = 0.0;

  const float startCutoff = 3600.0f / std::sqrt(s);
  const float endCutoff = 55.0f;
  const float startSubFreq = 120.0f / s;
  const float endSubFreq = 28.0f;

  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float p = t / dur;

    float cutoff = startCutoff * std::pow(endCutoff / startCutoff, p);
    float n = lpf.process(noise.next(), cutoff);

    float subFreq = startSubFreq * std::pow(endSubFreq / startSubFreq, p);
    subPhase += kTwoPi * subFreq / kSampleRate;
    if (subPhase > kTwoPi)
      subPhase -= kTwoPi;
    float sub = synth::sine(subPhase);

    float wave = 0.70f * n + 0.30f * sub;
    float pop = (t < 0.008f) ? (1.5f * noise.next()) : 0.0f;
    float env =
        (t < 0.003f) ? (t / 0.003f) : std::exp(-(t - 0.003f) / (0.07f * s));

    buffer[static_cast<size_t>(i)] = static_cast<int16_t>(
        std::clamp((wave + pop * 0.4f) * env, -1.0f, 1.0f) * 28000.0f);
  }

  playBuffer(buffer.data(), buffer.size(), pan);
}

void AudioManager::playCollision(float intensity, float pan) noexcept {
  if (!m_impl->initialized) {
    return;
  }

  const float mag = std::clamp(intensity, 0.1f, 1.5f);
  constexpr float dur = 0.085f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};

  synth::LfsrNoise noise(0x3B1D);
  OnePoleLPF lpf;
  double phase = 0.0;

  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float p = t / dur;

    float freq = 150.0f * std::pow(35.0f / 150.0f, p);
    phase += kTwoPi * freq / kSampleRate;
    if (phase > kTwoPi)
      phase -= kTwoPi;

    float metallic = (t < 0.010f) ? lpf.process(noise.next(), 900.0f) : 0.0f;
    float thud = synth::triangle(phase);
    float wave = 0.75f * thud + 0.25f * metallic;
    float env = (t < 0.002f) ? (t / 0.002f) : std::exp(-(t - 0.002f) / 0.022f);

    buffer[static_cast<size_t>(i)] = static_cast<int16_t>(
        std::clamp(wave * env * std::min(1.0f, mag), -1.0f, 1.0f) * 27000.0f);
  }

  playBuffer(buffer.data(), actualSamples, pan);
}

void AudioManager::playMetalSnap(float pan) noexcept {
  if (!m_impl->initialized) {
    return;
  }

  constexpr float dur = 0.14f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};

  synth::LfsrNoise noise(0xC31A);
  OnePoleLPF lpf;
  double phase = 0.0;
  double ringPhase = 0.0;

  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float p = t / dur;

    // Fast descending metallic chirp + brief ring.
    float freq = 4200.0f * std::pow(280.0f / 4200.0f, p);
    phase += kTwoPi * freq / kSampleRate;
    if (phase > kTwoPi)
      phase -= kTwoPi;

    float ringFreq = 1850.0f * std::pow(420.0f / 1850.0f, p);
    ringPhase += kTwoPi * ringFreq / kSampleRate;
    if (ringPhase > kTwoPi)
      ringPhase -= kTwoPi;

    float snap = synth::saw(phase);
    float ring = synth::triangle(ringPhase);
    float grit = lpf.process(noise.next(), 5200.0f * (1.0f - p * 0.7f));
    float click = (t < 0.006f) ? (1.2f * noise.next()) : 0.0f;
    float wave = 0.42f * snap + 0.28f * ring + 0.22f * grit + 0.18f * click;
    float env =
        (t < 0.0015f) ? (t / 0.0015f) : std::exp(-(t - 0.0015f) / 0.032f);

    buffer[static_cast<size_t>(i)] =
        static_cast<int16_t>(std::clamp(wave * env, -1.0f, 1.0f) * 28500.0f);
  }

  playBuffer(buffer.data(), actualSamples, pan);
}

void AudioManager::playPop(float pitch, float pan) noexcept {
  if (!m_impl->initialized) {
    return;
  }

  const float pScale = std::clamp(pitch, 0.5f, 2.5f);
  constexpr float dur = 0.055f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};
  double phase = 0.0;
  synth::LfsrNoise noise(0x51A7);

  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float p = t / dur;
    float freqHi = 1800.0f * pScale;
    float freqLo = 420.0f * pScale;
    float freq = freqHi * std::pow(freqLo / freqHi, p);
    phase += kTwoPi * freq / kSampleRate;
    if (phase > kTwoPi)
      phase -= kTwoPi;

    float tone = synth::sine(phase);
    float click = (t < 0.004f) ? (0.55f * noise.next()) : 0.0f;
    float wave = 0.78f * tone + 0.22f * click;
    float env = (t < 0.0015f) ? (t / 0.0015f) : std::exp(-(t - 0.0015f) / 0.012f);
    buffer[static_cast<size_t>(i)] = static_cast<int16_t>(
        std::clamp(wave * env, -1.0f, 1.0f) * 25000.0f);
  }

  playBuffer(buffer.data(), actualSamples, pan);
}

void AudioManager::playShieldHit(float pan) noexcept {
  if (!m_impl->initialized) {
    return;
  }

  constexpr float dur = 0.065f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};
  double phase = 0.0;

  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float p = t / dur;
    float freq = 2600.0f * std::pow(950.0f / 2600.0f, p);
    phase += kTwoPi * freq / kSampleRate;
    if (phase > kTwoPi)
      phase -= kTwoPi;

    float wave = synth::pulse(phase, 0.25f);
    float env = (t < 0.002f) ? (t / 0.002f) : std::exp(-(t - 0.002f) / 0.015f);
    buffer[static_cast<size_t>(i)] =
        static_cast<int16_t>(std::clamp(wave * env, -1.0f, 1.0f) * 26000.0f);
  }

  playBuffer(buffer.data(), actualSamples, pan);
}

void AudioManager::playShieldBreak(float pan) noexcept {
  if (!m_impl->initialized) {
    return;
  }

  constexpr float dur = 0.200f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};
  double phase = 0.0;
  synth::LfsrNoise noise(0x7D2A);
  OnePoleLPF lpf;

  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float p = t / dur;
    float freq = 3200.0f * std::pow(200.0f / 3200.0f, p);
    phase += kTwoPi * freq / kSampleRate;
    if (phase > kTwoPi)
      phase -= kTwoPi;

    float chirp = synth::saw(phase);
    float n = lpf.process(noise.next(), 2800.0f * (1.0f - p * 0.8f));
    float wave = 0.60f * chirp + 0.40f * n;
    float env = (t < 0.003f) ? (t / 0.003f) : std::exp(-(t - 0.003f) / 0.055f);
    buffer[static_cast<size_t>(i)] =
        static_cast<int16_t>(std::clamp(wave * env, -1.0f, 1.0f) * 28000.0f);
  }

  playBuffer(buffer.data(), actualSamples, pan);
}

void AudioManager::playTransferPulse(float pan) noexcept {
  if (!m_impl->initialized) {
    return;
  }

  constexpr float dur = 0.12f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};
  double phase = 0.0;

  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float p = t / dur;

    float freq = 880.0f * std::pow(440.0f / 880.0f, p);
    phase += kTwoPi * freq / kSampleRate;
    if (phase > kTwoPi)
      phase -= kTwoPi;

    float wave = synth::pulse(phase, 0.40f);
    float tremolo = 0.75f + 0.25f * std::sin(kTwoPi * 55.0 * t);
    float env = (t < 0.003f) ? (t / 0.003f) : std::exp(-(t - 0.003f) / 0.040f);

    buffer[static_cast<size_t>(i)] = static_cast<int16_t>(
        std::clamp(wave * tremolo * env, -1.0f, 1.0f) * 26000.0f);
  }

  playBuffer(buffer.data(), actualSamples, pan);
}

void AudioManager::playTransferSuccess() noexcept {
  if (!m_impl->initialized) {
    return;
  }

  constexpr std::array<float, 6> notes = {523.25f, 659.25f, 783.99f,
                                          1046.50f, 1318.51f, 1567.98f};
  constexpr float noteDur = 0.045f;
  constexpr float dur = noteDur * notes.size() + 0.08f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};
  double phase = 0.0;

  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    size_t noteIdx =
        std::min(notes.size() - 1, static_cast<size_t>(t / noteDur));
    float freq = notes[noteIdx];

    phase += kTwoPi * freq / kSampleRate;
    if (phase > kTwoPi)
      phase -= kTwoPi;

    float wave = synth::pulse(phase, 0.50f);
    float noteTime = std::fmod(t, noteDur);
    float noteEnv = (noteTime < 0.003f) ? (noteTime / 0.003f)
                                        : std::exp(-(noteTime - 0.003f) / 0.025f);
    if (noteIdx == notes.size() - 1) {
      float tailTime = t - noteDur * (notes.size() - 1);
      noteEnv = std::exp(-tailTime / 0.06f);
    }

    buffer[static_cast<size_t>(i)] =
        static_cast<int16_t>(std::clamp(wave * noteEnv, -1.0f, 1.0f) * 25000.0f);
  }

  playBuffer(buffer.data(), actualSamples, 0.0f);
}

void AudioManager::playTransferFail() noexcept {
  if (!m_impl->initialized) {
    return;
  }

  constexpr float dur = 0.28f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};
  double phase1 = 0.0;
  double phase2 = 0.0;

  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float p = t / dur;

    float freq1 = 230.0f * std::pow(68.0f / 230.0f, p);
    float freq2 = freq1 * 1.4142f;
    phase1 += kTwoPi * freq1 / kSampleRate;
    phase2 += kTwoPi * freq2 / kSampleRate;
    if (phase1 > kTwoPi)
      phase1 -= kTwoPi;
    if (phase2 > kTwoPi)
      phase2 -= kTwoPi;

    float wave =
        0.65f * synth::pulse(phase1, 0.125f) + 0.35f * synth::saw(phase2);
    float flutter = 0.80f + 0.20f * std::sin(kTwoPi * 45.0 * t);
    float env = (t < 0.004f) ? (t / 0.004f) : std::exp(-(t - 0.004f) / 0.080f);

    buffer[static_cast<size_t>(i)] = static_cast<int16_t>(
        std::clamp(wave * flutter * env, -1.0f, 1.0f) * 27000.0f);
  }

  playBuffer(buffer.data(), actualSamples, 0.0f);
}

void AudioManager::playNemesisPulse(float pan) noexcept {
  if (!m_impl->initialized) {
    return;
  }

  constexpr float dur = 0.45f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};
  double phase1 = 0.0;
  double phase2 = 0.0;
  OnePoleLPF lpf;

  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float lfo = std::sin(kTwoPi * 4.0 * t);
    float freq1 = 70.0f + 3.0f * lfo;
    float freq2 = 74.0f - 3.0f * lfo;
    phase1 += kTwoPi * freq1 / kSampleRate;
    phase2 += kTwoPi * freq2 / kSampleRate;
    if (phase1 > kTwoPi)
      phase1 -= kTwoPi;
    if (phase2 > kTwoPi)
      phase2 -= kTwoPi;

    float raw = 0.50f * synth::saw(phase1) + 0.50f * synth::saw(phase2);
    float cutoff = 240.0f + 200.0f * (0.5f + 0.5f * lfo);
    float filtered = lpf.process(raw, cutoff);
    float env = (t < 0.02f) ? (t / 0.02f) : (1.0f - (t / dur));

    buffer[static_cast<size_t>(i)] = static_cast<int16_t>(
        std::clamp(filtered * env, -1.0f, 1.0f) * 28000.0f);
  }

  playBuffer(buffer.data(), actualSamples, pan);
}

void AudioManager::playRadiationAlarm(float intensity, float pan) noexcept {
  if (!m_impl->initialized) {
    return;
  }

  const float mag = std::clamp(intensity, 0.05f, 1.0f);
  constexpr float dur = 0.16f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};

  double phase = 0.0;
  double humPhase = 0.0;
  synth::LfsrNoise noise(0xA71C);
  OnePoleLPF lpf;

  // Rising Geiger-ish beep over a low thermal hum.
  const float beepFreq = 520.0f + 480.0f * mag;
  const float humFreq = 55.0f + 35.0f * mag;

  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float p = t / dur;

    phase += kTwoPi * beepFreq / kSampleRate;
    humPhase += kTwoPi * humFreq / kSampleRate;
    if (phase > kTwoPi)
      phase -= kTwoPi;
    if (humPhase > kTwoPi)
      humPhase -= kTwoPi;

    float beep = synth::pulse(phase, 0.28f);
    float hum = synth::sine(humPhase);
    float grit = lpf.process(noise.next(), 1800.0f + 2200.0f * mag);
    float wave = 0.48f * beep + 0.32f * hum + 0.18f * grit;
    float env = (t < 0.008f) ? (t / 0.008f)
                             : std::exp(-(t - 0.008f) / (0.045f + 0.02f * mag));
    // Soft second tick for alarm feel.
    if (p > 0.45f && p < 0.72f) {
      env *= 0.55f + 0.45f * std::sin((p - 0.45f) / 0.27f * kPi);
    }

    buffer[static_cast<size_t>(i)] = static_cast<int16_t>(
        std::clamp(wave * env * (0.45f + 0.55f * mag), -1.0f, 1.0f) *
        24000.0f);
  }

  playBuffer(buffer.data(), actualSamples, pan);
}

void AudioManager::stopHudAlert() noexcept {
  if (!m_impl || !m_impl->hudAlertStream) {
    return;
  }
  SDL_LockAudioStream(m_impl->hudAlertStream);
  SDL_ClearAudioStream(m_impl->hudAlertStream);
  SDL_UnlockAudioStream(m_impl->hudAlertStream);
}

void AudioManager::playHudAlertActionDenied() noexcept {
  // Low double-buzz — character of playTransferFail, two pulses on HUD bus.
  if (!m_impl || !m_impl->initialized) {
    return;
  }
  constexpr float dur = 0.32f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};
  double phase1 = 0.0;
  double phase2 = 0.0;
  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float p = t / dur;
    // Two descending buzz windows.
    float gate = 0.0f;
    if (p < 0.42f) {
      const float lp = p / 0.42f;
      gate = (lp < 0.08f) ? (lp / 0.08f) : std::exp(-(lp - 0.08f) / 0.22f);
    } else if (p > 0.52f) {
      const float lp = (p - 0.52f) / 0.48f;
      gate = (lp < 0.08f) ? (lp / 0.08f) : std::exp(-(lp - 0.08f) / 0.22f);
    }
    float freq1 = 210.0f * std::pow(72.0f / 210.0f, p);
    float freq2 = freq1 * 1.4142f;
    phase1 += kTwoPi * freq1 / kSampleRate;
    phase2 += kTwoPi * freq2 / kSampleRate;
    if (phase1 > kTwoPi)
      phase1 -= kTwoPi;
    if (phase2 > kTwoPi)
      phase2 -= kTwoPi;
    float wave =
        0.65f * synth::pulse(phase1, 0.125f) + 0.35f * synth::saw(phase2);
    buffer[static_cast<size_t>(i)] = static_cast<int16_t>(
        std::clamp(wave * gate, -1.0f, 1.0f) * 26000.0f);
  }
  m_impl->playHudAlertBuffer(buffer.data(),
                             static_cast<size_t>(actualSamples));
}

void AudioManager::playHudAlertWarning() noexcept {
  // Sharp high-pitch beep — radiation-alarm character, brighter.
  if (!m_impl || !m_impl->initialized) {
    return;
  }
  constexpr float dur = 0.14f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};
  double phase = 0.0;
  double humPhase = 0.0;
  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float p = t / dur;
    constexpr float beepFreq = 980.0f;
    constexpr float humFreq = 70.0f;
    phase += kTwoPi * beepFreq / kSampleRate;
    humPhase += kTwoPi * humFreq / kSampleRate;
    if (phase > kTwoPi)
      phase -= kTwoPi;
    if (humPhase > kTwoPi)
      humPhase -= kTwoPi;
    float beep = synth::pulse(phase, 0.30f);
    float hum = synth::sine(humPhase);
    float wave = 0.72f * beep + 0.22f * hum;
    float env = (t < 0.004f) ? (t / 0.004f) : std::exp(-(t - 0.004f) / 0.035f);
    if (p > 0.48f && p < 0.78f) {
      env *= 0.50f + 0.50f * std::sin((p - 0.48f) / 0.30f * kPi);
    }
    buffer[static_cast<size_t>(i)] = static_cast<int16_t>(
        std::clamp(wave * env, -1.0f, 1.0f) * 25000.0f);
  }
  m_impl->playHudAlertBuffer(buffer.data(),
                             static_cast<size_t>(actualSamples));
}

void AudioManager::playHudAlertCritical() noexcept {
  // Urgent dual-tone klaxon (hull / overload).
  if (!m_impl || !m_impl->initialized) {
    return;
  }
  constexpr float dur = 0.42f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};
  double phaseA = 0.0;
  double phaseB = 0.0;
  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    // Alternating A/B siren windows (~3 pulses).
    const float cycle = std::fmod(t * 7.5f, 1.0f);
    const bool toneA = cycle < 0.5f;
    float freq = toneA ? 660.0f : 440.0f;
    phaseA += kTwoPi * freq / kSampleRate;
    phaseB += kTwoPi * (freq * 1.5f) / kSampleRate;
    if (phaseA > kTwoPi)
      phaseA -= kTwoPi;
    if (phaseB > kTwoPi)
      phaseB -= kTwoPi;
    float wave =
        0.55f * synth::saw(phaseA) + 0.35f * synth::pulse(phaseB, 0.35f);
    float gate = (cycle < 0.08f || cycle > 0.92f)
                     ? 0.0f
                     : ((cycle < 0.18f)
                            ? (cycle - 0.08f) / 0.10f
                            : ((cycle > 0.82f) ? (0.92f - cycle) / 0.10f
                                              : 1.0f));
    float env = (t < 0.01f) ? (t / 0.01f) : (1.0f - 0.15f * (t / dur));
    buffer[static_cast<size_t>(i)] = static_cast<int16_t>(
        std::clamp(wave * gate * env, -1.0f, 1.0f) * 27000.0f);
  }
  m_impl->playHudAlertBuffer(buffer.data(),
                             static_cast<size_t>(actualSamples));
}

void AudioManager::playDomainLevelUpFanfare() noexcept {
  // Bright ascending milestone stinger on the HUD bus (above combat SFX).
  if (!m_impl || !m_impl->initialized) {
    return;
  }
  // C5–E5–G5–C6–E6 triad fanfare + soft shimmer tail.
  constexpr std::array<float, 5> notes = {523.25f, 659.25f, 783.99f, 1046.50f,
                                          1318.51f};
  constexpr float noteDur = 0.085f;
  constexpr float dur = noteDur * notes.size() + 0.22f;
  constexpr int actualSamples = static_cast<int>(kSampleRate * dur);
  std::array<int16_t, actualSamples> buffer{};
  double phase = 0.0;
  double shimmerPhase = 0.0;
  for (int i = 0; i < actualSamples; ++i) {
    float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    size_t noteIdx =
        std::min(notes.size() - 1, static_cast<size_t>(t / noteDur));
    float freq = notes[noteIdx];
    phase += kTwoPi * freq / kSampleRate;
    shimmerPhase += kTwoPi * (freq * 2.0f) / kSampleRate;
    if (phase > kTwoPi)
      phase -= kTwoPi;
    if (shimmerPhase > kTwoPi)
      shimmerPhase -= kTwoPi;

    float wave = 0.62f * synth::pulse(phase, 0.42f) +
                 0.22f * synth::sine(phase) +
                 0.16f * synth::triangle(shimmerPhase);
    float noteTime = std::fmod(t, noteDur);
    float noteEnv = (noteTime < 0.004f)
                        ? (noteTime / 0.004f)
                        : std::exp(-(noteTime - 0.004f) / 0.045f);
    if (noteIdx == notes.size() - 1) {
      const float tailTime = t - noteDur * static_cast<float>(notes.size() - 1);
      noteEnv = std::exp(-tailTime / 0.14f);
    }
    // Soft overall swell so the climb reads as a fanfare, not five clicks.
    const float swell =
        0.75f + 0.25f * std::sin(kPi * std::clamp(t / dur, 0.0f, 1.0f));
    buffer[static_cast<size_t>(i)] = static_cast<int16_t>(
        std::clamp(wave * noteEnv * swell, -1.0f, 1.0f) * 28000.0f);
  }
  m_impl->playHudAlertBuffer(buffer.data(),
                             static_cast<size_t>(actualSamples));
}

void AudioManager::playMiningDrillLoopSegment(float pan) noexcept {
  if (!m_impl || !m_impl->initialized || !m_impl->miningDrillStream) {
    return;
  }

  SDL_AudioStream *stream = m_impl->miningDrillStream;
  // Keep ~120ms of audio queued for gapless-ish loop feel at 48kHz.
  constexpr int kSegmentSamples = 5760;
  constexpr int kHalfSegment = kSegmentSamples / 2;
  constexpr uint32_t kQueuedTarget =
      static_cast<uint32_t>(kHalfSegment * sizeof(int16_t) * 2);

  if (SDL_GetAudioStreamQueued(stream) > static_cast<int>(kQueuedTarget)) {
    return;
  }

  std::array<int16_t, kSegmentSamples> mono{};
  synth::LfsrNoise noise(0x72E1u | m_impl->miningDrillPhase);
  OnePoleLPF lpf;
  double t0 = static_cast<double>(m_impl->miningDrillPhase) / kSampleRate;

  for (int i = 0; i < kSegmentSamples; ++i) {
    const double t = t0 + static_cast<double>(i) / kSampleRate;
    const float grit = 0.55f * noise.next() + 0.45f * noise.next();
    const float carrier =
        0.42f * synth::pulse(kTwoPi * 118.0 * t, 0.31f) +
        0.28f * synth::saw(kTwoPi * 203.0 * t + 0.4f * std::sin(kTwoPi * 7.1 * t));
    const float rumble = lpf.process(grit * 0.92f + carrier * 0.35f, 520.0f);
    const float grind =
        0.22f * synth::saw(kTwoPi * 440.0 * t) +
        0.18f * std::sin(kTwoPi * (880.0 + 60.0 * std::sin(kTwoPi * 14.0 * t)) * t);
    float sample =
        std::clamp(0.62f * rumble + 0.38f * grind, -1.0f, 1.0f) * 0.42f;
    mono[static_cast<size_t>(i)] =
        static_cast<int16_t>(std::clamp(sample * 24000.0f, -32768.0f, 32767.0f));
  }

  m_impl->miningDrillPhase += static_cast<uint32_t>(kSegmentSamples);

  float gainL = 0.0f;
  float gainR = 0.0f;
  constantPowerGains(pan, gainL, gainR);

  std::array<int16_t, static_cast<size_t>(kSegmentSamples) * 2> stereo{};
  for (int i = 0; i < kSegmentSamples; ++i) {
    const float s = static_cast<float>(mono[static_cast<size_t>(i)]);
    stereo[static_cast<size_t>(i) * 2] =
        static_cast<int16_t>(std::clamp(s * gainL, -32768.0f, 32767.0f));
    stereo[static_cast<size_t>(i) * 2 + 1] =
        static_cast<int16_t>(std::clamp(s * gainR, -32768.0f, 32767.0f));
  }

  SDL_LockAudioStream(stream);
  SDL_PutAudioStreamData(
      stream, stereo.data(),
      static_cast<int>(stereo.size() * sizeof(int16_t)));
  SDL_UnlockAudioStream(stream);
}

void AudioManager::stopMiningDrillLoop() noexcept {
  if (!m_impl || !m_impl->miningDrillStream) {
    return;
  }
  SDL_LockAudioStream(m_impl->miningDrillStream);
  SDL_ClearAudioStream(m_impl->miningDrillStream);
  SDL_UnlockAudioStream(m_impl->miningDrillStream);
  m_impl->miningDrillPhase = 0;
}

void AudioManager::playWarpDriveLoopSegment(float intensity) noexcept {
  if (!m_impl || !m_impl->initialized || !m_impl->warpDriveStream) {
    return;
  }

  const float mag = std::clamp(intensity, 0.0f, 1.0f);
  if (mag <= 1.0e-4f) {
    stopWarpDriveLoop();
    return;
  }

  SDL_AudioStream *stream = m_impl->warpDriveStream;
  constexpr int kSegmentSamples = 5760;
  constexpr int kHalfSegment = kSegmentSamples / 2;
  constexpr uint32_t kQueuedTarget =
      static_cast<uint32_t>(kHalfSegment * sizeof(int16_t) * 2);

  if (SDL_GetAudioStreamQueued(stream) > static_cast<int>(kQueuedTarget)) {
    return;
  }

  std::array<int16_t, kSegmentSamples> mono{};
  synth::LfsrNoise noise(0x5E7Du ^ m_impl->warpDrivePhase);
  OnePoleLPF lpfRumble;
  OnePoleLPF lpfAir;
  double t0 = static_cast<double>(m_impl->warpDrivePhase) / kSampleRate;

  const float baseBlend = 0.35f + 0.65f * mag;

  for (int i = 0; i < kSegmentSamples; ++i) {
    const double t = t0 + static_cast<double>(i) / kSampleRate;
    // Slow beating carriers (sci-fi hyperdrive wall of sound).
    const float lfo1 = static_cast<float>(std::sin(kTwoPi * 0.37 * t));
    const float lfo2 = static_cast<float>(std::sin(kTwoPi * 0.29 * t));
    const float f1 = 82.0f + 6.0f * lfo1;
    const float f2 = 96.0f - 5.0f * lfo2;
    const double ph1 = kTwoPi * f1 * t;
    const double ph2 = kTwoPi * f2 * t;
    float detuned =
        0.42f * synth::saw(ph1) + 0.42f * synth::saw(ph2 + 0.7) +
        0.16f * synth::triangle(kTwoPi * (f1 * 2.1f) * t);
    float rumble = lpfRumble.process(detuned, 180.0f + 320.0f * mag);

    const float airCut = 900.0f + 1400.0f * mag;
    float airIn = 0.55f * noise.next() + 0.45f * noise.next();
    float air = lpfAir.process(airIn, airCut);

    const float ring = std::sin(kTwoPi * (14.0 + 3.5 * lfo1) * t);
    float shimmer =
        0.22f * synth::sine(kTwoPi * (220.0f + 55.0f * mag + 30.0f * ring) * t);

    float sample =
        std::clamp(baseBlend * (0.62f * rumble + 0.28f * air + 0.10f * shimmer),
                   -1.0f, 1.0f) *
        (0.14f + 0.22f * mag);
    mono[static_cast<size_t>(i)] =
        static_cast<int16_t>(std::clamp(sample * 26000.0f, -32768.0f, 32767.0f));
  }

  m_impl->warpDrivePhase += static_cast<uint32_t>(kSegmentSamples);

  constexpr float kWarpPan = 0.0f;
  float gainL = 0.0f;
  float gainR = 0.0f;
  constantPowerGains(kWarpPan, gainL, gainR);

  std::array<int16_t, static_cast<size_t>(kSegmentSamples) * 2> stereo{};
  for (int i = 0; i < kSegmentSamples; ++i) {
    const float s = static_cast<float>(mono[static_cast<size_t>(i)]);
    stereo[static_cast<size_t>(i) * 2] =
        static_cast<int16_t>(std::clamp(s * gainL, -32768.0f, 32767.0f));
    stereo[static_cast<size_t>(i) * 2 + 1] =
        static_cast<int16_t>(std::clamp(s * gainR, -32768.0f, 32767.0f));
  }

  SDL_LockAudioStream(stream);
  SDL_PutAudioStreamData(
      stream, stereo.data(),
      static_cast<int>(stereo.size() * sizeof(int16_t)));
  SDL_UnlockAudioStream(stream);
}

void AudioManager::stopWarpDriveLoop() noexcept {
  if (!m_impl || !m_impl->warpDriveStream) {
    return;
  }
  SDL_LockAudioStream(m_impl->warpDriveStream);
  SDL_ClearAudioStream(m_impl->warpDriveStream);
  SDL_UnlockAudioStream(m_impl->warpDriveStream);
  m_impl->warpDrivePhase = 0;
}

void AudioManager::playEngineHumLoopSegment(
    float thrustIntensity, EngineSoundClass soundClass) noexcept {
  if (!m_impl || !m_impl->initialized || !m_impl->playerEngine.stream) {
    return;
  }
  const float thrust = std::clamp(thrustIntensity, 0.0f, 1.0f);
  // Keep idle nearly imperceptible and open up gently on thrust so continuous
  // flight never feels fatiguing.
  const float intensity = 0.14f + 0.54f * thrust;
  renderEngineVoiceSegment(m_impl->playerEngine, intensity, thrust, 0.0f,
                           soundClass, 0.30f);
}

void AudioManager::stopEngineHumLoop() noexcept {
  if (!m_impl || !m_impl->playerEngine.stream) {
    return;
  }
  SDL_LockAudioStream(m_impl->playerEngine.stream);
  SDL_ClearAudioStream(m_impl->playerEngine.stream);
  SDL_UnlockAudioStream(m_impl->playerEngine.stream);
  m_impl->playerEngine.resetState();
}

void AudioManager::playNpcEngineLoopSegment(
    size_t slot, float intensity, float throttle, float pan,
    EngineSoundClass soundClass) noexcept {
  if (!m_impl || !m_impl->initialized || slot >= kNpcEngineSlotCount) {
    return;
  }
  renderEngineVoiceSegment(m_impl->npcEngines[slot], intensity, throttle, pan,
                           soundClass, 0.38f);
}

void AudioManager::stopNpcEngineLoop(size_t slot) noexcept {
  if (!m_impl || slot >= kNpcEngineSlotCount) {
    return;
  }
  auto &voice = m_impl->npcEngines[slot];
  if (!voice.stream) {
    return;
  }
  SDL_LockAudioStream(voice.stream);
  SDL_ClearAudioStream(voice.stream);
  SDL_UnlockAudioStream(voice.stream);
  voice.resetState();
}

void AudioManager::stopAllNpcEngineLoops() noexcept {
  for (size_t i = 0; i < kNpcEngineSlotCount; ++i) {
    stopNpcEngineLoop(i);
  }
}

void AudioManager::playStationHumLoopSegment(float intensity, float pan,
                                             float pitchMultiplier,
                                             float interiorBlend) noexcept {
  if (!m_impl || !m_impl->initialized || !m_impl->stationAmbientStream) {
    return;
  }

  const float targetIntensity = std::clamp(intensity, 0.0f, 1.0f);
  const float targetPan = std::clamp(pan, -1.0f, 1.0f);
  const float pitch = std::clamp(pitchMultiplier, 0.65f, 1.5f);
  const float targetInterior = std::clamp(interiorBlend, 0.0f, 1.0f);

  if (targetIntensity <= 1.0e-4f && m_impl->stationHumLastIntensity <= 1.0e-4f) {
    stopStationHumLoop();
    return;
  }

  SDL_AudioStream *stream = m_impl->stationAmbientStream;
  constexpr int kSegmentSamples = 4096;
  constexpr int kHalfSegment = kSegmentSamples / 2;
  constexpr uint32_t kQueuedTarget =
      static_cast<uint32_t>(kHalfSegment * sizeof(int16_t) * 2);

  if (SDL_GetAudioStreamQueued(stream) > static_cast<int>(kQueuedTarget)) {
    return;
  }

  const float startIntensity = m_impl->stationHumLastIntensity;
  const float startPan = m_impl->stationHumLastPan;
  const float startInterior = m_impl->stationHumLastInterior;
  const float baseFreq = 68.0f * pitch;
  const double phaseStep = kTwoPi * static_cast<double>(baseFreq) / kSampleRate;
  const double detuneStep =
      kTwoPi * static_cast<double>(baseFreq * 1.008f) / kSampleRate;
  const double fifthStep =
      kTwoPi * static_cast<double>(baseFreq * 1.5f) / kSampleRate;
  const double interiorStep =
      kTwoPi * static_cast<double>(76.0f * pitch) / kSampleRate;
  double phase = m_impl->stationHumPhaseAcc;
  double detunePhase = m_impl->stationHumDetunePhaseAcc;
  double fifthPhase = m_impl->stationHumFifthPhaseAcc;
  double interiorPhase = m_impl->stationHumInteriorPhaseAcc;
  const double t0 =
      static_cast<double>(m_impl->stationHumSampleIdx) / kSampleRate;
  synth::LfsrNoise airNoise(static_cast<uint16_t>(0x3C91u ^ m_impl->stationHumSampleIdx));

  std::array<int16_t, static_cast<size_t>(kSegmentSamples) * 2> stereo{};
  constexpr float kInvSeg = 1.0f / static_cast<float>(kSegmentSamples);
  float startGainL = 0.0f, startGainR = 0.0f;
  float targetGainL = 0.0f, targetGainR = 0.0f;
  constantPowerGains(startPan, startGainL, startGainR);
  constantPowerGains(targetPan, targetGainL, targetGainR);

  for (int i = 0; i < kSegmentSamples; ++i) {
    const float u = static_cast<float>(i) * kInvSeg;
    const float curIntensity = std::lerp(startIntensity, targetIntensity, u);
    const float curInterior = std::lerp(startInterior, targetInterior, u);
    const double t = t0 + static_cast<double>(i) / kSampleRate;

    // Exterior: slow breathing reactor pulse + warm low-mid harmonic stack +
    // structural turbine air.
    const float breathe =
        0.88f + 0.08f * static_cast<float>(std::sin(kTwoPi * 0.38 * t)) +
        0.04f * static_cast<float>(std::sin(kTwoPi * 0.17 * t + 1.1));
    const float fundamental = 0.55f * synth::sine(phase) +
                              0.32f * synth::saw(phase) +
                              0.28f * synth::saw(detunePhase);
    const float fifth = 0.28f * synth::triangle(fifthPhase);
    const float octave = 0.24f * synth::triangle(phase * 2.0);
    const float rawDrone = (fundamental + fifth + octave) * breathe;

    const float lpfCut = 240.0f + 280.0f * curIntensity;
    const float drone = m_impl->stationHumLpf.process(rawDrone, lpfCut);

    const float airCut = 220.0f + 260.0f * curIntensity;
    const float air =
        m_impl->stationHumAirLpf.process(airNoise.next(), airCut) * 0.22f;
    const float exteriorMix = drone + air;

    // Interior (docked): smooth, enclosed low sine hum with a ~1.85 Hz
    // "humm-humm-humm" sinusoidal pulsation.
    const float pulseLfo =
        0.5f + 0.5f * static_cast<float>(std::sin(kTwoPi * 1.85 * t));
    const float pulseEnv = 0.36f + 0.64f * (pulseLfo * pulseLfo);
    const float intWave = 0.68f * synth::sine(interiorPhase) +
                          0.28f * synth::sine(interiorPhase * 2.0) +
                          0.16f * synth::sine(interiorPhase * 1.5);
    const float intCut = 220.0f + 180.0f * pulseLfo;
    const float interiorMix =
        m_impl->stationHumInteriorLpf.process(intWave * pulseEnv, intCut) *
        1.45f;

    const float blended = std::lerp(exteriorMix, interiorMix, curInterior);
    const float warm = fastTanh(blended * 1.35f);
    const float modeGain = std::lerp(0.50f, 0.78f, curInterior);
    const float mixed = warm * (modeGain * curIntensity);
    const float pcm = mixed * 30000.0f;

    const float gainL = std::lerp(startGainL, targetGainL, u);
    const float gainR = std::lerp(startGainR, targetGainR, u);
    stereo[static_cast<size_t>(i) * 2] =
        static_cast<int16_t>(std::clamp(pcm * gainL, -32768.0f, 32767.0f));
    stereo[static_cast<size_t>(i) * 2 + 1] =
        static_cast<int16_t>(std::clamp(pcm * gainR, -32768.0f, 32767.0f));

    phase += phaseStep;
    if (phase >= kTwoPi) {
      phase -= kTwoPi;
    }
    detunePhase += detuneStep;
    if (detunePhase >= kTwoPi) {
      detunePhase -= kTwoPi;
    }
    fifthPhase += fifthStep;
    if (fifthPhase >= kTwoPi) {
      fifthPhase -= kTwoPi;
    }
    interiorPhase += interiorStep;
    if (interiorPhase >= kTwoPi) {
      interiorPhase -= kTwoPi;
    }
  }

  m_impl->stationHumPhaseAcc = phase;
  m_impl->stationHumDetunePhaseAcc = detunePhase;
  m_impl->stationHumFifthPhaseAcc = fifthPhase;
  m_impl->stationHumInteriorPhaseAcc = interiorPhase;
  m_impl->stationHumSampleIdx += static_cast<uint32_t>(kSegmentSamples);
  m_impl->stationHumLastIntensity = targetIntensity;
  m_impl->stationHumLastPan = targetPan;
  m_impl->stationHumLastInterior = targetInterior;

  SDL_LockAudioStream(stream);
  SDL_PutAudioStreamData(
      stream, stereo.data(),
      static_cast<int>(stereo.size() * sizeof(int16_t)));
  SDL_UnlockAudioStream(stream);
}

void AudioManager::stopStationHumLoop() noexcept {
  if (!m_impl || !m_impl->stationAmbientStream) {
    return;
  }
  SDL_LockAudioStream(m_impl->stationAmbientStream);
  SDL_ClearAudioStream(m_impl->stationAmbientStream);
  SDL_UnlockAudioStream(m_impl->stationAmbientStream);
  m_impl->stationHumPhaseAcc = 0.0;
  m_impl->stationHumDetunePhaseAcc = 0.0;
  m_impl->stationHumFifthPhaseAcc = 0.0;
  m_impl->stationHumInteriorPhaseAcc = 0.0;
  m_impl->stationHumSampleIdx = 0;
  m_impl->stationHumLastIntensity = 0.0f;
  m_impl->stationHumLastPan = 0.0f;
  m_impl->stationHumLastInterior = 0.0f;
  m_impl->stationHumLpf.reset();
  m_impl->stationHumAirLpf.reset();
  m_impl->stationHumInteriorLpf.reset();
}

void AudioManager::playStationBeaconPing(float intensity, float pan,
                                         float pitchMultiplier) noexcept {
  if (!m_impl || !m_impl->initialized) {
    return;
  }
  const float mag = std::clamp(intensity, 0.0f, 1.0f);
  if (mag <= 1.0e-3f) {
    return;
  }
  const float pitch = std::clamp(pitchMultiplier, 0.7f, 1.4f);

  // Soft radar ping-pong / telemetry beacon: primary chime + 2 decaying echoes.
  constexpr float kDurationSec = 0.85f;
  constexpr int kSampleCount = static_cast<int>(kSampleRate * kDurationSec);
  std::vector<int16_t> mono(static_cast<size_t>(kSampleCount), 0);

  struct EchoTap {
    float delaySec;
    float gain;
    float freqScale;
  };
  constexpr std::array<EchoTap, 3> kTaps = {{
      {0.00f, 1.00f, 1.00f},
      {0.23f, 0.42f, 1.00f},
      {0.46f, 0.18f, 0.996f},
  }};

  const float baseFreq = 1140.0f * pitch;
  const float subChirpFreq = baseFreq * 1.25f;
  OnePoleLPF lpf;

  for (int i = 0; i < kSampleCount; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float sum = 0.0f;
    for (const auto &tap : kTaps) {
      const float localT = t - tap.delaySec;
      if (localT < 0.0f || localT > 0.32f) {
        continue;
      }
      const float env = (localT < 0.006f)
                            ? (localT / 0.006f)
                            : std::exp(-(localT - 0.006f) / 0.068f);
      const float f1 = baseFreq * tap.freqScale;
      const float f2 = subChirpFreq * tap.freqScale;
      // Primary radar ping + brief soft upper telemetry partial.
      const float partialEnv = std::exp(-localT / 0.025f);
      const float tone =
          0.78f * std::sin(static_cast<float>(kTwoPi) * f1 * localT) +
          0.22f * partialEnv *
              std::sin(static_cast<float>(kTwoPi) * f2 * localT);
      sum += tone * env * tap.gain;
    }
    const float filtered = lpf.process(sum, 2600.0f) * (0.20f * mag);
    mono[static_cast<size_t>(i)] =
        static_cast<int16_t>(std::clamp(filtered * 26000.0f, -32768.0f, 32767.0f));
  }

  playBuffer(mono.data(), mono.size(), std::clamp(pan, -1.0f, 1.0f), false);
}

void AudioManager::playWormholeHumLoopSegment(float intensity, float pan,
                                              float proximity) noexcept {
  if (!m_impl || !m_impl->initialized || !m_impl->wormholeAmbientStream) {
    return;
  }

  const float targetIntensity = std::clamp(intensity, 0.0f, 1.0f);
  const float targetPan = std::clamp(pan, -1.0f, 1.0f);
  const float targetProx = std::clamp(proximity, 0.0f, 1.0f);

  if (targetIntensity <= 1.0e-4f && m_impl->wormholeLastIntensity <= 1.0e-4f) {
    stopWormholeHumLoop();
    return;
  }

  SDL_AudioStream *stream = m_impl->wormholeAmbientStream;
  constexpr int kSegmentSamples = 4096;
  constexpr int kHalfSegment = kSegmentSamples / 2;
  constexpr uint32_t kQueuedTarget =
      static_cast<uint32_t>(kHalfSegment * sizeof(int16_t) * 2);

  if (SDL_GetAudioStreamQueued(stream) > static_cast<int>(kQueuedTarget)) {
    return;
  }

  const float startIntensity = m_impl->wormholeLastIntensity;
  const float startPan = m_impl->wormholeLastPan;
  const float startProx = m_impl->wormholeLastProximity;

  double phaseA = m_impl->wormholePhaseA;
  double phaseB = m_impl->wormholePhaseB;
  double harmPhase = m_impl->wormholeHarmPhase;
  const double t0 =
      static_cast<double>(m_impl->wormholeSampleIdx) / kSampleRate;

  std::array<int16_t, static_cast<size_t>(kSegmentSamples) * 2> stereo{};
  constexpr float kInvSeg = 1.0f / static_cast<float>(kSegmentSamples);
  float startGainL = 0.0f, startGainR = 0.0f;
  float targetGainL = 0.0f, targetGainR = 0.0f;
  constantPowerGains(startPan, startGainL, startGainR);
  constantPowerGains(targetPan, targetGainL, targetGainR);

  for (int i = 0; i < kSegmentSamples; ++i) {
    const float u = static_cast<float>(i) * kInvSeg;
    const float curIntensity = std::lerp(startIntensity, targetIntensity, u);
    const float curProx = std::lerp(startProx, targetProx, u);
    const double t = t0 + static_cast<double>(i) / kSampleRate;

    // Gravitational redshift: approaching the core stretches pitch and LFO
    // rate slightly downward.
    const float redshift = 1.0f - 0.16f * curProx;
    const double freqA = 42.0 * static_cast<double>(redshift);
    const double freqB = 43.35 * static_cast<double>(redshift);
    const double stepA = kTwoPi * freqA / kSampleRate;
    const double stepB = kTwoPi * freqB / kSampleRate;
    const double harmStep = kTwoPi * (freqA * 3.0) / kSampleRate;

    // Two slightly detuned deep sines (~35-44 Hz) beating against each other,
    // reinforced by warm octave/fifth overtones so the gravitational swell
    // carries clearly on desktop speakers as well as headphones.
    const float subBeat =
        0.55f * synth::sine(phaseA) + 0.50f * synth::sine(phaseB);
    const float warmOct = 0.36f * synth::sine(phaseA * 2.0) +
                          0.26f * synth::sine(phaseB * 2.0) +
                          0.16f * synth::triangle(harmPhase);
    const float raw = subBeat + warmOct;

    // Slow LFO filter sweep (also slowed slightly by gravitational redshift).
    const float lfoSweep =
        0.5f +
        0.5f * static_cast<float>(
                   std::sin(kTwoPi * (0.28 * static_cast<double>(redshift)) * t));
    const float lpfCut = 125.0f + 195.0f * curIntensity + 110.0f * lfoSweep;
    const float filtered = m_impl->wormholeLpf.process(raw, lpfCut);

    const float warm = fastTanh(filtered * 1.35f);
    const float pcm = warm * (0.72f * curIntensity) * 29000.0f;

    const float gainL = std::lerp(startGainL, targetGainL, u);
    const float gainR = std::lerp(startGainR, targetGainR, u);
    stereo[static_cast<size_t>(i) * 2] =
        static_cast<int16_t>(std::clamp(pcm * gainL, -32768.0f, 32767.0f));
    stereo[static_cast<size_t>(i) * 2 + 1] =
        static_cast<int16_t>(std::clamp(pcm * gainR, -32768.0f, 32767.0f));

    phaseA += stepA;
    if (phaseA >= kTwoPi) {
      phaseA -= kTwoPi;
    }
    phaseB += stepB;
    if (phaseB >= kTwoPi) {
      phaseB -= kTwoPi;
    }
    harmPhase += harmStep;
    if (harmPhase >= kTwoPi) {
      harmPhase -= kTwoPi;
    }
  }

  m_impl->wormholePhaseA = phaseA;
  m_impl->wormholePhaseB = phaseB;
  m_impl->wormholeHarmPhase = harmPhase;
  m_impl->wormholeSampleIdx += static_cast<uint32_t>(kSegmentSamples);
  m_impl->wormholeLastIntensity = targetIntensity;
  m_impl->wormholeLastPan = targetPan;
  m_impl->wormholeLastProximity = targetProx;

  SDL_LockAudioStream(stream);
  SDL_PutAudioStreamData(
      stream, stereo.data(),
      static_cast<int>(stereo.size() * sizeof(int16_t)));
  SDL_UnlockAudioStream(stream);
}

void AudioManager::stopWormholeHumLoop() noexcept {
  if (!m_impl || !m_impl->wormholeAmbientStream) {
    return;
  }
  SDL_LockAudioStream(m_impl->wormholeAmbientStream);
  SDL_ClearAudioStream(m_impl->wormholeAmbientStream);
  SDL_UnlockAudioStream(m_impl->wormholeAmbientStream);
  m_impl->wormholePhaseA = 0.0;
  m_impl->wormholePhaseB = 0.0;
  m_impl->wormholeHarmPhase = 0.0;
  m_impl->wormholeSampleIdx = 0;
  m_impl->wormholeLastIntensity = 0.0f;
  m_impl->wormholeLastPan = 0.0f;
  m_impl->wormholeLastProximity = 0.0f;
  m_impl->wormholeLpf.reset();
}

void AudioManager::playWormholeAnomalyPulse(float intensity,
                                            float pan) noexcept {
  if (!m_impl || !m_impl->initialized) {
    return;
  }
  const float mag = std::clamp(intensity, 0.0f, 1.0f);
  if (mag <= 1.0e-3f) {
    return;
  }

  // Rotate subtly across 3 eerie glass-harmonica voicings.
  const uint32_t seq = m_impl->wormholePulseSeq++;
  constexpr std::array<float, 3> kRoots = {528.0f, 587.3f, 493.9f};
  const float rootFreq = kRoots[seq % kRoots.size()];
  const std::array<float, 4> chordFreqs = {
      rootFreq,
      rootFreq * 1.498f,  // fifth
      rootFreq * 1.995f,  // slightly detuned octave
      rootFreq * 2.828f,  // eerie tritone/glass shimmer
  };

  constexpr float kDurationSec = 1.35f;
  constexpr int kSampleCount = static_cast<int>(kSampleRate * kDurationSec);
  std::vector<int16_t> mono(static_cast<size_t>(kSampleCount), 0);

  struct EchoTap {
    float delaySec;
    float gain;
    float pitchShift;
  };
  constexpr std::array<EchoTap, 2> kTaps = {{
      {0.00f, 1.00f, 1.00f},
      {0.38f, 0.38f, 0.992f},
  }};

  synth::LfsrNoise crackleNoise(static_cast<uint16_t>(0x9B4Du ^ (seq * 7919u)));
  OnePoleLPF chordLpf;
  OnePoleLPF crackleLpf;

  for (int i = 0; i < kSampleCount; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(kSampleRate);
    float chordSum = 0.0f;
    for (const auto &tap : kTaps) {
      const float localT = t - tap.delaySec;
      if (localT < 0.0f || localT > 0.95f) {
        continue;
      }
      // Slow ethereal rise (~260 ms) + long resonant spacetime decay.
      const float env = (localT < 0.26f)
                            ? std::sin((localT / 0.26f) * (kPi * 0.5f))
                            : std::exp(-(localT - 0.26f) / 0.30f);
      // Gentle upward pitch shimmer during the swell.
      const float glide = 1.0f + 0.018f * std::min(1.0f, localT / 0.45f);
      float voice = 0.0f;
      voice += 0.44f * std::sin(static_cast<float>(kTwoPi) *
                                chordFreqs[0] * tap.pitchShift * glide * localT);
      voice += 0.28f * std::sin(static_cast<float>(kTwoPi) *
                                chordFreqs[1] * tap.pitchShift * glide * localT);
      voice += 0.18f * std::sin(static_cast<float>(kTwoPi) *
                                chordFreqs[2] * tap.pitchShift * glide * localT);
      voice += 0.10f * std::sin(static_cast<float>(kTwoPi) *
                                chordFreqs[3] * tap.pitchShift * glide * localT);
      chordSum += voice * env * tap.gain;
    }

    const float chordFiltered = chordLpf.process(chordSum, 2800.0f);

    // Subtle filtered sensor crackle layered beneath the harmonic swell.
    const float crackleWindow =
        (t < 0.18f) ? (t / 0.18f) : std::exp(-(t - 0.18f) / 0.32f);
    const float rawN = crackleNoise.next();
    const float sparsePop = (std::fabs(rawN) > 0.84f) ? rawN : (rawN * 0.15f);
    const float crackle =
        crackleLpf.process(sparsePop, 1650.0f) * crackleWindow * 0.14f;

    const float mixed =
        std::clamp(chordFiltered * 0.26f + crackle, -1.0f, 1.0f) * mag;
    mono[static_cast<size_t>(i)] =
        static_cast<int16_t>(std::clamp(mixed * 27000.0f, -32768.0f, 32767.0f));
  }

  playBuffer(mono.data(), mono.size(), std::clamp(pan, -1.0f, 1.0f), false);
}

void AudioManager::setTimeDilation(float dilation) noexcept {
  if (!m_impl) {
    return;
  }
  m_impl->timeDilation = std::clamp(dilation, 0.25f, 1.0f);
  m_impl->applyFrequencyRatio();
  const float norm =
      std::clamp((m_impl->timeDilation - 0.25f) / 0.75f, 0.0f, 1.0f);
  // Cutoff sweeps from 450 Hz at max dilation (0.25) up to 22 kHz (unfiltered) at 1.0
  m_impl->lowPassCutoff = std::lerp(450.0f, 22000.0f, norm * norm);
}

float AudioManager::getTimeDilation() const noexcept {
  return m_impl ? m_impl->timeDilation : 1.0f;
}

void AudioManager::update(float dt) noexcept {
  if (!m_impl) {
    return;
  }

  if (m_impl->isDeviceLost()) {
    m_impl->reconnectTimer += dt;
    if (m_impl->reconnectTimer >= 2.0f) {
      m_impl->reconnectTimer = 0.0f;
      m_impl->reopenDevice();
    }
  } else {
    m_impl->reconnectTimer = 0.0f;
  }
}

} // namespace thengine::audio
