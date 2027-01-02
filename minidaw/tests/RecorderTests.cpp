#include "Recorder.h"

#include <cmath>
#include <cstdlib>
#include <iostream>

#define CHECK(condition) do { if (!(condition)) { std::cerr << "Failed line " << __LINE__ << ": " #condition << '\n'; std::exit(1); } } while (0)

using namespace minidaw;

namespace {

bool near(const Json& value, double expected) { return std::abs(value.get<double>() - expected) < 1e-6; }

// A song of four 4/4 bars with one empty track.
Json song() {
    auto project = newProject();
    project["loopBeats"] = 16;
    project["patterns"] = Json::object();
    project["tracks"][0]["clips"] = Json::array();
    return project;
}
const Json& clip(const Json& project, std::size_t index) { return project["tracks"][0]["clips"][index]; }
const Json& pattern(const Json& project, std::size_t index) {
    return project["patterns"][clip(project, index)["pattern"].get<std::string>()];
}
void tap(Recorder& take, Json& project, int pitch, double from, double to) {
    take.advance(project, from);
    take.noteOn(1, pitch, .8f, from);
    take.advance(project, to);
    take.noteOff(project, 1, to);
}

} // namespace

int main() {
    // A new pattern starts at the bar where the take started and grows by whole bars.
    {
        auto project = song();
        Recorder take(project, 0, false);
        take.advance(project, 4.5);
        tap(take, project, 60, 9, 9.5);
        CHECK(project["tracks"][0]["clips"].size() == 1 && near(clip(project, 0)["beat"], 4));
        CHECK(near(pattern(project, 0)["length"], 8) && near(pattern(project, 0)["notes"][0][0], 5));
        tap(take, project, 62, 13, 13.5);
        CHECK(project["tracks"][0]["clips"].size() == 1 && near(pattern(project, 0)["length"], 12));
        (void)compileScore(project);
    }
    // The empty pattern of a new track grows with the take.
    {
        auto project = song();
        placePattern(project, 0, addPattern(project, 4), 0);
        Recorder take(project, 0, false);
        tap(take, project, 60, 6, 7);
        CHECK(project["tracks"][0]["clips"].size() == 1 && near(pattern(project, 0)["length"], 8));
    }
    // Later rounds of a song with an intro return to the loop start, not to the beginning.
    {
        auto project = song();
        project["loopStartBeat"] = 8;
        Recorder take(project, 0, false);
        CHECK(std::abs(take.time(15, 0) - 15) < 1e-9);
        CHECK(std::abs(take.time(9, 0) - 17) < 1e-9);
        CHECK(std::abs(take.time(15, 0) - 23) < 1e-9 && std::abs(take.time(8, 0) - 24) < 1e-9);
        tap(take, project, 60, 25, 26);
        CHECK(near(clip(project, 0)["beat"], 8) && near(pattern(project, 0)["notes"][0][0], 1));
        project["loopStartBeat"] = 4;
        CHECK(!take.matches(project));
    }
    // Overwrite erases across the jump and leaves the intro alone.
    {
        auto project = song();
        project["loopStartBeat"] = 8;
        const auto id = addPattern(project, 16);
        for (const int beat : {1, 9, 15})
            project["patterns"][id]["notes"].push_back(Json::array({beat, .5, 60, .8}));
        placePattern(project, 0, id, 0);
        Recorder take(project, 0, true);
        take.advance(project, 14);
        take.advance(project, 18); // Song positions 14 to 16 and 8 to 10.
        CHECK(pattern(project, 0)["notes"].size() == 1 && near(pattern(project, 0)["notes"][0][0], 1));
    }
    // Mix layers loop rounds, and a note held over the loop point keeps its duration.
    {
        auto project = song();
        Recorder take(project, 0, false);
        tap(take, project, 60, 0, 1);
        tap(take, project, 64, 16, 17);
        CHECK(pattern(project, 0)["notes"].size() == 2 && near(pattern(project, 0)["notes"][1][0], 0));
        take.noteOn(2, 65, .8f, 31);
        take.noteOff(project, 2, 33);
        CHECK(project["tracks"][0]["clips"].size() == 1 && near(pattern(project, 0)["length"], 16));
        CHECK(near(pattern(project, 0)["notes"][2][0], 15) && near(pattern(project, 0)["notes"][2][1], 2));
        (void)compileScore(project);
    }
    // Recording on a shared pattern changes only the recorded placement.
    {
        auto project = song();
        const auto shared = addPattern(project, 4);
        project["patterns"][shared]["notes"].push_back(Json::array({0, 1, 48, .5}));
        placePattern(project, 0, shared, 0);
        placePattern(project, 0, shared, 4);
        Recorder take(project, 0, false);
        tap(take, project, 60, 5, 5.5);
        CHECK(clip(project, 0)["pattern"] == shared && clip(project, 1)["pattern"] != shared);
        CHECK(pattern(project, 0)["notes"].size() == 1 && pattern(project, 1)["notes"].size() == 2);
    }
    // Overwrite removes old notes of the recorded span, rests included, and nothing else.
    {
        auto project = song();
        const auto id = addPattern(project, 8);
        auto& notes = project["patterns"][id]["notes"];
        notes = Json::array({Json::array({0, 3, 40, .5}), Json::array({3, 1, 41, .5}),
                             Json::array({5, 1, 42, .5}), Json::array({7, 1, 43, .5})});
        placePattern(project, 0, id, 0);
        Recorder take(project, 0, true);
        take.advance(project, 2); // The first note rings into the take, so it ends here.
        CHECK(near(pattern(project, 0)["notes"][0][1], 2));
        tap(take, project, 60, 2.5, 3.5);
        take.advance(project, 6);
        const auto& result = pattern(project, 0)["notes"];
        CHECK(result.size() == 3 && result[0][2] == 40 && result[1][2] == 43 && result[2][2] == 60);
        // The next round replaces the previous one.
        tap(take, project, 62, 18.5, 19);
        take.advance(project, 22);
        const auto& again = pattern(project, 0)["notes"];
        CHECK(again.size() == 1 && again[0][2] == 62);
        (void)compileScore(project);
    }
    // Take time keeps growing over the loop point and never runs backwards.
    {
        auto project = song();
        Recorder take(project, 0, false);
        CHECK(take.time(.1, .2) == 0);
        CHECK(std::abs(take.time(15.9, .2) - 15.7) < 1e-9);
        CHECK(std::abs(take.time(.1, .2) - 15.9) < 1e-9);
        CHECK(std::abs(take.time(.5, .2) - 16.3) < 1e-9);
        CHECK(take.matches(project));
        project["loopBeats"] = 8;
        CHECK(!take.matches(project));
    }
    // Input quantization snaps the start and keeps velocity and length. A note that
    // snapped ahead of the playhead is written once the playhead has passed it.
    {
        auto project = song();
        Recorder take(project, 0, false);
        take.setGrid(.5);
        take.advance(project, 0);
        take.noteOn(1, 60, 100 / 127.0f, 1.9);
        take.noteOff(project, 1, 2.0);
        CHECK(project["tracks"][0]["clips"].empty() && !take.due(2.0) && take.due(2.2));
        take.advance(project, 2.2);
        const auto& note = pattern(project, 0)["notes"][0];
        CHECK(near(note[0], 2) && near(note[1], .1) && near(note[3], 100 / 127.0f));
        take.noteOn(2, 62, .5f, 15.9); // Snaps onto the loop point.
        take.noteOff(project, 2, 16.0);
        take.finish(project, 16.0);
        CHECK(near(pattern(project, 0)["notes"][1][0], 0));
        (void)compileScore(project);
    }
    // A controller writes one lane, and a later move replaces what it passes over.
    {
        auto project = song();
        const auto& gain = *findAutomationTarget("gain");
        Recorder take(project, 0, false);
        take.advance(project, 0);
        for (const double at : {0.0, .05, .5, 1.0}) take.control(project, gain, .5f, at);
        const auto& points = pattern(project, 0)["automation"][0]["points"];
        CHECK(points.size() == 3 && near(points[1][0], .5) && near(points[2][0], 1));
        (void)compileScore(project);
        for (const double at : {16.0, 17.0}) take.control(project, gain, .2f, at);
        const auto& again = pattern(project, 0)["automation"][0]["points"];
        CHECK(again.size() == 2 && near(again[0][1], .2) && near(again[1][0], 1));
        (void)compileScore(project);
    }
    // Quantizing moves onsets to the grid and keeps them inside the pattern.
    {
        Json item = {{"length", 4}, {"notes", Json::array({Json::array({.9, .3, 60, .5}), Json::array({3.95, .1, 60, .5})})}};
        CHECK(quantizeNotes(item, .5));
        CHECK(near(item["notes"][0][0], 1) && near(item["notes"][1][0], 3.5) && near(item["notes"][0][1], .3));
        CHECK(!quantizeNotes(item, .5));
    }
}
