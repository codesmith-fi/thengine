#include "thengine/AudioSystem.h"
#include "thengine/Sound.h"
#include "thengine/DebugLogger.h"
#include <SDL3/SDL.h>
#include <algorithm>

namespace thengine {

AudioSystem::AudioSystem()
    : m_deviceId(0)
    , m_musicStream(nullptr)
    , m_loopMusic(false)
    , m_musicVolume(1.0f)
    , m_sfxVolume(1.0f)
    , m_timeAccumulator(0.0f) {
    SDL_zero(m_deviceSpec);
}

AudioSystem::~AudioSystem() {
    shutdown();
}

bool AudioSystem::initialize() {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        LOG_ERROR() << "Failed to initialize SDL Audio subsystem: " << SDL_GetError();
        return false;
    }

    // Set sample frames hint to 4096 to prevent underruns
    SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "4096");

    m_deviceId = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (m_deviceId == 0) {
        LOG_ERROR() << "Failed to open default playback audio device: " << SDL_GetError();
        return false;
    }

    if (!SDL_GetAudioDeviceFormat(m_deviceId, &m_deviceSpec, nullptr)) {
        LOG_ERROR() << "Failed to query audio device format: " << SDL_GetError();
        SDL_CloseAudioDevice(m_deviceId);
        m_deviceId = 0;
        return false;
    }

    // Resume the physical device playback thread
    SDL_ResumeAudioDevice(m_deviceId);

    // Pre-create and pre-bind a pool of 16 SFX streams to prevent main-thread block
    const int poolSize = 16;
    m_activeSfx.resize(poolSize);
    for (int i = 0; i < poolSize; ++i) {
        m_activeSfx[i].stream = SDL_CreateAudioStream(&m_deviceSpec, &m_deviceSpec);
        if (m_activeSfx[i].stream) {
            SDL_BindAudioStream(m_deviceId, m_activeSfx[i].stream);
            SDL_ResumeAudioStreamDevice(m_activeSfx[i].stream);
        }
        m_activeSfx[i].baseVolume = 1.0f;
    }

    LOG_INFO() << "AudioSystem initialized successfully. Device Spec: format=" 
               << m_deviceSpec.format << ", channels=" << (int)m_deviceSpec.channels 
               << ", freq=" << m_deviceSpec.freq;
    return true;
}

void AudioSystem::shutdown() {
    stopMusic();

    // Clean up active SFX streams
    for (auto& sfx : m_activeSfx) {
        if (sfx.stream) {
            SDL_UnbindAudioStream(sfx.stream);
            SDL_DestroyAudioStream(sfx.stream);
        }
    }
    m_activeSfx.clear();

    if (m_deviceId != 0) {
        SDL_CloseAudioDevice(m_deviceId);
        m_deviceId = 0;
    }
}

void AudioSystem::update(float deltaTime) {
    m_timeAccumulator += deltaTime;

    const float TIME_STEP = 1.0f / 60.0f;
    if (m_timeAccumulator < TIME_STEP) {
        return;
    }

    while (m_timeAccumulator >= TIME_STEP) {
        m_timeAccumulator -= TIME_STEP;
    }

    // SFX streams are pre-allocated and bound in a pool, no per-frame pruning needed.

    // 2. Monitor music stream for looping refilling
    if (m_musicStream && m_currentMusic) {
        int avail = SDL_GetAudioStreamAvailable(m_musicStream);
        
        // Calculate refilling threshold (1 second of audio data, capped at half the track size)
        int specBytesPerSec = m_deviceSpec.freq * m_deviceSpec.channels * 2;
        int threshold = specBytesPerSec;
        threshold = std::min(threshold, static_cast<int>(m_currentMusic->getBuffer().size() / 2));
        
        if (avail < threshold) {
            if (m_loopMusic) {
                SDL_PutAudioStreamData(m_musicStream, m_currentMusic->getBuffer().data(), m_currentMusic->getBuffer().size());
            } else if (avail <= 0) {
                stopMusic();
            }
        }
    }
}

void AudioSystem::playSound(std::shared_ptr<Sound> sound, float volume) {
    if (m_deviceId == 0 || !sound) return;

    // Find an idle channel from the pre-allocated pool (avail == 0),
    // or fallback to stealing the one closest to finishing (minimum bytes remaining)
    ActiveSfx* targetChannel = nullptr;
    int minAvail = -1;

    for (auto& sfx : m_activeSfx) {
        if (sfx.stream) {
            int avail = SDL_GetAudioStreamAvailable(sfx.stream);
            if (avail <= 0) {
                targetChannel = &sfx;
                break;
            }
            if (minAvail == -1 || avail < minAvail) {
                minAvail = avail;
                targetChannel = &sfx;
            }
        }
    }

    if (!targetChannel || !targetChannel->stream) return;

    // Clear any remaining data in the stream
    SDL_ClearAudioStream(targetChannel->stream);

    // Set input format dynamically for this sound spec (keeping target format bound to device)
    SDL_SetAudioStreamFormat(targetChannel->stream, &sound->getSpec(), nullptr);

    // Set gain (base volume * master SFX volume)
    targetChannel->baseVolume = volume;
    SDL_SetAudioStreamGain(targetChannel->stream, volume * m_sfxVolume);

    // Push data and play
    SDL_PutAudioStreamData(targetChannel->stream, sound->getBuffer().data(), sound->getBuffer().size());
    SDL_ResumeAudioStreamDevice(targetChannel->stream);
}

void AudioSystem::playMusic(std::shared_ptr<Sound> music, bool loop, float volume) {
    if (m_deviceId == 0 || !music) return;

    // Stop current music first
    stopMusic();

    m_currentMusic = music;
    m_loopMusic = loop;
    m_musicVolume = volume;

    m_musicStream = SDL_CreateAudioStream(&music->getSpec(), &m_deviceSpec);
    if (!m_musicStream) {
        LOG_ERROR() << "Failed to create audio stream for BGM: " << SDL_GetError();
        m_currentMusic.reset();
        return;
    }

    if (!SDL_BindAudioStream(m_deviceId, m_musicStream)) {
        LOG_ERROR() << "Failed to bind BGM stream to device: " << SDL_GetError();
        SDL_DestroyAudioStream(m_musicStream);
        m_musicStream = nullptr;
        m_currentMusic.reset();
        return;
    }

    // Set gain
    SDL_SetAudioStreamGain(m_musicStream, m_musicVolume);

    // Push data and play
    SDL_PutAudioStreamData(m_musicStream, music->getBuffer().data(), music->getBuffer().size());
    SDL_ResumeAudioStreamDevice(m_musicStream);

    LOG_INFO() << "Started playing background music.";
}

void AudioSystem::stopMusic() {
    if (m_musicStream) {
        SDL_UnbindAudioStream(m_musicStream);
        SDL_DestroyAudioStream(m_musicStream);
        m_musicStream = nullptr;
    }
    m_currentMusic.reset();
    m_loopMusic = false;
}

void AudioSystem::setMusicVolume(float volume) {
    m_musicVolume = volume;
    if (m_musicStream) {
        SDL_SetAudioStreamGain(m_musicStream, m_musicVolume);
    }
}

void AudioSystem::setSfxVolume(float volume) {
    m_sfxVolume = volume;
    for (auto& sfx : m_activeSfx) {
        if (sfx.stream) {
            SDL_SetAudioStreamGain(sfx.stream, sfx.baseVolume * m_sfxVolume);
        }
    }
}

} // namespace thengine
