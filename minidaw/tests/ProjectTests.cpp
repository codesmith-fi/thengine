#include "Project.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>

#define CHECK(condition) do { if (!(condition)) { std::cerr << "Failed line " << __LINE__ << ": " #condition << '\n'; std::exit(1); } } while (0)

using namespace minidaw;
using namespace thengine::audio;

namespace {

// Changes every instrument editor control during a long held note. Envelope stages
// that the note has passed, and its glide, must be heard from the next note.
void liveInstrumentControls() {
    const Json envelope = {{"attack", .01}, {"decay", .05}, {"sustain", .6}, {"release", .1}};
    Json vibrato = {{"waveform", "sine"}, {"rateHz", 5}, {"depthCents", 30}};
    Json dual = {
        {"envelope", envelope},
        {"filterEnvelope", envelope},
        {"oscillators", {{"a", {{"waveform", "pulse"}, {"ratio", 1}, {"gain", .3}, {"pwmDepth", .1}, {"vibrato", vibrato}}},
                         {"b", {{"waveform", "pulse"}, {"ratio", 2.4}, {"gain", .2}, {"vibrato", vibrato}}},
                         {"bEnvelope", envelope}}},
        {"filter", {{"lowPassHz", 900}, {"lowPassPeakHz", 2000}, {"highPassHz", 100}, {"bandPassHz", 800},
                    {"resonance", .4}, {"lfoOctaves", .5}, {"keyTrack", .2}, {"velocityOctaves", .5},
                    {"velocityResonance", .2}}},
        {"pitchSequencer", {{"enabled", true}, {"rateHz", 8}, {"steps", Json::array({0, 4, 7})}}},
        {"portamento", {{"enabled", true}, {"seconds", .08}}}};
    Json additive = {{"envelope", envelope}, {"partials", Json::array({Json::array({1, .4}), {{"waveform", "pulse"}, {"gain", .2}}})}};

    struct Edit { const char* pointer; Json value; bool held = true; };
    const auto check = [](const Json& patch, const Edit& edit) {
        MusicSequence song;
        song.bpm = 60;
        song.loopBeats = 2;
        song.instruments = {decodeInstrument(patch)};
        song.tracks = {{0, .8f, 0, {{0, 1, 67, .7f}, {.95, .4, 72, .7f}}}};
        RealtimeMusic edited(song), original(song);
        std::vector<synth::StereoFrame> a(24000), b(a.size());
        edited.render(a);
        original.render(b);
        auto changed = patch;
        changed[Json::json_pointer(edit.pointer)] = edit.value;
        CHECK(edited.setInstrument(0, decodeInstrument(changed)));
        // The held note alone, then the next note and both releases.
        bool heard = false;
        for (int part = 0; part < (edit.held ? 1 : 3); ++part) {
            edited.render(std::span(a).first(part ? a.size() : 20000));
            original.render(std::span(b).first(part ? b.size() : 20000));
            for (std::size_t i = 0; i < a.size(); ++i) heard |= std::abs(a[i].left - b[i].left) > .0005f;
        }
        if (!heard) std::cerr << "Not audible live: " << edit.pointer << '\n';
        CHECK(heard);
    };
    for (const std::string source : {"/oscillators/a", "/oscillators/b"}) {
        for (const auto& [field, value] : std::initializer_list<std::pair<const char*, Json>>{
                 {"/waveform", "saw"}, {"/waveform", "noise"}, {"/ratio", 3}, {"/gain", .05}, {"/detuneCents", 40},
                 {"/pulseWidth", .2}, {"/pwmDepth", .4}, {"/vibrato/waveform", "saw"}, {"/vibrato/rateHz", 9},
                 {"/vibrato/depthCents", 150}, {"/filterRouting/enabled", false}, {"/filterRouting/resonance", false},
                 {"/filterRouting/keyTrack", false}, {"/filterRouting/velocityCutoff", false},
                 {"/filterRouting/velocityResonance", false}, {"/filterRouting/lfo", false}})
            check(dual, {(source + field).c_str(), value});
    }
    for (const auto& edit : std::initializer_list<Edit>{
             {"/oscillators/a/pwmHz", 7}, {"/oscillators/hardSync", true}, {"/oscillators/ringMod", true},
             {"/oscillators/bVelocityAmount", 1}, {"/oscillators/bEnvelope/sustain", .1},
             {"/oscillators/bEnvelope/delay", .1, false}, {"/oscillators/bEnvelope/attack", .3, false},
             {"/oscillators/bEnvelope/decay", .5, false}, {"/oscillators/bEnvelope/release", .6, false},
             {"/envelope/sustain", .2}, {"/envelope/delay", .1, false}, {"/envelope/attack", .3, false},
             {"/envelope/decay", .5, false}, {"/envelope/release", .6, false},
             {"/filterEnvelope/sustain", .1}, {"/filterEnvelope/delay", .1, false}, {"/filterEnvelope/attack", .3, false},
             {"/filterEnvelope/decay", .5, false}, {"/filterEnvelope/release", .6, false},
             {"/filter/lowPassHz", 300}, {"/filter/lowPassPeakHz", 6000}, {"/filter/highPassHz", 600},
             {"/filter/highPassPeakHz", 900}, {"/filter/bandPassHz", 300}, {"/filter/bandPassPeakHz", 3000},
             {"/filter/resonance", .9}, {"/filter/keyTrack", 1}, {"/filter/velocityOctaves", -2},
             {"/filter/velocityResonance", -.3}, {"/filter/lfoHz", 9}, {"/filter/lfoOctaves", 2},
             {"/pitchSequencer/enabled", false}, {"/pitchSequencer/rateHz", 20},
             {"/pitchSequencer/steps", Json::array({0, 12})}, {"/pitchSequencer/pingPong", true},
             {"/pitchSequencer/loop", false}, {"/pitchSequencer/keySync", false, false},
             {"/portamento/enabled", false, false}, {"/portamento/seconds", .5, false}})
        check(dual, edit);
    for (const auto& edit : std::initializer_list<Edit>{
             {"/partials/0", Json::array({1.5, .4})}, {"/partials/0", Json::array({1, .1})}, {"/partials/1/waveform", "saw"},
             {"/partials/1/pulseWidth", .1}, {"/partials/2", {{"waveform", "sine"}, {"ratio", 3}, {"gain", .2}}},
             {"/filter", {{"lowPassHz", 300}}}, {"/pitchSequencer", dual.at("pitchSequencer")},
             {"/portamento", {{"enabled", true}, {"seconds", .3}}, false}})
        check(additive, edit);
}

void trackListEdits() {
    auto project = newProject();
    const auto original = project.at("tracks").at(0);
    renameTrack(project, 0, "  Bass  ");
    CHECK(trackName(project.at("tracks").at(0)) == "Bass");
    const auto before = project;
    for (const auto& bad : {std::string("   "), std::string(65, 'a')}) {
        try {
            renameTrack(project, 0, bad);
            CHECK(false);
        } catch (const std::invalid_argument&) {
        }
        CHECK(project == before);
    }
    const auto first = duplicateTrack(project, 0);
    const auto second = duplicateTrack(project, 0);
    CHECK(first == 1 && second == 2);
    CHECK(trackName(project.at("tracks").at(1)) == "Bass - copy");
    CHECK(trackName(project.at("tracks").at(2)) == "Bass - copy 2");
    // The copy has patterns and a sound of its own.
    CHECK(project.at("tracks").at(1).at("instrument") != original.at("instrument"));
    CHECK(project.at("tracks").at(1).at("clips").at(0).at("pattern") != original.at("clips").at(0).at("pattern"));
    (void)compileScore(project);

    const auto id = project.at("tracks").at(0).at("clips").at(0).at("pattern").get<std::string>();
    placePattern(project, 0, id, 8); // A linked clip.
    const auto copy = duplicatePattern(project, id);
    CHECK(copy == id + " - copy" && duplicatePattern(project, id) == id + " - copy 2");
    CHECK(project.at("patterns").at(copy) == project.at("patterns").at(id));
    const auto linked = project;
    for (const auto& bad : {std::string(" "), copy, std::string("a#b"), std::string(65, 'a')}) {
        try {
            (void)renamePattern(project, id, bad);
            CHECK(false);
        } catch (const std::invalid_argument&) {
        }
        CHECK(project == linked);
    }
    CHECK(renamePattern(project, id, " " + id + " ") == id && project == linked);
    CHECK(renamePattern(project, id, " Verse ") == "Verse");
    CHECK(!project.at("patterns").contains(id));
    for (const auto& clip : project.at("tracks").at(0).at("clips")) CHECK(clip.at("pattern") == "Verse");
    (void)compileScore(project);
    removePattern(project, "Verse");
    CHECK(!project.at("patterns").contains("Verse") && project.at("tracks").at(0).at("clips").empty());
    CHECK(project.at("tracks").at(1).at("clips").size() == 1);
    (void)compileScore(project);
}

void mixerFollowsTracks() {
    auto project = newProject();
    addTrack(project);
    addTrack(project);
    auto& tracks = project["tracks"];
    TrackMap map(tracks);
    const auto is = [&](std::vector<std::optional<std::size_t>> expected) { return map.current() == expected; };
    const auto before = tracks;
    tracks[1]["gain"] = .25;
    map.follow(tracks);
    CHECK(is({0, 1, 2}));
    const auto full = tracks;
    tracks.erase(0);
    map.follow(tracks);
    CHECK(is({{}, 0, 1}));
    addTrack(project); // A new track gets a slot of its own.
    map.follow(tracks);
    CHECK(is({{}, 0, 1, 2}));
    tracks.erase(2);
    map.follow(tracks);
    CHECK(is({{}, 0, 1, {}}));
    tracks = full; // Undo brings the removed track back.
    map.follow(tracks);
    CHECK(is({0, 1, 2, {}}));
    tracks = before;
    map.follow(tracks);
    CHECK(is({0, 1, 2, {}}));
    // With every slot used once, a new track takes the first free one.
    while (map.current().size() < 32) {
        addTrack(project);
        tracks.back()["name"] = "Track " + std::to_string(map.current().size());
        map.follow(tracks);
    }
    tracks.erase(1);
    map.follow(tracks);
    addTrack(project);
    tracks.back()["name"] = "Another";
    map.follow(tracks);
    CHECK(map.current().size() == 32 && map.current().at(1) == tracks.size() - 1);
    addTrack(project);
    map.follow(tracks);
    CHECK(map.current().size() == 32 && map.current().at(3) == tracks.size() - 1);
    tracks = before;

    tracks[0]["solo"] = true;
    tracks[2]["pan"] = -.5;
    tracks[2]["delay"] = {{"wet", .3}};
    project["reverb"] = {{"wet", .2}};
    const auto mixer = decodeMixer(project);
    CHECK(!mixer.tracks.at(0).mix.muted && mixer.tracks.at(1).mix.muted && mixer.tracks.at(2).mix.muted);
    CHECK(mixer.tracks.at(2).mix.pan == -.5f && mixer.tracks.at(2).delay.wet == .3f && mixer.reverb.wet == .2f);
}

void loopSetting() {
    auto project = newProject();
    const auto id = project["tracks"][0]["clips"][0]["pattern"].get<std::string>();
    project["patterns"][id]["notes"].push_back(Json::array({0, 1, 60, .5}));
    // Songs without the setting loop, and the game file of a looping song has no new field.
    CHECK(loops(project) && compileScore(project).loop);
    const auto original = exportSoundtrack(project);
    CHECK(!original.contains("loop"));
    project["loop"] = true;
    CHECK(exportSoundtrack(project) == original);
    project["loop"] = false;
    CHECK(!compileScore(Json::parse(project.dump())).loop);
    const auto once = exportSoundtrack(project);
    CHECK(once.at("loop") == false);
    CHECK(!loops(importSoundtrack(once)) && exportSoundtrack(importSoundtrack(once)) == once);
    project["loop"] = "no";
    bool refused = false;
    try { (void)compileScore(project); } catch (const std::invalid_argument&) { refused = true; }
    CHECK(refused);
}

void arrangementChanges() {
    const auto project = newProject();
    const auto id = project["tracks"][0]["clips"][0]["pattern"].get<std::string>();
    const auto changed = [&](const char* pointer, Json value) {
        auto edited = project;
        edited[Json::json_pointer(pointer)] = std::move(value);
        return !sameArrangement(project, edited);
    };
    CHECK(changed("/bpm", 90) && changed("/loopBeats", 8) && changed("/loopBars", 2));
    CHECK(changed("/timeSignature/numerator", 3) && changed("/tracks/0/instrument", "other"));
    CHECK(changed(("/patterns/" + id + "/notes/0").c_str(), Json::array({0, 1, 60, .5})));
    CHECK(changed("/tracks/0/clips/0/beat", 4) && changed("/tracks/1", project["tracks"][0]));
    CHECK(!changed("/tracks/0/gain", .1) && !changed("/tracks/0/solo", true) && !changed("/loop", false));
    CHECK(!changed("/instruments/sine/filter", {{"lowPassHz", 400}}) && !changed("/volume", 3));
}

bool refusesExport(const Json& project) {
    try { (void)exportSoundtrack(project); } catch (const std::invalid_argument&) { return true; }
    return false;
}
bool refusesCompile(const Json& project) {
    try { (void)compileScore(project); } catch (const std::invalid_argument&) { return true; }
    return false;
}

// Ducking, synced delays, a loop start and loud noise.
void sequencerExtensions() {
    Json project = newProject();
    addTrack(project);
    addTrack(project);
    for (const auto& item : project["patterns"].items())
        item.value()["notes"].push_back(Json::array({0, 1, 60, .8}));
    const auto plain = compileScore(project);
    CHECK(plain.effects.ducking.empty() && plain.sequence.loopStartBeat == 0);
    CHECK(plain.effects.delayBeats == std::vector<double>(3, 0.0));
    const auto game = exportSoundtrack(project);

    project["loopStartBeat"] = 4;
    project["tracks"][1]["ducking"] = {{"source", 2}};
    project["tracks"][1]["delay"] = {{"beats", .75}, {"wet", .3}};
    auto score = compileScore(project);
    CHECK(score.sequence.loopStartBeat == 4 && score.effects.delayBeats.at(1) == .75);
    CHECK(score.effects.ducking.size() == 1 && score.effects.ducking[0].track == 1);
    CHECK(score.effects.ducking[0].source == 2 && score.effects.ducking[0].depth == .6f);
    CHECK(score.effects.ducking[0].attackSeconds == .005f && score.effects.ducking[0].releaseSeconds == .2f);
    CHECK(decodeMixer(project).tracks.at(1).delayBeats == .75);
    CHECK(refusesExport(project));

    // A saved project keeps every field.
    const auto path = std::filesystem::temp_directory_path() / "minidaw-sequencer-fields.minidaw.json";
    writeDocument(path, project);
    CHECK(readDocument(path) == project);
    std::filesystem::remove(path);

    auto other = project;
    other.erase("loopStartBeat");
    CHECK(!sameArrangement(project, other));
    other = project;
    other["tracks"][1]["ducking"]["depth"] = 1;
    CHECK(!sameArrangement(project, other));

    // A song that got too short keeps the value and loops from the start.
    other = project;
    other["tracks"][0]["clips"] = other["tracks"][1]["clips"] = other["tracks"][2]["clips"] = Json::array();
    other["loopBeats"] = 4;
    CHECK(compileScore(other).sequence.loopStartBeat == 0 && other["loopStartBeat"] == 4);
    for (const Json& bad : {Json(-1), Json("1"), Json(2000)}) {
        other = project;
        other["loopStartBeat"] = bad;
        CHECK(refusesCompile(other));
    }
    for (const Json& bad : {Json{{"source", 3}}, Json{{"depth", .5}}, Json{{"source", 0}, {"depth", 2}},
                            Json{{"source", 0}, {"attack", 0}}, Json{{"source", 0}, {"release", 3}}}) {
        other = project;
        other["tracks"][1]["ducking"] = bad;
        CHECK(refusesCompile(other));
    }

    // Ducking follows its source when tracks are removed and pasted.
    other = project;
    removeTrack(other, 0);
    CHECK(other["tracks"][0]["ducking"]["source"] == 1);
    const auto copied = copyTrack(other, 0);
    removeTrack(other, 1);
    CHECK(!other["tracks"][0].contains("ducking"));
    CHECK(!other["tracks"][pasteTrack(other, copied)].contains("ducking"));
    (void)compileScore(other);

    // Playback slots stay with their tracks when removal renumbers a source.
    TrackMap slots(project["tracks"]);
    other = project;
    removeTrack(other, 0);
    slots.follow(other["tracks"]);
    CHECK(!slots.current()[0] && slots.current()[1] == 0 && slots.current()[2] == 1);
    slots.follow(project["tracks"]);
    CHECK(slots.current()[0] == 0 && slots.current()[1] == 1 && slots.current()[2] == 2);

    // Without the new fields the export is the same as before.
    other = project;
    other.erase("loopStartBeat");
    other["tracks"][1].erase("ducking");
    other["tracks"][1].erase("delay");
    CHECK(exportSoundtrack(other) == game);
    other["loop"] = false;
    other["loopStartBeat"] = 4;
    CHECK(!refusesExport(other));

    auto& patch = other["instruments"]["sine"];
    patch["partials"] = Json::array({{{"waveform", "noise"}, {"gain", 4}}});
    CHECK(compileScore(other).sequence.instruments[0].partials[0].gain == 4);
    CHECK(refusesExport(other));
    patch["partials"][0]["waveform"] = "saw";
    CHECK(refusesCompile(other));
    patch["partials"] = Json::array({{{"waveform", "noise"}, {"gain", 5}}});
    CHECK(refusesCompile(other));
}

} // namespace

int main(int argc, char** argv) {
    sequencerExtensions();
    Json project = newProject();
    CHECK(project.at("tracks").size() == 1);
    const auto id = project["tracks"][0]["clips"][0]["pattern"].get<std::string>();
    project["patterns"][id]["notes"].push_back(Json::array({.25, .75, 64, .5}));
    project["tracks"][0]["clips"].push_back({{"pattern", id}, {"beat", 4}});
    CHECK(compileScore(project).sequence.tracks.at(0).notes.at(1).beat == 4.25);
    {
        auto extended = project;
        auto& patch = extended["instruments"].begin().value();
        patch.erase("partials");
        patch["oscillators"] = {{"a", {{"waveform", "pulse"}, {"pwmDepth", .2}}},
            {"b", {{"waveform", "saw"}, {"filterRouting", {{"lfo", false}}}}},
            {"hardSync", true}, {"ringMod", true}};
        patch["filter"] = {{"bandPassHz", 800}, {"keyTrack", .5}, {"velocityResonance", -.3},
                           {"resonance", .7}, {"lfoOctaves", 2}};
        const auto typed = decodeInstrument(Json::parse(patch.dump()));
        CHECK(typed.oscillators->hardSync && typed.oscillators->ringMod);
        CHECK(!typed.oscillators->b.filterRouting.lfo && typed.oscillators->a.pwmDepth == .2f);
        CHECK(typed.filter.bandPassHz == 800 && typed.filter.velocityResonance == -.3f);
        bool refused = false;
        try { (void)exportSoundtrack(extended); } catch (const std::invalid_argument&) { refused = true; }
        CHECK(refused);
    }
    const auto copy = makeUnique(project, 0, 1);
    project["patterns"][id]["notes"][0][2] = 60;
    const auto sequence = compileScore(project).sequence;
    CHECK(sequence.tracks[0].notes[0].pitch == 60);
    CHECK(sequence.tracks[0].notes[1].pitch == 64);
    CHECK(copy != id);
    const auto patternSnapshot = project.at("patterns").at(id);
    const auto clip = pastePattern(project, 0, patternSnapshot, 8);
    const auto pasted = project.at("tracks").at(0).at("clips").at(clip).at("pattern").get<std::string>();
    CHECK(pasted != id && project.at("patterns").at(pasted) == patternSnapshot);
    (void)placePattern(project, 0, id, 12);
    project.at("patterns").at(id).at("notes").at(0).at(2) = 72;
    CHECK(compileScore(project).sequence.tracks.at(0).notes.at(0).pitch == 72);
    CHECK(compileScore(project).sequence.tracks.at(0).notes.at(3).pitch == 72);
    const auto snapshot = copyTrack(project, 0);
    const auto newTrack = pasteTrack(project, snapshot);
    const auto& originalClips = project.at("tracks").at(0).at("clips");
    const auto& clonedTrack = project.at("tracks").at(newTrack);
    CHECK(project.at("tracks").at(0).at("instrument") != clonedTrack.at("instrument"));
    CHECK(clonedTrack.at("clips").at(0).at("pattern") != originalClips.at(0).at("pattern"));
    CHECK(clonedTrack.at("clips").at(0).at("pattern") == clonedTrack.at("clips").at(3).at("pattern"));
    project.at("tracks").erase(newTrack);
    const auto game = exportSoundtrack(project);
    auto imported = importSoundtrack(game);
    CHECK(exportSoundtrack(imported) == game);

    const auto pattern = imported["tracks"][0]["clips"][0]["pattern"].get<std::string>();
    imported["patterns"][pattern]["automation"] = Json::array({
        {{"target", "gain"}, {"points", Json::array({Json::array({0, 0.0, false})})}},
        {{"target", "pan"}, {"points", Json::array({Json::array({0, .5, true}), Json::array({8, -.5, false})})}}
    });
    const auto score = compileScore(imported);
    CHECK(score.effects.automation[0].gain.size() == 2);
    CHECK(score.effects.automation[0].pan.at(1).beat == 8);
    CHECK(score.effects.automation[0].pan.front().linearToNext);
    {
        Json sweep = newProject();
        const auto source = sweep["tracks"][0]["clips"][0]["pattern"].get<std::string>();
        sweep["patterns"][source]["notes"].push_back(Json::array({0, 4, 48, .8}));
        sweep["instruments"]["sine"]["filter"] = {{"lowPassHz", 400}};
        const auto plain = compileScore(sweep);
        sweep["patterns"][source]["automation"] = Json::array({
            {{"target", "cutoff"}, {"points", Json::array({Json::array({0, -2, true}), Json::array({3, 4, true})})}},
            {{"target", "pitch"}, {"points", Json::array({Json::array({1, 12, false})})}},
            {{"target", "vibrato"}, {"points", Json::array()}},
            {{"target", "future.parameter"}, {"points", Json::array({Json::array({0, 99, false})})}}
        });
        sweep["tracks"][0]["clips"].push_back({{"pattern", source}, {"beat", 8}});
        const auto compiled = compileScore(sweep);
        const auto& lanes = compiled.effects.automation.at(0);
        CHECK(lanes.gain.empty() && lanes.pan.empty() && lanes.parameters.size() == 2);
        const auto cutoff = std::ranges::find(lanes.parameters, MusicParameter::FilterCutoff, &MusicParameterLane::parameter);
        CHECK(cutoff != lanes.parameters.end() && cutoff->points.size() == 6);
        // The clip end returns the sound to the instrument, and the linked clip repeats the lane.
        CHECK(cutoff->points.at(2).beat == 4 && cutoff->points.at(2).value == 0 && !cutoff->points.at(1).linearToNext);
        CHECK(cutoff->points.at(3).beat == 8 && cutoff->points.at(3).value == -2);
        CHECK(renderMusicLoop(compiled.sequence, compiled.effects) != renderMusicLoop(compiled.sequence, plain.effects));
        CHECK(Json::parse(sweep.dump()) == sweep);
        const auto refuses = [&](Json changed) {
            try { (void)compileScore(changed); } catch (const std::invalid_argument&) { return true; }
            return false;
        };
        auto invalid = sweep;
        invalid["patterns"][source]["automation"][0]["points"][0][1] = 7;
        CHECK(refuses(invalid));
        invalid = sweep;
        invalid["tracks"][0]["clips"][1]["beat"] = 2;
        CHECK(refuses(invalid));
        for (const auto& target : automationTargets()) CHECK(findAutomationTarget(target.id) == &target);
    }
    liveInstrumentControls();
    {
        auto project = newProject();
        const auto sound = project.at("instruments").at("sine");
        project.at("instruments")["other"] = sound;
        const auto refused = [&](const char* name) {
            try { renameInstrument(project, "sine", name); } catch (const std::invalid_argument&) { return true; }
            return false;
        };
        for (const auto* name : {"", "  ", "a#b", "other"}) {
            const auto before = project;
            CHECK(refused(name));
            CHECK(project == before);
        }
        renameInstrument(project, "sine", "lead");
        CHECK(!project.at("instruments").contains("sine") && project.at("instruments").at("lead") == sound);
        CHECK(project.at("tracks").at(0).at("instrument") == "lead");
        (void)compileScore(project);
    }
    trackListEdits();
    mixerFollowsTracks();
    loopSetting();
    arrangementChanges();
    const auto silent = renderMusicLoop(score.sequence, score.effects);
    CHECK(std::ranges::all_of(silent, [](auto sample) { return sample == 0; }));
    try {
        (void)exportSoundtrack(imported);
        CHECK(false);
    } catch (const std::invalid_argument&) {
    }
    if (argc == 3) {
        const auto dungeon = readDocument(argv[1]);
        auto editable = importSoundtrack(dungeon);
        CHECK(exportSoundtrack(editable) == dungeon);
        const auto id = editable.at("tracks").at(0).at("clips").at(0).at("pattern").get<std::string>();
        editable.at("patterns").at(id).at("notes").at(0).at(3) = .61;
        editable.at("tracks").at(0).at("gain") = .2;
        editable["extensions"] = {{"sourceTrace", "example.trace"}};
        const auto destination = std::filesystem::path(argv[2]);
        auto projectPath = destination;
        projectPath += ".project.json";
        writeDocument(projectPath, editable);
        CHECK(readDocument(projectPath) == editable);
        const auto exported = exportSoundtrack(editable);
        CHECK(exported.at("tracks").at(0).at("gain") == .2);
        CHECK(exported.at("tracks").at(0).at("notes").at(0).at(3) == .61);
        writeDocument(destination, exported);
    }

}
