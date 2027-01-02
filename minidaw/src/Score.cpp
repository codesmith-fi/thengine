#include "Project.h"

#include <algorithm>
#include <array>
#include <limits>
#include <map>
#include <stdexcept>
#include <vector>

namespace minidaw {
namespace {

using namespace thengine::audio;

[[noreturn]] void reject(const std::string& path, const char* reason) {
    throw std::invalid_argument(path + ": " + reason);
}

double number(const Json& value, const std::string& path, double low, double high) {
    if (!value.is_number()) reject(path, "expected a number");
    const double result = value.get<double>();
    if (!(result >= low && result <= high)) reject(path, "number out of range");
    return result;
}

int integer(const Json& value, const std::string& path, int low, int high) {
    if (!value.is_number_integer()) reject(path, "expected an integer");
    return static_cast<int>(number(value, path, low, high));
}

void validateList(const Json& value, const std::string& path, std::size_t max) {
    if (!value.is_array() || value.empty() || value.size() > max) reject(path, "invalid list size");
}

float setting(const Json& object, const std::string& path, const char* key,
              double low, double high, float defaultValue = 0.0f) {
    const auto value = object.find(key);
    if (value == object.end()) return defaultValue;
    return static_cast<float>(number(*value, path + "." + key, low, high));
}

synth::Adsr envelope(const Json& json, const std::string& path) {
    return {.attack = setting(json, path, "attack", .001, 10),
            .decay = setting(json, path, "decay", 0, 10),
            .sustain = setting(json, path, "sustain", 0, 1),
            .release = setting(json, path, "release", .001, 10),
            .delay = setting(json, path, "delay", 0, 10)};
}

MusicWaveform waveform(const Json& value, const std::string& path) {
    if (value == "sine") return MusicWaveform::Sine;
    if (value == "triangle") return MusicWaveform::Triangle;
    if (value == "saw") return MusicWaveform::Saw;
    if (value == "pulse") return MusicWaveform::Pulse;
    if (value == "noise") return MusicWaveform::Noise;
    reject(path, "expected sine, triangle, saw, pulse or noise");
}

MusicPartial waveformSource(const Json& json, const std::string& path) {
    const auto shape = waveform(json.at("waveform"), path + ".waveform");
    // Filtered noise is much quieter than a pitched wave, so it may be raised.
    return {.ratio = setting(json, path, "ratio", .1, 16, 1),
            .gain = setting(json, path, "gain", 0, shape == MusicWaveform::Noise ? 4 : 1),
            .waveform = shape,
            .pulseWidth = setting(json, path, "pulseWidth", .01, .99, .5f)};
}

MusicOscillator oscillator(const Json& json, const std::string& path) {
    MusicOscillator result{
        .partial = waveformSource(json, path),
        .detuneCents = setting(json, path, "detuneCents", -100, 100)};
    result.pwmHz = setting(json, path, "pwmHz", .01, 30, 2);
    result.pwmDepth = setting(json, path, "pwmDepth", 0, .49);
    if (const auto route = json.find("filterRouting"); route != json.end()) {
        result.filterRouting = {route->value("enabled", true), route->value("resonance", true),
            route->value("keyTrack", true), route->value("velocityCutoff", true),
            route->value("velocityResonance", true), route->value("lfo", true)};
    }
    if (const auto vibrato = json.find("vibrato"); vibrato != json.end()) {
        const auto vibratoPath = path + ".vibrato";
        result.vibrato = MusicVibrato{
            .waveform = waveform(vibrato->value("waveform", Json("sine")), vibratoPath + ".waveform"),
            .rateHz = setting(*vibrato, vibratoPath, "rateHz", .01, 30),
            .depthCents = setting(*vibrato, vibratoPath, "depthCents", 0, 200),
            .pulseWidth = setting(*vibrato, vibratoPath, "pulseWidth", .01, .99, .5f)};
    }
    return result;
}

MusicOscillators oscillators(const Json& json, const std::string& path) {
    MusicOscillators result{.a = oscillator(json.at("a"), path + ".a")};
    if (const auto b = json.find("b"); b != json.end()) {
        result.b = oscillator(*b, path + ".b");
        result.bEnabled = true;
    }
    if (const auto env = json.find("bEnvelope"); env != json.end()) {
        result.bEnvelope = envelope(*env, path + ".bEnvelope");
    }
    result.hardSync = json.value("hardSync", false);
    result.ringMod = json.value("ringMod", false);
    result.bVelocityAmount = setting(json, path, "bVelocityAmount", 0, 1);
    return result;
}

synth::VoiceFilterSettings voiceFilter(const Json& json, const std::string& path) {
    if (!json.is_object()) reject(path, "expected filter settings");
    const auto cutoff = [&](const char* key) {
        const float hz = setting(json, path, key, 0, 20000);
        if (hz > 0.0f && hz < 20.0f) reject(path + "." + key, "expected zero or at least 20 Hz");
        return hz;
    };
    const synth::VoiceFilterSettings filter{cutoff("highPassHz"), cutoff("lowPassHz"),
                                           cutoff("lowPassPeakHz"), cutoff("highPassPeakHz"),
                                           setting(json, path, "resonance", 0, 1),
                                           setting(json, path, "keyTrack", -1, 1),
                                           setting(json, path, "velocityOctaves", -4, 4),
                                           setting(json, path, "velocityResonance", -1, 1),
                                           setting(json, path, "lfoHz", .01, 30, 2),
                                           setting(json, path, "lfoOctaves", 0, 4),
                                           cutoff("bandPassHz"), cutoff("bandPassPeakHz")};
    if (filter.bandPassPeakHz && !filter.bandPassHz) reject(path + ".bandPassPeakHz", "requires bandPassHz");
    if (filter.lowPassPeakHz && !filter.lowPassHz) reject(path + ".lowPassPeakHz", "requires lowPassHz");
    if (filter.highPassPeakHz && !filter.highPassHz) reject(path + ".highPassPeakHz", "requires highPassHz");
    return filter;
}

MusicInstrument parseInstrument(const Json& json, const std::string& path) {
    MusicInstrument result;
    result.envelope = envelope(json.at("envelope"), path + ".envelope");
    const auto partials = json.find("partials");
    const auto pair = json.find("oscillators");
    if ((partials == json.end()) == (pair == json.end())) reject(path, "expected either partials or oscillators");
    if (pair != json.end()) {
        result.oscillators = oscillators(*pair, path + ".oscillators");
    } else {
        const auto partialsPath = path + ".partials";
        validateList(*partials, partialsPath, 8);
        result.partials.clear();
        for (const auto& partial : *partials) {
            const auto entry = partialsPath + "[" + std::to_string(result.partials.size()) + "]";
            if (partial.is_object()) {
                result.partials.push_back(waveformSource(partial, entry));
            } else {
                if (!partial.is_array() || partial.size() != 2) {
                    reject(entry, "expected [ratio, gain] or a waveform object");
                }
                result.partials.push_back({static_cast<float>(number(partial[0], entry + "[0]", .1, 16)),
                                           static_cast<float>(number(partial[1], entry + "[1]", 0, 1))});
            }
        }
    }
    if (const auto filter = json.find("filter"); filter != json.end()) {
        result.filter = voiceFilter(*filter, path + ".filter");
    }
    if (const auto env = json.find("filterEnvelope"); env != json.end()) {
        result.filterEnvelope = envelope(*env, path + ".filterEnvelope");
    }
    if (const auto pitch = json.find("pitchSequencer"); pitch != json.end()) {
        try {
            result.pitchSequencer = parseMusicPitchSequencer(pitch->dump());
        } catch (const std::invalid_argument& error) {
            reject(path + ".pitchSequencer", error.what());
        }
    }
    if (const auto glide = json.find("portamento"); glide != json.end()) {
        result.portamento = {.enabled = glide->value("enabled", false),
                             .seconds = setting(*glide, path + ".portamento", "seconds", .001, 2, .08f)};
    }
    return result;
}

synth::ReverbSettings reverb(const Json& json) {
    const std::string path = ".reverb";
    return {.size = setting(json, path, "size", .5, 2, 1),
            .decaySeconds = setting(json, path, "decaySeconds", .2, 8, 2),
            .dampingHz = setting(json, path, "dampingHz", 20, 20000, 4200),
            .wet = setting(json, path, "wet", 0, 1)};
}

using Lane = std::map<double, MusicMixPoint>;

void compileLane(Lane& points, const Json& lane, double start, double length,
                 float base, float minValue, float maxValue, bool mixer) {
    double previous = -1;
    const auto& keys = lane.at("points");
    if (keys.empty()) return;
    if (keys.size() > 4096) reject("automation", "too many points");
    for (const auto& key : keys) {
        const double offset = number(key.at(0), "automation beat", 0, length);
        if (offset >= length || offset <= previous)
            reject("automation", "points must be ordered within the pattern");
        previous = offset;
        const float value = static_cast<float>(number(key.at(1), "automation value", minValue, maxValue));
        points[start + offset] = {start + offset, value, key.at(2).get<bool>()};
    }
    points.at(start + previous).linearToNext = false;
    // The mixer can move during playback, so a mixer lane refers to its current setting.
    points[start + length] = {start + length, base, false, mixer};
}

void copyLane(const Lane& source, std::vector<MusicMixPoint>& target) {
    for (const auto& [beat, point] : source) target.push_back(point);
}

AutomationTarget soundTarget(const char* id, const char* label, const char* format, MusicParameter parameter) {
    const auto range = musicParameterRange(parameter);
    return {id, label, format, range.minimum, range.maximum, parameter};
}

float trackGain(const Json& track) { return static_cast<float>(number(track.at("gain"), "track gain", 0, 1)); }
float trackPan(const Json& track) { return static_cast<float>(number(track.at("pan"), "track pan", -1, 1)); }

bool anySolo(const Json& tracks) {
    return std::ranges::any_of(tracks, [](const Json& t) { return t.value("solo", false); });
}
bool silenced(const Json& track, bool solo) {
    return track.value("mute", false) || (solo && !track.value("solo", false));
}

synth::DelaySettings trackDelay(const Json& track) {
    const auto echo = track.find("delay");
    if (echo == track.end()) return {};
    return {.seconds = setting(*echo, "delay", "seconds", .005, 2, .35f),
            .feedback = setting(*echo, "delay", "feedback", 0, .8, .25f),
            .wet = setting(*echo, "delay", "wet", 0, 1)};
}

double trackDelayBeats(const Json& track) {
    const auto echo = track.find("delay");
    if (echo == track.end()) return 0;
    const auto beats = echo->find("beats");
    return beats == echo->end() ? 0 : number(*beats, "delay.beats", 0, 1500);
}

std::optional<MusicDucking> trackDucking(const Json& track, std::size_t index, std::size_t count) {
    const auto duck = track.find("ducking");
    if (duck == track.end()) return {};
    if (!duck->is_object() || !duck->contains("source")) reject("ducking", "expected a source track");
    return MusicDucking{
        .track = index,
        .source = static_cast<std::size_t>(
            integer(duck->at("source"), "ducking.source", 0, static_cast<int>(count) - 1)),
        .depth = setting(*duck, "ducking", "depth", 0, 1, .6f),
        .attackSeconds = setting(*duck, "ducking", "attack", .001, .5, .005f),
        .releaseSeconds = setting(*duck, "ducking", "release", .01, 2, .2f)};
}

// Ducking names another track by index, so it changes when a different track goes.
bool sameTrack(const Json& a, const Json& b) {
    if (a == b) return true;
    if (!a.contains("ducking") && !b.contains("ducking")) return false;
    auto left = a, right = b;
    left.erase("ducking");
    right.erase("ducking");
    return left == right;
}

} // namespace

std::span<const AutomationTarget> automationTargets() {
    static const std::array targets{
        AutomationTarget{"gain", "Gain", "%.2f", 0, 1, {}},
        AutomationTarget{"pan", "Pan", "%+.2f", -1, 1, {}},
        soundTarget("pitch", "Pitch", "%+.1f semitones", MusicParameter::Pitch),
        soundTarget("cutoff", "Filter cutoff", "%+.2f octaves", MusicParameter::FilterCutoff),
        soundTarget("resonance", "Filter resonance", "%+.2f", MusicParameter::FilterResonance),
        soundTarget("pulseWidth", "Pulse width", "%+.2f", MusicParameter::PulseWidth),
        soundTarget("vibrato", "Vibrato depth", "x%.2f", MusicParameter::VibratoDepth),
        soundTarget("levelB", "Oscillator B level", "x%.2f", MusicParameter::OscillatorBLevel)};
    return targets;
}

const AutomationTarget* findAutomationTarget(std::string_view id) {
    const auto targets = automationTargets();
    const auto found = std::ranges::find(targets, id, [](const auto& target) { return std::string_view(target.id); });
    return found == targets.end() ? nullptr : &*found;
}

thengine::audio::MusicInstrument decodeInstrument(const Json& patch) {
    return parseInstrument(patch, "instrument");
}

Score compileScore(const Json& project, bool audition) {
    if (project.at("formatVersion") != 1) reject("project", "unsupported formatVersion");
    Score result;
    result.loop = loops(project);
    auto& song = result.sequence;
    song.bpm = number(project.at("bpm"), "bpm", 20, 300);
    song.loopBeats = number(project.at("loopBeats"), "loopBeats", .05, 1500);
    if (const auto meter = project.find("timeSignature"); meter != project.end()) {
        song.timeSignature = {integer(meter->at("numerator"), "numerator", 1, 32),
                              integer(meter->at("denominator"), "denominator", 2, 16)};
    }
    if (const auto bars = project.find("loopBars"); bars != project.end())
        song.loopBars = static_cast<unsigned>(integer(*bars, "loopBars", 0, 1000));
    const double cycle = musicLoopBeats(song);
    if (!(cycle * 60 / song.bpm >= .05 && cycle * 60 / song.bpm <= 300))
        reject("loop", "duration must be from 0.05 seconds to 5 minutes");
    (void)integer(project.at("volume"), "volume", 0, 100);
    if (const auto room = project.find("reverb"); room != project.end()) result.effects.reverb = reverb(*room);
    if (const auto seed = project.find("noiseSeed"); seed != project.end()) {
        if (!seed->is_number_integer()) reject("noiseSeed", "expected an unsigned 32-bit integer");
        result.effects.noiseSeed = static_cast<std::uint32_t>(
            number(*seed, "noiseSeed", 0, std::numeric_limits<std::uint32_t>::max()));
    }

    const auto& patches = project.at("instruments");
    if (!patches.is_object() || patches.empty() || patches.size() > 32)
        reject("instruments", "expected 1 to 32 named patches");
    std::vector<std::string> instrumentIds;
    for (const auto& item : patches.items()) {
        instrumentIds.push_back(item.key());
        song.instruments.push_back(parseInstrument(item.value(), item.key()));
    }

    const auto& patterns = project.at("patterns");
    if (!patterns.is_object()) reject("patterns", "expected named patterns");
    const auto& tracks = project.at("tracks");
    if (!tracks.is_array() || tracks.size() > 32) reject("tracks", "expected up to 32 tracks");
    const bool solo = audition && anySolo(tracks);
    std::size_t noteCount = 0;
    for (const auto& track : tracks) {
        const auto id = std::ranges::find(instrumentIds, track.at("instrument").get<std::string>());
        if (id == instrumentIds.end()) reject("track", "unknown instrument");
        MusicTrack typed;
        typed.instrument = static_cast<std::size_t>(id - instrumentIds.begin());
        typed.gain = trackGain(track);
        typed.pan = trackPan(track);
        const auto& clips = track.at("clips");
        if (!clips.is_array() || clips.size() > 4096) reject("clips", "expected up to 4096 clips per track");
        std::vector<std::pair<double, const Json*>> ordered;
        for (const auto& clip : clips) {
            const auto start = number(clip.at("beat"), "clip beat", 0, cycle);
            const auto& pattern = patterns.at(clip.at("pattern").get<std::string>());
            const auto length = number(pattern.at("length"), "pattern length", .001, cycle);
            if (start >= cycle || length > cycle - start + 1e-8)
                reject("clip", "pattern must fit inside the loop");
            const auto& notes = pattern.at("notes");
            if (!notes.is_array() || notes.size() > 4096 - noteCount)
                reject("notes", "expected up to 4096 notes in the arrangement");
            noteCount += notes.size();
            for (const auto& note : notes) {
                if (!note.is_array() || note.size() != 4) reject("note", "expected [beat, duration, pitch, velocity]");
                const auto onset = number(note[0], "note beat", 0, length);
                if (onset >= length) reject("note", "onset must precede the pattern end");
                typed.notes.push_back({start + onset, number(note[1], "note duration", song.bpm / (60 * 48000), cycle),
                    integer(note[2], "note pitch", 0, 127),
                    static_cast<float>(number(note[3], "note velocity", 0, 1))});
            }
            ordered.emplace_back(start, &pattern);
        }
        const bool muted = audition && silenced(track, solo);
        if (muted) typed.gain = 0;
        auto& automation = result.effects.automation.emplace_back();
        std::ranges::sort(ordered, {}, &std::pair<double, const Json*>::first);
        struct TargetLane {
            Lane points;
            double end = -1;
        };
        std::map<const AutomationTarget*, TargetLane> compiled;
        for (const auto& [start, pattern] : ordered) {
            if (!pattern->contains("automation")) continue;
            const auto length = pattern->at("length").get<double>();
            for (const auto& lane : pattern->at("automation")) {
                if (lane.at("points").empty()) continue;
                const auto* target = findAutomationTarget(lane.at("target").get<std::string>());
                if (!target) continue;
                auto& output = compiled[target];
                if (start < output.end) reject(target->label, "overlapping automation lanes");
                output.end = start + length;
                // Each clip hands the parameter back to the track or instrument at its end.
                const float base = target->parameter ? musicParameterRange(*target->parameter).neutral
                    : std::string_view(target->id) == "pan" ? typed.pan : typed.gain;
                if (!muted)
                    compileLane(output.points, lane, start, length, base, target->minimum, target->maximum,
                                !target->parameter);
            }
        }
        for (const auto& [target, lane] : compiled) {
            if (lane.points.empty()) continue;
            if (target->parameter) {
                auto& output = automation.parameters.emplace_back();
                output.parameter = *target->parameter;
                copyLane(lane.points, output.points);
            } else {
                copyLane(lane.points, std::string_view(target->id) == "pan" ? automation.pan : automation.gain);
            }
        }
        result.effects.delays.push_back(trackDelay(track));
        result.effects.delayBeats.push_back(trackDelayBeats(track));
        if (const auto duck = trackDucking(track, song.tracks.size(), tracks.size()))
            result.effects.ducking.push_back(*duck);
        song.tracks.push_back(std::move(typed));
    }
    song.loopStartBeat = loopStartBeats(project);
    return result;
}

bool loops(const Json& project) {
    const auto loop = project.find("loop");
    if (loop == project.end()) return true;
    if (!loop->is_boolean()) reject("loop", "expected true or false");
    return loop->get<bool>();
}

double loopStartBeats(const Json& project) {
    const auto start = project.find("loopStartBeat");
    if (start == project.end()) return 0;
    const double beat = number(*start, "loopStartBeat", 0, 1500);
    MusicSequence song;
    if (const auto meter = project.find("timeSignature"); meter != project.end())
        song.timeSignature = {meter->value("numerator", 4), meter->value("denominator", 4)};
    song.loopBars = project.value("loopBars", 0u);
    song.loopBeats = project.at("loopBeats").get<double>();
    // The repeated part has to be at least 50 ms long.
    return (musicLoopBeats(song) - beat) * 60 / project.at("bpm").get<double>() >= .05 ? beat : 0;
}

bool sameArrangement(const Json& a, const Json& b) {
    const auto same = [](const Json& x, const Json& y, const char* key) {
        const auto left = x.find(key), right = y.find(key);
        if (left == x.end() || right == y.end()) return (left == x.end()) == (right == y.end());
        return *left == *right;
    };
    for (const char* key : {"bpm", "loopBeats", "loopBars", "timeSignature", "loopStartBeat", "patterns"})
        if (!same(a, b, key)) return false;
    return std::ranges::equal(a.at("tracks"), b.at("tracks"), [&](const Json& x, const Json& y) {
        return same(x, y, "instrument") && same(x, y, "clips") && same(x, y, "ducking");
    });
}

MixerSettings decodeMixer(const Json& project) {
    MixerSettings result;
    const auto& tracks = project.at("tracks");
    const bool solo = anySolo(tracks);
    for (const auto& track : tracks)
        result.tracks.push_back({{trackGain(track), trackPan(track), silenced(track, solo)}, trackDelay(track),
                                 trackDelayBeats(track)});
    if (const auto room = project.find("reverb"); room != project.end()) result.reverb = reverb(*room);
    return result;
}

TrackMap::TrackMap(const Json& tracks) : tracks_(tracks), removed_(tracks.size()) {
    for (std::size_t i = 0; i < tracks.size(); ++i) current_.emplace_back(i);
}

void TrackMap::follow(const Json& tracks) {
    if (tracks == tracks_) return;
    const auto firstDifference = [&] {
        std::size_t i = 0;
        while (i < tracks.size() && i < tracks_.size() && sameTrack(tracks.at(i), tracks_.at(i))) ++i;
        return i;
    };
    while (tracks_.size() > tracks.size()) {
        const auto gone = firstDifference();
        for (std::size_t i = 0; i < current_.size(); ++i) {
            auto& index = current_[i];
            if (index == gone) {
                removed_[i] = tracks_.at(gone);
                index.reset();
            } else if (index && *index > gone) {
                --*index;
            }
        }
        tracks_.erase(gone);
    }
    while (tracks_.size() < tracks.size()) {
        const auto added = firstDifference();
        for (auto& index : current_)
            if (index && *index >= added) ++*index;
        std::size_t slot = 0;
        while (slot < current_.size() && (current_[slot] || !sameTrack(removed_[slot], tracks.at(added)))) ++slot;
        if (slot == 32) slot = static_cast<std::size_t>(std::ranges::find_if(current_, [](const auto& index) { return !index; }) - current_.begin());
        if (slot == current_.size()) {
            current_.emplace_back();
            removed_.emplace_back();
        }
        current_[slot] = added;
        tracks_.insert(tracks_.begin() + static_cast<std::ptrdiff_t>(added), tracks.at(added));
    }
    tracks_ = tracks;
}

} // namespace minidaw
