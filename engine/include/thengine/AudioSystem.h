#pragma once
#include <memory>

namespace thengine {

class Sound;

/**
 * WAV / sample-based mixer (SDL audio streams).
 *
 * Coexists with thengine::audio::AudioManager, which synthesizes procedural
 * SFX in-process. Games may use either or both; they open separate devices.
 */
class AudioSystem {
public:
    AudioSystem();
    ~AudioSystem();

    AudioSystem(const AudioSystem&) = delete;
    AudioSystem& operator=(const AudioSystem&) = delete;
    AudioSystem(AudioSystem&&) = delete;
    AudioSystem& operator=(AudioSystem&&) = delete;

    bool initialize();
    void update(float deltaTime);
    void shutdown();

    // Sound effect playback
    void playSound(std::shared_ptr<Sound> sound, float volume = 1.0f);

    // Music playback
    void playMusic(std::shared_ptr<Sound> music, bool loop = true, float volume = 0.5f);
    void stopMusic();
    [[nodiscard]] bool isMusicPlaying() const;

    // Volume controls
    void setMusicVolume(float volume);
    [[nodiscard]] float getMusicVolume() const;

    void setSfxVolume(float volume);
    [[nodiscard]] float getSfxVolume() const;

    // Gravitational time dilation in [0.25, 1.0]
    void setTimeDilation(float dilation);
    [[nodiscard]] float getTimeDilation() const;

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};

} // namespace thengine
