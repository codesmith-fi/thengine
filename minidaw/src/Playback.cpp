#include "Playback.h"

#include <algorithm>
#include <chrono>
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

void Playback::play(const Json& project) {
    // Live playback applies mute and solo in the mixer, where they can change.
    auto score = compileScore(project);
    auto mixer = decodeMixer(project);
    if (scoreJob_.valid()) throw std::runtime_error("Wait for the current render to finish.");
    stop();
    RealtimeMusicOptions options;
    options.loop = score.loop;
    options.ringOut = true;
    options.allowEmpty = true;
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
        instruments_.clear();
        for (const auto& entry : project.at("instruments").items()) instruments_.push_back({entry.key(), entry.value()});
        arrangement_ = project;
        tracks_ = TrackMap(project.at("tracks"));
        mixer_ = std::move(mixer);
        score_ = std::move(score);
        playing_ = true;
        return;
    }
    scoreJob_ = std::async(std::launch::async, [score = compileScore(project, true)]() mutable {
        auto pcm = score.loop ? renderMusicLoop(score.sequence, score.effects)
                              : renderMusicOnce(score.sequence, score.effects);
        return Rendered{std::move(pcm), std::move(score)};
    });
    rendering_ = true;
}

void Playback::sync(const Json& project) {
    if (!live_) return;
    if (const bool loop = loops(project); loop != score_.loop && audio_.setRealtimeMusicLoop(loop)) score_.loop = loop;
    tracks_.follow(project.at("tracks"));
    syncScore(project);
    syncMixer(project);
    syncInstruments(project.at("instruments"));
}

void Playback::syncScore(const Json& project) {
    if (sameArrangement(project, arrangement_)) return;
    try {
        if (!submitScore(project)) return; // The queue is full, so the next frame retries.
        problem_.clear();
    } catch (const std::exception& e) {
        problem_ = e.what();
    }
    arrangement_ = project;
}

bool Playback::submitScore(const Json& project) {
    auto compiled = compileScore(project);
    const auto& tracks = project.at("tracks");
    const auto& patches = project.at("instruments");
    auto instruments = instruments_;
    const auto indexOf = [&](const std::string& id) {
        const auto found = std::ranges::find(instruments, id, &Instrument::id);
        if (found == instruments.end()) {
            if (instruments.size() == 32) throw std::runtime_error("Restart playback to hear more instruments.");
            instruments.push_back({id, patches.at(id)});
            return instruments.size() - 1;
        }
        return static_cast<std::size_t>(found - instruments.begin());
    };

    // Arrange the tracks by playback slot. A removed track stays as an empty one.
    Score next;
    next.sequence = compiled.sequence;
    next.sequence.tracks.clear();
    next.effects = compiled.effects;
    next.effects.automation.clear();
    next.effects.delays.clear();
    next.loop = score_.loop;
    const auto mixer = decodeMixer(project);
    RealtimeScoreSettings settings;
    for (const auto& index : tracks_.current()) {
        auto& track = next.sequence.tracks.emplace_back();
        auto& automation = next.effects.automation.emplace_back();
        auto& delay = next.effects.delays.emplace_back();
        settings.muted.push_back(index && mixer.tracks.at(*index).mix.muted);
        if (!index) continue;
        track = std::move(compiled.sequence.tracks.at(*index));
        track.instrument = indexOf(tracks.at(*index).at("instrument").get<std::string>());
        automation = std::move(compiled.effects.automation.at(*index));
        delay = compiled.effects.delays.at(*index);
    }
    next.sequence.instruments.clear();
    for (const auto& slot : instruments) next.sequence.instruments.push_back(decodeInstrument(slot.patch));
    settings.automation = next.effects.automation;
    settings.delays = next.effects.delays;
    if (!audio_.setRealtimeMusicScore(next.sequence, std::move(settings))) return false;
    score_ = std::move(next);
    instruments_ = std::move(instruments);
    for (auto i = mixer_.tracks.size(); i < tracks_.current().size(); ++i) {
        const auto& index = tracks_.current()[i];
        mixer_.tracks.push_back(index ? mixer.tracks.at(*index) : TrackMixer{});
    }
    return true;
}

// A full command queue leaves the setting unsubmitted, so the next frame retries it.
void Playback::syncMixer(const Json& project) {
    const auto wanted = decodeMixer(project);
    for (std::size_t i = 0; i < mixer_.tracks.size(); ++i) {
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
    for (std::size_t i = 0; i < instruments_.size(); ++i) {
        auto& playing = instruments_[i];
        const auto current = instruments.find(playing.id);
        if (current == instruments.end() || *current == playing.patch) continue;
        if (!audio_.setRealtimeMusicInstrument(i, decodeInstrument(*current))) return;
        playing.patch = *current;
    }
}

void Playback::stop() {
    live_ = false;
    rendering_ = false;
    playing_ = false;
    tailEnd_.reset();
    problem_.clear();
    audio_.stopMusic();
}

void Playback::update() {
    audio_.update(1.0f / 60.0f);
    if (ready(scoreJob_)) {
        const bool start = std::exchange(rendering_, false);
        try {
            auto media = scoreJob_.get();
            if (start) {
                score_ = std::move(media.score);
                playing_ = audio_.playMusicBuffer(std::move(media.pcm), score_.loop);
                if (!playing_) error_ = "Audio playback could not start.";
            }
        } catch (const std::exception& e) {
            if (start) error_ = e.what();
        }
    }
    // A song that plays once stops after its last echoes.
    const double end = musicLoopBeats(score_.sequence);
    if (!playing_ || !(live_ ? audio_.realtimeMusicEnded() : !score_.loop && beat() >= end)) {
        tailEnd_.reset();
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (!tailEnd_) {
        auto sounding = score_;
        if (live_) {
            sounding.effects.reverb = mixer_.reverb;
            for (std::size_t i = 0; i < sounding.effects.delays.size(); ++i)
                sounding.effects.delays[i] = mixer_.tracks.at(i).delay;
        }
        const auto tail = std::chrono::duration<double>(musicTailSeconds(sounding.sequence, sounding.effects) + .1);
        tailEnd_ = now + std::chrono::duration_cast<std::chrono::steady_clock::duration>(tail);
    }
    if (now >= *tailEnd_) stop();
}

std::uint32_t Playback::noteOn(const MusicInstrument& patch, int pitch, float velocity) {
    return audio_.startLiveNote(patch, pitch, velocity);
}

void Playback::setVolume(int volume) {
    audio_.setMusicVolume(volume);
    audio_.setSfxVolume(volume);
}
double Playback::beat() const {
    if (live_) return audio_.getRealtimeMusicBeat();
    return std::min(audio_.getMusicBufferFrame() * score_.sequence.bpm / (60.0 * synth::kSampleRate),
                    musicLoopBeats(score_.sequence));
}
std::string Playback::takeError() { return std::exchange(error_, {}); }

} // namespace minidaw
