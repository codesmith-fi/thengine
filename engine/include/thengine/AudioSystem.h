#pragma once
#include <memory>
#include <vector>
#include <SDL3/SDL_audio.h>

namespace thengine {

class Sound;

class AudioSystem {
public:
    AudioSystem();
    ~AudioSystem();

    bool initialize();
    void update(float deltaTime);
    void shutdown();

    // Sound effect playback
    void playSound(std::shared_ptr<Sound> sound, float volume = 1.0f);

    // Music playback
    void playMusic(std::shared_ptr<Sound> music, bool loop = true, float volume = 0.5f);
    void stopMusic();

    // Volume controls
    void setMusicVolume(float volume);
    float getMusicVolume() const { return m_musicVolume; }

    void setSfxVolume(float volume);
    float getSfxVolume() const { return m_sfxVolume; }

private:
    SDL_AudioDeviceID m_deviceId;
    SDL_AudioSpec m_deviceSpec;

    // Music playback state
    std::shared_ptr<Sound> m_currentMusic;
    SDL_AudioStream* m_musicStream;
    bool m_loopMusic;
    float m_musicVolume;

    // Active SFX streams
    struct ActiveSfx {
        SDL_AudioStream* stream;
        float baseVolume;
    };
    std::vector<ActiveSfx> m_activeSfx;
    float m_sfxVolume;
    float m_timeAccumulator = 0.0f;
};

} // namespace thengine
