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

constexpr std::uint32_t kBufferFrames = 512;
constexpr float kClickGain = .6f;

Json clickPatch() {
    return {{"envelope", {{"attack", .001}, {"decay", .05}, {"sustain", 0}, {"release", .02}}},
            {"partials", Json::array({Json::array({1, 1})})}};
}

MusicTrack clickTrack(const MusicSequence& song, std::size_t instrument) {
    MusicTrack track;
    track.instrument = instrument;
    track.gain = kClickGain;
    const double beat = 4.0 / song.timeSignature.denominator;
    const double length = musicLoopBeats(song);
    for (int i = 0; i * beat < length - 1e-6; ++i) {
        const bool downbeat = i % song.timeSignature.numerator == 0;
        track.notes.push_back({i * beat, std::min(.1, length - i * beat), downbeat ? 96 : 84,
                               downbeat ? .8f : .45f});
    }
    return track;
}

} // namespace

bool Playback::initialize() { return audio_.initializeWithBufferFrames(kBufferFrames); }

double Playback::latencyBeats() const {
    return kBufferFrames * score_.sequence.bpm / (60.0 * synth::kSampleRate);
}

void Playback::countIn(const Json& project) {
    auto song = compileScore(project).sequence;
    if (scoreJob_.valid()) throw std::runtime_error("Wait for the current render to finish.");
    stop();
    song.loopBeats = musicBeatsPerBar(song.timeSignature);
    song.loopBars = 0;
    song.loopStartBeat = 0;
    song.instruments = {decodeInstrument(clickPatch())};
    song.tracks = {clickTrack(song, 0)};
    RealtimeMusicOptions options;
    options.loop = false;
    if (!audio_.playRealtimeMusic(std::move(song), std::move(options)))
        throw std::runtime_error("Recording needs an audio device.");
    countingIn_ = true;
}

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
    options.delayBeats = score.effects.delayBeats;
    options.ducking = score.effects.ducking;
    for (const auto& track : mixer.tracks) options.muted.push_back(track.mix.muted);
    options.adjustableEffects = true;
    // The metronome is a silent first track of the live score, when there is room for it.
    auto live = score;
    const std::size_t click = live.sequence.tracks.size() < 32 && live.sequence.instruments.size() < 32;
    if (click) {
        const auto instrument = live.sequence.instruments.size();
        live.sequence.instruments.push_back(decodeInstrument(clickPatch()));
        live.sequence.tracks.insert(live.sequence.tracks.begin(), clickTrack(live.sequence, instrument));
        options.muted.insert(options.muted.begin(), true);
        options.delays.insert(options.delays.begin(), synth::DelaySettings{});
        options.automation.insert(options.automation.begin(), MusicTrackAutomation{});
        options.delayBeats.insert(options.delayBeats.begin(), 0.0);
        for (auto& duck : options.ducking) {
            ++duck.track;
            ++duck.source;
        }
        live.effects.delayBeats.insert(live.effects.delayBeats.begin(), 0.0);
        live.effects.ducking = options.ducking;
        live.effects.delays.insert(live.effects.delays.begin(), synth::DelaySettings{});
        live.effects.automation.insert(live.effects.automation.begin(), MusicTrackAutomation{});
    }
    try {
        live_ = audio_.playRealtimeMusic(live.sequence, std::move(options));
    } catch (const std::invalid_argument&) {
        // Scores above the simultaneous-onset limit still support buffered playback.
        live_ = false;
    }
    if (live_) {
        instruments_.clear();
        for (const auto& entry : project.at("instruments").items()) instruments_.push_back({entry.key(), entry.value()});
        if (click) instruments_.push_back({"", clickPatch()});
        first_ = click;
        clickAudible_ = false;
        arrangement_ = project;
        tracks_ = TrackMap(project.at("tracks"));
        mixer_ = std::move(mixer);
        score_ = std::move(live);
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
    syncMetronome();
    syncInstruments(project.at("instruments"));
}

void Playback::syncMetronome() {
    if (first_ && clickAudible_ != metronome_ &&
        audio_.setRealtimeMusicTrackBaseMix(0, {kClickGain, 0.0f, !metronome_}))
        clickAudible_ = metronome_;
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
    next.effects.delayBeats.clear();
    next.effects.ducking.clear();
    next.loop = score_.loop;
    const auto mixer = decodeMixer(project);
    RealtimeScoreSettings settings;
    if (first_) {
        next.sequence.tracks.push_back(clickTrack(next.sequence, indexOf("")));
        next.effects.automation.emplace_back();
        next.effects.delays.emplace_back();
        next.effects.delayBeats.push_back(0);
        settings.muted.push_back(!clickAudible_);
    }
    std::vector<std::size_t> slots(tracks.size()); // Playback slot of each project track.
    for (const auto& index : tracks_.current()) {
        auto& track = next.sequence.tracks.emplace_back();
        auto& automation = next.effects.automation.emplace_back();
        auto& delay = next.effects.delays.emplace_back();
        auto& delayBeats = next.effects.delayBeats.emplace_back();
        settings.muted.push_back(index && mixer.tracks.at(*index).mix.muted);
        if (!index) continue;
        slots.at(*index) = next.sequence.tracks.size() - 1;
        delayBeats = compiled.effects.delayBeats.at(*index);
        track = std::move(compiled.sequence.tracks.at(*index));
        track.instrument = indexOf(tracks.at(*index).at("instrument").get<std::string>());
        automation = std::move(compiled.effects.automation.at(*index));
        delay = compiled.effects.delays.at(*index);
    }
    for (auto duck : compiled.effects.ducking) {
        duck.track = slots.at(duck.track);
        duck.source = slots.at(duck.source);
        next.effects.ducking.push_back(duck);
    }
    next.sequence.instruments.clear();
    for (const auto& slot : instruments) next.sequence.instruments.push_back(decodeInstrument(slot.patch));
    settings.automation = next.effects.automation;
    settings.delays = next.effects.delays;
    settings.delayBeats = next.effects.delayBeats;
    settings.ducking = next.effects.ducking;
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
        auto mix = track.mix;
        if (silenced_.contains(*index)) mix.muted = true;
        if (!same(playing.mix, mix) && audio_.setRealtimeMusicTrackBaseMix(first_ + i, mix))
            playing.mix = mix;
        if ((!same(playing.delay, track.delay) || playing.delayBeats != track.delayBeats) &&
            (track.delayBeats > 0
                 ? audio_.setRealtimeMusicTrackSyncedDelay(first_ + i, track.delay, track.delayBeats)
                 : audio_.setRealtimeMusicTrackDelay(first_ + i, track.delay))) {
            playing.delay = track.delay;
            playing.delayBeats = track.delayBeats;
        }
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
    countingIn_ = false;
    silenced_.clear();
    first_ = 0;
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
            for (std::size_t i = 0; i < mixer_.tracks.size(); ++i) {
                sounding.effects.delays.at(first_ + i) = mixer_.tracks[i].delay;
                sounding.effects.delayBeats.at(first_ + i) = mixer_.tracks[i].delayBeats;
            }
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
