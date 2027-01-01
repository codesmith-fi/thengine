#pragma once

#include "Project.h"
#include "thengine/audio/AudioManager.h"

#include <future>
#include <string>

namespace minidaw {

class Playback {
public:
    bool initialize();
    void play(const Json& project, bool loop);
    /// Make instrument and mixer edits audible in live playback. Call every frame.
    void sync(const Json& project);
    [[nodiscard]] bool live() const { return live_; }
    void stop();
    void update();
    /// Returns an ID for noteOff, or zero when nothing started.
    std::uint32_t noteOn(const thengine::audio::MusicInstrument& patch, int pitch, float velocity);
    /// False when the edit should be tried again on a later frame.
    bool setNoteInstrument(std::uint32_t id, const thengine::audio::MusicInstrument& patch) {
        return audio_.setLiveNoteInstrument(id, patch);
    }
    void noteOff(std::uint32_t id) { audio_.stopLiveNote(id); }
    void setVolume(int volume);
    [[nodiscard]] double beat() const;
    [[nodiscard]] bool playing() const { return playing_; }
    [[nodiscard]] bool rendering() const { return rendering_; }
    std::string takeError();

private:
    void syncInstruments(const Json& instruments);
    void syncMixer(const Json& project);
    struct Rendered {
        std::vector<std::int16_t> pcm;
        double bpm;
        bool loop;
    };
    thengine::audio::AudioManager audio_;
    std::future<Rendered> scoreJob_;
    Json submitted_;
    TrackMap tracks_;
    MixerSettings mixer_;
    bool live_ = false;
    bool playing_ = false;
    bool rendering_ = false;
    bool loop_ = true;
    double bpm_ = 120;
    std::size_t length_ = 0;
    std::string error_;
};

} // namespace minidaw
