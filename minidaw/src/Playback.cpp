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

bool same(const MusicTrackMix& a, const MusicTrackMix& b) {
    return a.gain == b.gain && a.pan == b.pan && a.muted == b.muted;
}
bool same(const synth::DelaySettings& a, const synth::DelaySettings& b) {
    return a.seconds == b.seconds && a.feedback == b.feedback && a.wet == b.wet;
}
bool same(const synth::ReverbSettings& a, const synth::ReverbSettings& b) {
    return a.size == b.size && a.decaySeconds == b.decaySeconds && a.dampingHz == b.dampingHz && a.wet == b.wet;
}

} // namespace

bool Playback::initialize() { return audio_.initializeWithBufferFrames(512); }

void Playback::play(const Json& project, bool loop) {
    // Live playback applies mute and solo in the mixer, where they can change.
    auto score = compileScore(project);
    auto mixer = decodeMixer(project);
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
    for (const auto& track : mixer.tracks) options.muted.push_back(track.mix.muted);
    options.adjustableEffects = true;
    try {
        live_ = audio_.playRealtimeMusic(score.sequence, std::move(options));
    } catch (const std::invalid_argument&) {
        // Scores above the simultaneous-onset limit still support buffered playback.
        live_ = false;
    }
    if (live_) {
        submitted_ = project.at("instruments");
        tracks_ = TrackMap(project.at("tracks"));
        mixer_ = std::move(mixer);
        playing_ = true;
        bpm_ = score.sequence.bpm;
        loop_ = loop;
        length_ = std::llround(musicLoopBeats(score.sequence) * (60.0 / bpm_) * synth::kSampleRate);
        return;
    }
    score = compileScore(project, true);
    scoreJob_ = std::async(std::launch::async, [score = std::move(score), loop] {
        return Rendered{renderMusicLoop(score.sequence, score.effects), score.sequence.bpm, loop};
    });
    rendering_ = true;
}

void Playback::sync(const Json& project) {
    if (!live_) return;
    syncMixer(project);
    syncInstruments(project.at("instruments"));
}

// A full command queue leaves the setting unsubmitted, so the next frame retries it.
void Playback::syncMixer(const Json& project) {
    tracks_.follow(project.at("tracks"));
    const auto wanted = decodeMixer(project);
    for (std::size_t i = 0; i < tracks_.current().size(); ++i) {
        const auto index = tracks_.current()[i];
        if (!index) continue;
        const auto& track = wanted.tracks.at(*index);
        auto& playing = mixer_.tracks.at(i);
        if (!same(playing.mix, track.mix) && audio_.setRealtimeMusicTrackBaseMix(i, track.mix))
            playing.mix = track.mix;
        if (!same(playing.delay, track.delay) && audio_.setRealtimeMusicTrackDelay(i, track.delay))
            playing.delay = track.delay;
    }
    if (!same(mixer_.reverb, wanted.reverb) && audio_.setRealtimeMusicReverb(wanted.reverb))
        mixer_.reverb = wanted.reverb;
}

void Playback::syncInstruments(const Json& instruments) {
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
