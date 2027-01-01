#pragma once

#include "Project.h"
#include "thengine/audio/AudioManager.h"

#include <future>
#include <string>

namespace minidaw {

class Playback {
public:
    bool initialize();
    void play(Score score, bool loop, const Json& instruments);
    void syncInstruments(const Json& instruments);
    [[nodiscard]] bool live() const { return live_; }
    void stop();
    void update();
    void audition(thengine::audio::MusicInstrument patch, int pitch, float velocity);
    void setVolume(int volume);
    [[nodiscard]] double beat() const;
    [[nodiscard]] bool playing() const { return playing_; }
    [[nodiscard]] bool rendering() const { return rendering_; }
    std::string takeError();

private:
    struct Rendered {
        std::vector<std::int16_t> pcm;
        double bpm;
        bool loop;
    };
    thengine::audio::AudioManager audio_;
    std::future<Rendered> scoreJob_;
    std::future<std::vector<std::int16_t>> noteJob_;
    Json submitted_;
    bool live_ = false;
    bool playing_ = false;
    bool rendering_ = false;
    bool loop_ = true;
    double bpm_ = 120;
    std::size_t length_ = 0;
    std::string error_;
};

} // namespace minidaw
