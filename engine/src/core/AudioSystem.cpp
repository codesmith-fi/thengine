#include "thengine/AudioSystem.h"
#include "thengine/Sound.h"
#include "core/SoundImpl.h"
#include "thengine/DebugLogger.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cmath>
#include <string_view>
#include <vector>

namespace thengine {

struct AudioSystem::Impl {
    SDL_AudioDeviceID deviceId = 0;
    SDL_AudioSpec deviceSpec{};

    std::shared_ptr<Sound> currentMusic;
    SDL_AudioStream* musicStream = nullptr;
    bool loopMusic = false;
    float musicVolume = 1.0f;

    struct ActiveSfx {
        SDL_AudioStream* stream = nullptr;
        float baseVolume = 1.0f;
    };
    std::vector<ActiveSfx> activeSfx;
    float sfxVolume = 1.0f;
    float timeDilation = 1.0f;
    float lowPassCutoff = 22000.0f;
    float lpfState[2] = {0.0f, 0.0f};
    float timeAccumulator = 0.0f;

    void applyFrequencyRatio() {
        const float pitch = std::lerp(0.6f, 1.0f, timeDilation);
        if (musicStream) {
            SDL_SetAudioStreamFrequencyRatio(musicStream, pitch);
        }
        for (auto &sfx : activeSfx) {
            if (sfx.stream) {
                SDL_SetAudioStreamFrequencyRatio(sfx.stream, pitch);
            }
        }
    }

    static void SDLCALL postmixCallback(void *userdata, const SDL_AudioSpec *spec, float *buffer, int buflen) {
        auto *impl = static_cast<AudioSystem::Impl *>(userdata);
        if (!impl || impl->lowPassCutoff >= 18000.0f || !buffer) {
            return;
        }
        const int sampleCount = buflen / static_cast<int>(sizeof(float));
        const int channels = (spec && spec->channels > 0) ? spec->channels : 2;
        const float sampleRate = (spec && spec->freq > 0) ? static_cast<float>(spec->freq) : 48000.0f;
        const float dt = 1.0f / sampleRate;
        constexpr float kTwoPi = 6.2831853f;
        const float rc = 1.0f / (kTwoPi * std::max(20.0f, impl->lowPassCutoff));
        const float alpha = std::clamp(dt / (rc + dt), 0.001f, 1.0f);

        for (int i = 0; i < sampleCount; ++i) {
            int ch = (channels > 1) ? (i % channels) : 0;
            if (ch >= 2) ch = 1;
            impl->lpfState[ch] += alpha * (buffer[i] - impl->lpfState[ch]);
            buffer[i] = impl->lpfState[ch];
        }
    }
};

AudioSystem::AudioSystem() : m_impl(std::make_unique<Impl>()) {
    SDL_zero(m_impl->deviceSpec);
}

AudioSystem::~AudioSystem() {
    shutdown();
}

bool AudioSystem::initialize() {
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
        LOG_ERROR() << "Failed to initialize SDL Audio subsystem: " << SDL_GetError();
        return false;
    }

    // Set sample frames hint to 2048 to prevent underruns
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "2048", SDL_HINT_OVERRIDE);

    m_impl->deviceId = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (m_impl->deviceId == 0) {
        LOG_ERROR() << "Failed to open default playback audio device: " << SDL_GetError();
        return false;
    }

    int sampleFrames = 0;
    if (!SDL_GetAudioDeviceFormat(m_impl->deviceId, &m_impl->deviceSpec, &sampleFrames)) {
        LOG_ERROR() << "Failed to query audio device format: " << SDL_GetError();
        SDL_CloseAudioDevice(m_impl->deviceId);
        m_impl->deviceId = 0;
        return false;
    }

    // Set postmix low-pass filter callback
    SDL_SetAudioPostmixCallback(m_impl->deviceId, Impl::postmixCallback, m_impl.get());

    // Resume the physical device playback thread
    SDL_ResumeAudioDevice(m_impl->deviceId);

    // Pre-create and pre-bind a pool of 16 SFX streams to prevent main-thread block
    const int poolSize = 16;
    m_impl->activeSfx.resize(poolSize);
    for (int i = 0; i < poolSize; ++i) {
        m_impl->activeSfx[i].stream = SDL_CreateAudioStream(&m_impl->deviceSpec, &m_impl->deviceSpec);
        if (m_impl->activeSfx[i].stream) {
            SDL_BindAudioStream(m_impl->deviceId, m_impl->activeSfx[i].stream);
            SDL_ResumeAudioStreamDevice(m_impl->activeSfx[i].stream);
        }
        m_impl->activeSfx[i].baseVolume = 1.0f;
    }

    LOG_INFO() << "AudioSystem initialized successfully. Device Spec: format="
               << m_impl->deviceSpec.format << ", channels=" << (int)m_impl->deviceSpec.channels
               << ", freq=" << m_impl->deviceSpec.freq << ", buffer=" << sampleFrames << " frames.";
    return true;
}

void AudioSystem::shutdown() {
    if (!m_impl) {
        return;
    }

    stopMusic();

    for (auto& sfx : m_impl->activeSfx) {
        if (sfx.stream) {
            SDL_UnbindAudioStream(sfx.stream);
            SDL_DestroyAudioStream(sfx.stream);
            sfx.stream = nullptr;
        }
    }
    m_impl->activeSfx.clear();

    if (m_impl->deviceId != 0) {
        SDL_SetAudioPostmixCallback(m_impl->deviceId, nullptr, nullptr);
        SDL_CloseAudioDevice(m_impl->deviceId);
        m_impl->deviceId = 0;
    }
}

void AudioSystem::update(float deltaTime) {
    m_impl->timeAccumulator += deltaTime;

    const float TIME_STEP = 1.0f / 60.0f;
    if (m_impl->timeAccumulator < TIME_STEP) {
        return;
    }

    while (m_impl->timeAccumulator >= TIME_STEP) {
        m_impl->timeAccumulator -= TIME_STEP;
    }

    // SFX streams are pre-allocated and bound in a pool, no per-frame pruning needed.

    // Monitor music stream for looping refilling
    if (m_impl->musicStream && m_impl->currentMusic && m_impl->currentMusic->m_impl) {
        if (m_impl->deviceId != 0 && SDL_GetAudioStreamDevice(m_impl->musicStream) == 0) {
            SDL_BindAudioStream(m_impl->deviceId, m_impl->musicStream);
            SDL_ResumeAudioStreamDevice(m_impl->musicStream);
        }
        int avail = SDL_GetAudioStreamAvailable(m_impl->musicStream);

        int specBytesPerSec = m_impl->deviceSpec.freq * m_impl->deviceSpec.channels * 2;
        int threshold = specBytesPerSec;
        threshold = std::min(threshold, static_cast<int>(m_impl->currentMusic->m_impl->buffer.size() / 2));

        if (avail < threshold) {
            if (m_impl->loopMusic) {
                SDL_PutAudioStreamData(
                    m_impl->musicStream,
                    m_impl->currentMusic->m_impl->buffer.data(),
                    static_cast<int>(m_impl->currentMusic->m_impl->buffer.size()));
            } else if (avail <= 0) {
                stopMusic();
            }
        }
    }
}

void AudioSystem::playSound(std::shared_ptr<Sound> sound, float volume) {
    if (m_impl->deviceId == 0 || !sound || !sound->m_impl) {
        return;
    }

    Impl::ActiveSfx* targetChannel = nullptr;
    int minAvail = -1;

    for (auto& sfx : m_impl->activeSfx) {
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

    if (!targetChannel || !targetChannel->stream) {
        return;
    }

    SDL_ClearAudioStream(targetChannel->stream);
    SDL_SetAudioStreamFormat(targetChannel->stream, &sound->m_impl->spec, nullptr);

    targetChannel->baseVolume = volume;
    SDL_SetAudioStreamGain(targetChannel->stream, volume * m_impl->sfxVolume);
    SDL_SetAudioStreamFrequencyRatio(targetChannel->stream,
                                     std::lerp(0.6f, 1.0f, m_impl->timeDilation));

    SDL_PutAudioStreamData(
        targetChannel->stream,
        sound->m_impl->buffer.data(),
        static_cast<int>(sound->m_impl->buffer.size()));
    SDL_ResumeAudioStreamDevice(targetChannel->stream);
}

void AudioSystem::playMusic(std::shared_ptr<Sound> music, bool loop, float volume) {
    if (m_impl->deviceId == 0 || !music || !music->m_impl) {
        return;
    }

    stopMusic();

    m_impl->currentMusic = music;
    m_impl->loopMusic = loop;
    m_impl->musicVolume = volume;

    m_impl->musicStream = SDL_CreateAudioStream(&music->m_impl->spec, &m_impl->deviceSpec);
    if (!m_impl->musicStream) {
        LOG_ERROR() << "Failed to create audio stream for BGM: " << SDL_GetError();
        m_impl->currentMusic.reset();
        return;
    }

    if (!SDL_BindAudioStream(m_impl->deviceId, m_impl->musicStream)) {
        LOG_ERROR() << "Failed to bind BGM stream to device: " << SDL_GetError();
        SDL_DestroyAudioStream(m_impl->musicStream);
        m_impl->musicStream = nullptr;
        m_impl->currentMusic.reset();
        return;
    }

    SDL_SetAudioStreamGain(m_impl->musicStream, m_impl->musicVolume);
    SDL_SetAudioStreamFrequencyRatio(m_impl->musicStream,
                                     std::lerp(0.6f, 1.0f, m_impl->timeDilation));
    SDL_PutAudioStreamData(
        m_impl->musicStream,
        music->m_impl->buffer.data(),
        static_cast<int>(music->m_impl->buffer.size()));
    SDL_ResumeAudioStreamDevice(m_impl->musicStream);

    LOG_INFO() << "Started playing background music.";
}

void AudioSystem::stopMusic() {
    if (m_impl->musicStream) {
        SDL_UnbindAudioStream(m_impl->musicStream);
        SDL_DestroyAudioStream(m_impl->musicStream);
        m_impl->musicStream = nullptr;
    }
    m_impl->currentMusic.reset();
    m_impl->loopMusic = false;
}

bool AudioSystem::isMusicPlaying() const {
    return m_impl->musicStream != nullptr && m_impl->currentMusic != nullptr;
}

void AudioSystem::setMusicVolume(float volume) {
    m_impl->musicVolume = volume;
    if (m_impl->musicStream) {
        SDL_SetAudioStreamGain(m_impl->musicStream, m_impl->musicVolume);
    }
}

float AudioSystem::getMusicVolume() const {
    return m_impl->musicVolume;
}

void AudioSystem::setSfxVolume(float volume) {
    m_impl->sfxVolume = volume;
    for (auto& sfx : m_impl->activeSfx) {
        if (sfx.stream) {
            SDL_SetAudioStreamGain(sfx.stream, sfx.baseVolume * m_impl->sfxVolume);
        }
    }
}

float AudioSystem::getSfxVolume() const {
    return m_impl->sfxVolume;
}

void AudioSystem::setTimeDilation(float dilation) {
    if (!m_impl) {
        return;
    }
    m_impl->timeDilation = std::clamp(dilation, 0.25f, 1.0f);
    m_impl->applyFrequencyRatio();
    const float norm =
        std::clamp((m_impl->timeDilation - 0.25f) / 0.75f, 0.0f, 1.0f);
    m_impl->lowPassCutoff = std::lerp(450.0f, 22000.0f, norm * norm);
}

float AudioSystem::getTimeDilation() const {
    return m_impl ? m_impl->timeDilation : 1.0f;
}

} // namespace thengine
