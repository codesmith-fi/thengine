#pragma once
#include <memory>
#include <string>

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

    // Music playback (buffered Sound)
    void playMusic(std::shared_ptr<Sound> music, bool loop = true, float volume = 0.5f);

    /**
     * Stream music directly from the Virtual File System (OGG Vorbis or WAV)
     * without decoding the entire track into RAM. Uncompressed PAK entries
     * stream with O(1) random-access seeking.
     */
    bool playMusicStream(const std::string& path, bool loop = true, float volume = 0.5f);
    bool seekMusic(double seconds);
    [[nodiscard]] double getMusicPositionSeconds() const;
    [[nodiscard]] double getMusicDurationSeconds() const;
    [[nodiscard]] bool isMusicStreaming() const noexcept;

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
