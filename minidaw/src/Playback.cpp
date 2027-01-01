#include "Playback.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <utility>

namespace minidaw {
namespace {

using namespace thengine::audio;
using namespace std::chrono_literals;

template<class Output>
bool ready(std::future<Output>& job) {
    return job.valid() && job.wait_for(0s) == std::future_status::ready;
}

} // namespace

bool Playback::initialize() { return audio_.initializeWithBufferFrames(512); }

void Playback::play(Score score, bool loop, const Json& instruments) {
    if (scoreJob_.valid()) throw std::runtime_error("Wait for the current render to finish.");
    stop();
    RealtimeMusicOptions options;
    options.loop = loop;
    options.trackCapacity = 32;
    options.instrumentCapacity = 32;
    options.voiceLimit = 32;
    options.oscillatorLimit = 128;
    options.deriveNoiseSeed = score.effects.noiseSeed.has_value();
    options.seed = score.effects.noiseSeed.value_or(0);
    options.reverb = score.effects.reverb;
    options.delays = score.effects.delays;
    options.automation = score.effects.automation;
    try {
        live_ = audio_.playRealtimeMusic(score.sequence, std::move(options));
    } catch (const std::invalid_argument&) {
        // Scores above the simultaneous-onset limit still support buffered playback.
        live_ = false;
    }
    if (live_) {
        submitted_ = instruments;
        playing_ = true;
        bpm_ = score.sequence.bpm;
        loop_ = loop;
        length_ = std::llround(musicLoopBeats(score.sequence) * (60.0 / bpm_) * synth::kSampleRate);
        return;
    }
    scoreJob_ = std::async(std::launch::async, [score = std::move(score), loop] {
        return Rendered{renderMusicLoop(score.sequence, score.effects), score.sequence.bpm, loop};
    });
    rendering_ = true;
}

void Playback::syncInstruments(const Json& instruments) {
    if (!live_) return;
    // Keep the original compileScore order even when new IDs sort before old ones.
    std::size_t index = 0;
    for (auto& entry : submitted_.items()) {
        auto current = instruments.find(entry.key());
        if (current != instruments.end() && *current != entry.value()) {
            if (!audio_.setRealtimeMusicInstrument(index, decodeInstrument(*current))) return;
            entry.value() = *current;
        }
        ++index;
    }
}

void Playback::stop() {
    live_ = false;
    rendering_ = false;
    playing_ = false;
    audio_.stopMusic();
}

void Playback::update() {
    audio_.update(1.0f / 60.0f);
    if (ready(scoreJob_)) {
        const bool start = std::exchange(rendering_, false);
        try {
            auto media = scoreJob_.get();
            if (start) {
                length_ = media.pcm.size() / 2;
                bpm_ = media.bpm;
                loop_ = media.loop;
                playing_ = audio_.playMusicBuffer(std::move(media.pcm), media.loop);
                if (!playing_) error_ = "Audio playback could not start.";
            }
        } catch (const std::exception& e) {
            if (start) error_ = e.what();
        }
    }
    if (playing_ && !loop_ && (live_ ? audio_.getRealtimeMusicFrame() : audio_.getMusicBufferFrame()) >= length_)
        stop();
}

std::uint32_t Playback::noteOn(const MusicInstrument& patch, int pitch, float velocity) {
    return audio_.startLiveNote(patch, pitch, velocity);
}

void Playback::setVolume(int volume) {
    audio_.setMusicVolume(volume);
    audio_.setSfxVolume(volume);
}
double Playback::beat() const {
    const auto frame = live_ ? audio_.getRealtimeMusicFrame() : audio_.getMusicBufferFrame();
    return frame * bpm_ / (60.0 * synth::kSampleRate);
}
std::string Playback::takeError() { return std::exchange(error_, {}); }

} // namespace minidaw
