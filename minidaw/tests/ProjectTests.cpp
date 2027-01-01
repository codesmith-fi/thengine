#include "Project.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>

#define CHECK(condition) do { if (!(condition)) { std::cerr << "Failed line " << __LINE__ << ": " #condition << '\n'; std::exit(1); } } while (0)

using namespace minidaw;
using namespace thengine::audio;

int main(int argc, char** argv) {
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
