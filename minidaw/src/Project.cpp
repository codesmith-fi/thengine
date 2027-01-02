#include "Project.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <vector>

namespace minidaw {
namespace {

Json defaultPatch() {
    return {{"envelope", {{"attack", .015}, {"decay", .2}, {"sustain", .65}, {"release", .18}}},
            {"partials", Json::array({Json::array({1, .6})})}};
}

double cycleBeats(const Json& project) {
    const auto meter = project.value("timeSignature", Json::object());
    const auto bars = project.value("loopBars", 0u);
    return bars ? bars * thengine::audio::musicBeatsPerBar(
        {meter.value("numerator", 4), meter.value("denominator", 4)}) : project.at("loopBeats").get<double>();
}

Json tracksForExport(const Json& project) {
    Json result = Json::array();
    const auto& tracks = project.at("tracks");
    const auto& patterns = project.at("patterns");
    const bool solo = std::ranges::any_of(tracks, [](const Json& t) { return t.value("solo", false); });
    for (const auto& track : tracks) {
        if (track.contains("delay") && track.at("delay").value("wet", 0.0) != 0.0)
            throw std::invalid_argument("Emberborn export cannot include track delay.");
        Json notes = Json::array();
        for (const auto& clip : track.at("clips")) {
            const auto& pattern = patterns.at(clip.at("pattern").get<std::string>());
            const auto automation = pattern.find("automation");
            if (automation != pattern.end() && std::ranges::any_of(*automation, [](const Json& lane) {
                return !lane.at("points").empty();
            })) throw std::invalid_argument("Emberborn export cannot include pattern automation.");
            for (auto note : pattern.at("notes")) {
                note.at(0) = note.at(0).get<double>() + clip.at("beat").get<double>();
                notes.push_back(std::move(note));
            }
        }
        if (!notes.empty()) {
            if (track.contains("ducking") && track.at("ducking").value("depth", .6) != 0.0)
                throw std::invalid_argument("Emberborn export cannot include ducking.");
            const auto gain = track.value("mute", false) || (solo && !track.value("solo", false))
                ? Json(0.0) : track.at("gain");
            result.push_back({{"instrument", track.at("instrument")}, {"gain", gain},
                              {"pan", track.at("pan")}, {"notes", std::move(notes)}});
        }
    }
    if (result.empty()) throw std::invalid_argument("Add notes before exporting an Emberborn soundtrack.");
    return result;
}

// Noise may be louder in miniDAW than the game's loader accepts.
bool loudNoise(const Json& patch) {
    const auto loud = [](const Json& source) {
        return source.is_object() && source.value("waveform", "") == std::string("noise") &&
               source.value("gain", 0.0) > 1;
    };
    if (patch.contains("partials") && std::ranges::any_of(patch.at("partials"), loud)) return true;
    if (!patch.contains("oscillators")) return false;
    const auto& pair = patch.at("oscillators");
    return (pair.contains("a") && loud(pair.at("a"))) || (pair.contains("b") && loud(pair.at("b")));
}

Json filterFields(const Json& object, std::initializer_list<const char*> supported) {
    Json result = Json::object();
    for (const auto* key : supported)
        if (object.contains(key)) result[key] = object.at(key);
    return result;
}

} // namespace

std::string nextId(const Json& objects, const std::string& prefix) {
    for (unsigned n = 1; ; ++n) {
        auto id = prefix + std::to_string(n);
        if (!objects.contains(id)) return id;
    }
}

namespace {

std::string cleanName(const std::string& name) {
    const auto first = name.find_first_not_of(" \t");
    if (first == std::string::npos) throw std::invalid_argument("Enter a name.");
    auto trimmed = name.substr(first, name.find_last_not_of(" \t") - first + 1);
    if (trimmed.size() > 64) throw std::invalid_argument("The name can be up to 64 bytes long.");
    return trimmed;
}

void checkNewName(const Json& instruments, const std::string& to) {
    if (to.find_first_not_of(' ') == std::string::npos) throw std::invalid_argument("Enter an instrument name.");
    // '#' is markup in the labels and window titles of the UI.
    if (to.size() > 64 || to.find('#') != std::string::npos)
        throw std::invalid_argument("Use at most 64 bytes and no # in an instrument name.");
    if (instruments.contains(to)) throw std::invalid_argument("An instrument is already named " + to + ".");
}

} // namespace

void renameInstrument(Json& project, const std::string& from, const std::string& to) {
    auto& instruments = project.at("instruments");
    if (from == to) return;
    checkNewName(instruments, to);
    auto patch = instruments.at(from);
    instruments.erase(from);
    instruments[to] = std::move(patch);
    for (auto& track : project.at("tracks"))
        if (track.at("instrument") == from) track["instrument"] = to;
}

void saveInstrumentAs(Json& project, const std::string& from, const std::string& to, Json original) {
    auto& instruments = project.at("instruments");
    checkNewName(instruments, to);
    auto copy = instruments.at(from);
    instruments.at(from) = std::move(original);
    instruments[to] = std::move(copy);
}

std::string addPattern(Json& project, double length) {
    auto& patterns = project.at("patterns");
    const auto id = nextId(patterns, "pattern-");
    patterns[id] = {{"length", length}, {"notes", Json::array()}, {"automation", Json::array()}};
    return id;
}

void addTrack(Json& project) {
    auto& tracks = project.at("tracks");
    if (tracks.size() >= 32) throw std::invalid_argument("A project can contain up to 32 tracks.");
    const auto id = addPattern(project, std::min(4.0, cycleBeats(project)));
    const auto& instruments = project.at("instruments");
    if (instruments.empty()) throw std::invalid_argument("Create an instrument before adding a track.");
    tracks.push_back({{"name", "Track " + std::to_string(tracks.size() + 1)},
                      {"instrument", instruments.begin().key()}, {"gain", .6}, {"pan", 0.0},
                      {"clips", Json::array({{{"pattern", id}, {"beat", 0.0}}})}});
}

Json newProject() {
    Json result = {{"formatVersion", 1}, {"bpm", 120}, {"loopBeats", 16}, {"volume", 65},
                   {"timeSignature", {{"numerator", 4}, {"denominator", 4}}},
                   {"instruments", {{"sine", defaultPatch()}}}, {"patterns", Json::object()},
                   {"tracks", Json::array()}};
    addTrack(result);
    return result;
}

Json importSoundtrack(Json source) {
    if (source.at("schemaVersion") != 1) throw std::invalid_argument("Unsupported soundtrack version.");
    source.erase("schemaVersion");
    source["formatVersion"] = 1;
    source["patterns"] = Json::object();
    const double length = source.at("loopBeats").get<double>();
    for (auto& track : source.at("tracks")) {
        const auto id = addPattern(source, length);
        source.at("patterns").at(id).at("notes") = std::move(track.at("notes"));
        track.erase("notes");
        track["clips"] = Json::array({{{"pattern", id}, {"beat", 0.0}}});
    }
    (void)compileScore(source);
    return source;
}

Json exportSoundtrack(const Json& project) {
    auto result = filterFields(project, {"bpm", "loopBeats", "volume", "reverb", "noiseSeed"});
    result["schemaVersion"] = 1;
    result["loopBeats"] = cycleBeats(project);
    // Only a song that plays once needs the field, so looping songs keep the original format.
    if (!loops(project)) result["loop"] = false;
    else if (loopStartBeats(project) > 0)
        throw std::invalid_argument("Emberborn export cannot include a loop start.");
    result["tracks"] = tracksForExport(project);
    result["instruments"] = Json::object();
    for (const auto& entry : project.at("instruments").items()) {
        const auto& patch = entry.value();
        if (loudNoise(patch))
            throw std::invalid_argument("Emberborn export cannot include noise louder than 1.");
        if (patch.contains("portamento") && patch.at("portamento").value("enabled", false))
            throw std::invalid_argument("Emberborn export cannot include portamento.");
        if (patch.contains("filter")) {
            for (const char* key : {"bandPassHz", "resonance", "keyTrack", "velocityOctaves", "velocityResonance", "lfoOctaves"})
                if (patch.at("filter").value(key, 0.f) != 0)
                    throw std::invalid_argument("Emberborn export cannot include band-pass, resonance or filter modulation.");
        }
        auto exported = filterFields(patch, {"envelope", "oscillators", "partials", "filter",
                                             "filterEnvelope", "pitchSequencer"});
        if (exported.contains("filter"))
            for (const char* key : {"bandPassHz", "bandPassPeakHz", "resonance", "keyTrack", "velocityOctaves", "velocityResonance", "lfoOctaves", "lfoHz"})
                exported["filter"].erase(key);
        if (exported.contains("oscillators")) {
            exported.erase("partials");
            auto& pair = exported["oscillators"];
            if (pair.contains("b") && (pair.value("hardSync", false) || pair.value("ringMod", false)))
                throw std::invalid_argument("Emberborn export cannot include hard sync or ring modulation.");
            pair.erase("hardSync");
            pair.erase("ringMod");
            for (const char* key : {"a", "b"}) {
                if (!pair.contains(key)) continue;
                if (pair[key].value("pwmDepth", 0.f) > 0 && pair[key].at("waveform") == "pulse")
                    throw std::invalid_argument("Emberborn export cannot include pulse-width modulation.");
                pair[key].erase("pwmDepth");
                pair[key].erase("pwmHz");
                if (!pair[key].contains("filterRouting")) continue;
                if (patch.contains("filter") && !pair[key]["filterRouting"].value("enabled", true))
                    throw std::invalid_argument("Emberborn export cannot bypass individual oscillator filters.");
                pair[key].erase("filterRouting");
            }
        }
        result["instruments"][entry.key()] = std::move(exported);
    }
    return result;
}

Json copyTrack(const Json& project, std::size_t track) {
    const auto& source = project.at("tracks").at(track);
    Json patterns = Json::object();
    for (const auto& clip : source.at("clips")) {
        const auto id = clip.at("pattern").get<std::string>();
        patterns[id] = project.at("patterns").at(id);
    }
    return {{"track", source}, {"patterns", std::move(patterns)},
            {"instrument", project.at("instruments").at(source.at("instrument").get<std::string>())}};
}

void forgetTrack(Json& track, std::size_t removed) {
    const auto duck = track.find("ducking");
    if (duck == track.end() || !duck->is_object()) return;
    const auto source = duck->find("source");
    if (source == duck->end() || !source->is_number_integer()) return;
    const auto index = source->get<std::size_t>();
    if (index == removed) track.erase(duck);
    else if (index > removed) *source = index - 1;
}

void removeTrack(Json& project, std::size_t track) {
    auto& tracks = project.at("tracks");
    tracks.erase(tracks.begin() + static_cast<std::ptrdiff_t>(track));
    for (auto& other : tracks) forgetTrack(other, track);
}

std::size_t pasteTrack(Json& project, const Json& clipboard) {
    auto& tracks = project.at("tracks");
    auto& patterns = project.at("patterns");
    auto& instruments = project.at("instruments");
    if (tracks.size() >= 32 || instruments.size() >= 32)
        throw std::invalid_argument("There is no room for an independent track copy.");
    auto track = clipboard.at("track");
    const auto patchId = nextId(instruments, "instrument-");
    instruments[patchId] = clipboard.at("instrument");
    track["instrument"] = patchId;
    track["name"] = track.value("name", std::string("Track")) + " Copy";
    Json ids = Json::object();
    for (const auto& item : clipboard.at("patterns").items()) {
        const auto id = nextId(patterns, "pattern-");
        patterns[id] = item.value();
        ids[item.key()] = id;
    }
    for (auto& clip : track.at("clips")) clip["pattern"] = ids.at(clip.at("pattern").get<std::string>());
    // The source of the copied ducking may not exist here.
    if (track.contains("ducking") && track.at("ducking").value("source", std::size_t{0}) >= tracks.size())
        track.erase("ducking");
    tracks.push_back(std::move(track));
    return tracks.size() - 1;
}

std::string trackName(const Json& track) {
    return track.value("name", track.at("instrument").get<std::string>());
}

std::size_t duplicateTrack(Json& project, std::size_t track) {
    const auto base = trackName(project.at("tracks").at(track)) + " - copy";
    const auto copy = pasteTrack(project, copyTrack(project, track));
    auto& tracks = project.at("tracks");
    const auto taken = [&](const std::string& name) {
        return std::any_of(tracks.begin(), tracks.begin() + static_cast<std::ptrdiff_t>(copy),
                                   [&](const Json& other) { return trackName(other) == name; });
    };
    auto name = base;
    for (int number = 2; taken(name); ++number) name = base + " " + std::to_string(number);
    tracks.at(copy)["name"] = name;
    return copy;
}

void renameTrack(Json& project, std::size_t track, const std::string& name) {
    const auto cleaned = cleanName(name);
    project.at("tracks").at(track)["name"] = cleaned;
}

std::size_t placePattern(Json& project, std::size_t track, const std::string& id, double beat) {
    const auto& pattern = project.at("patterns").at(id);
    if (!(beat >= 0 && beat + pattern.at("length").get<double>() <= cycleBeats(project) + 1e-8))
        throw std::invalid_argument("The pattern does not fit inside the loop at this beat.");
    auto& clips = project.at("tracks").at(track).at("clips");
    clips.push_back({{"pattern", id}, {"beat", beat}});
    return clips.size() - 1;
}

std::size_t pastePattern(Json& project, std::size_t track, const Json& pattern, double beat) {
    auto& patterns = project.at("patterns");
    const auto id = nextId(patterns, "pattern-");
    patterns[id] = pattern;
    try {
        return placePattern(project, track, id, beat);
    } catch (...) {
        patterns.erase(id);
        throw;
    }
}

std::string duplicatePattern(Json& project, const std::string& id) {
    auto& patterns = project.at("patterns");
    auto copy = patterns.at(id);
    const auto base = id + " - copy";
    auto name = base;
    for (int number = 2; patterns.contains(name); ++number) name = base + " " + std::to_string(number);
    patterns[name] = std::move(copy);
    return name;
}

std::string renamePattern(Json& project, const std::string& from, const std::string& to) {
    auto& patterns = project.at("patterns");
    auto pattern = patterns.at(from);
    const auto name = cleanName(to);
    if (name == from) return name;
    if (name.find('#') != std::string::npos) throw std::invalid_argument("A pattern name cannot contain '#'.");
    if (patterns.contains(name)) throw std::invalid_argument("Another pattern has that name.");
    patterns.erase(from);
    patterns[name] = std::move(pattern);
    for (auto& track : project.at("tracks"))
        for (auto& clip : track.at("clips"))
            if (clip.at("pattern") == from) clip["pattern"] = name;
    return name;
}

void removePattern(Json& project, const std::string& id) {
    for (auto& track : project.at("tracks")) {
        auto& clips = track.at("clips");
        for (auto clip = clips.begin(); clip != clips.end();)
            clip = clip->at("pattern") == id ? clips.erase(clip) : std::next(clip);
    }
    project.at("patterns").erase(id);
}

std::string makeUnique(Json& project, std::size_t track, std::size_t clip) {
    auto& patterns = project.at("patterns");
    auto& instance = project.at("tracks").at(track).at("clips").at(clip);
    auto copy = patterns.at(instance.at("pattern").get<std::string>());
    const auto id = nextId(patterns, "pattern-");
    patterns[id] = std::move(copy);
    instance["pattern"] = id;
    return id;
}

Json readDocument(const std::filesystem::path& path) {
    std::ifstream input(path);
    if (!input) throw std::runtime_error("Cannot open " + path.string());
    return Json::parse(input);
}

void writeDocument(const std::filesystem::path& path, const Json& document) {
    auto temporary = path;
    temporary += ".tmp";
    {
        std::ofstream out(temporary, std::ios::trunc);
        if (!out) throw std::runtime_error("Cannot write " + temporary.string());
        out << document.dump(2) << '\n';
        out.close();
        if (!out) throw std::runtime_error("Could not finish writing " + temporary.string());
    }
    std::filesystem::rename(temporary, path);
}

} // namespace minidaw
