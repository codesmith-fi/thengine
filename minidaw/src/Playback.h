#pragma once

#include "Project.h"
#include "thengine/audio/AudioManager.h"

#include <chrono>
#include <future>
#include <string>

namespace minidaw {

class Playback {
public:
    bool initialize();
    void play(const Json& project);
    /// Make edits audible in live playback. Call every frame.
    void sync(const Json& project);
    /// Why the latest arrangement cannot play, while live playback continues the previous one.
    [[nodiscard]] const std::string& problem() const { return problem_; }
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
    void syncScore(const Json& project);
    bool submitScore(const Json& project);
    void syncInstruments(const Json& instruments);
    void syncMixer(const Json& project);
    struct Rendered {
        std::vector<std::int16_t> pcm;
        Score score;
    };
    /// Instruments keep the index that they have in the playing score.
    struct Instrument {
        std::string id;
        Json patch;
    };
    thengine::audio::AudioManager audio_;
    std::future<Rendered> scoreJob_;
    Json arrangement_; ///< The project whose arrangement was submitted last.
    Score score_;
    std::vector<Instrument> instruments_;
    TrackMap tracks_;
    MixerSettings mixer_;
    bool live_ = false;
    bool playing_ = false;
    bool rendering_ = false;
    std::optional<std::chrono::steady_clock::time_point> tailEnd_;
    std::string error_;
    std::string problem_;
};

} // namespace minidaw
