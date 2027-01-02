#include "Playback.h"

#include <chrono>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <thread>

#define CHECK(condition) do { if (!(condition)) { std::cerr << "Failed line " << __LINE__ << ": " #condition << '\n'; std::exit(1); } } while (0)

using namespace minidaw;

namespace {

Playback playback;
Json project = newProject();

// Run editor frames until the condition holds or two seconds pass.
bool reached(const std::function<bool()>& condition) {
    for (int i = 0; i < 200; ++i) {
        playback.update();
        playback.sync(project);
        if (condition()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}
bool plays() {
    const auto beat = playback.beat();
    return reached([&] { return playback.live() && playback.beat() != beat; });
}

} // namespace

// Edits a playing project the way the editor does, with a real audio callback.
int main() {
    CHECK(playback.initialize());
    const auto pattern = project["tracks"][0]["clips"][0]["pattern"].get<std::string>();
    auto& notes = project["patterns"][pattern]["notes"];

    // Playback starts without notes, and survives the whole session below without a restart.
    playback.play(project);
    CHECK(playback.live() && plays());
    notes.push_back(Json::array({0, 4, 60, .8}));
    project["bpm"] = 240;
    CHECK(plays() && playback.problem().empty());
    const auto beat = playback.beat();
    project["bpm"] = 60;
    CHECK(plays() && playback.beat() >= beat && playback.beat() < beat + 1);

    // An arrangement that cannot play leaves the previous one playing until it is fixed.
    project["loopBeats"] = 2;
    CHECK(plays() && !playback.problem().empty());
    project["tracks"][0]["gain"] = .2; // The mixer still works.
    CHECK(plays() && !playback.problem().empty());
    project["loopBeats"] = 8;
    CHECK(plays() && playback.problem().empty());

    // New, rerouted, removed and restored tracks.
    const auto before = project;
    addTrack(project);
    project["instruments"]["lead"] = project["instruments"]["sine"];
    project["tracks"][1]["instrument"] = "lead";
    CHECK(plays() && playback.problem().empty());
    project["instruments"]["lead"]["envelope"]["release"] = .5;
    project["tracks"][0]["instrument"] = "lead";
    CHECK(plays() && playback.problem().empty());
    project["tracks"].erase(0);
    CHECK(plays() && playback.problem().empty());
    project["tracks"].erase(0);
    CHECK(plays() && playback.problem().empty());
    project = before;
    CHECK(plays() && playback.problem().empty());

    // Ducking, a synced delay and a loop start follow edits, removals and undo.
    addTrack(project);
    addTrack(project);
    for (const auto& item : project["patterns"].items())
        if (item.value()["notes"].empty()) item.value()["notes"].push_back(Json::array({0, 1, 48, .5}));
    project["loopStartBeat"] = 2;
    project["tracks"][1]["ducking"] = {{"source", 2}};
    project["tracks"][2]["delay"] = {{"beats", .5}, {"wet", .3}};
    CHECK(plays() && playback.problem().empty());
    project["bpm"] = 120;
    project["tracks"][2]["delay"]["beats"] = 0;
    CHECK(plays() && playback.problem().empty());
    const auto ducked = project;
    removeTrack(project, 0);
    CHECK(plays() && playback.problem().empty());
    project = ducked;
    CHECK(plays() && playback.problem().empty());
    playback.play(project);
    CHECK(playback.live() && plays());
    playback.countIn(project);
    CHECK(playback.countingIn());
    playback.stop();
    project = before;
    project["bpm"] = 60;
    playback.play(project);
    CHECK(playback.live() && plays());

    // Turning the loop off during playback ends the song by itself.
    project["bpm"] = 300;
    project["loop"] = false;
    CHECK(reached([] { return !playback.playing(); }));
    playback.play(project);
    CHECK(playback.live() && plays());
    CHECK(reached([] { return !playback.playing(); }));

    // A chord above the live limit plays from a buffer, which also ends by itself.
    project["patterns"][pattern]["notes"] = Json::array();
    for (int pitch = 30; pitch < 70; ++pitch)
        project["patterns"][pattern]["notes"].push_back(Json::array({0, 1, pitch, .1}));
    playback.play(project);
    CHECK(!playback.live() && playback.rendering());
    CHECK(reached([] { return playback.playing(); }));
    CHECK(reached([] { return !playback.playing(); }) && playback.takeError().empty());

    // Recording counts one bar, then plays the song with the metronome and takes notes.
    project = newProject();
    project["bpm"] = 300;
    playback.countIn(project);
    CHECK(playback.countingIn() && !playback.playing());
    CHECK(reached([] { return playback.countedIn(); }));
    playback.play(project);
    CHECK(!playback.countingIn() && playback.live() && plays());
    playback.setMetronome(true);
    playback.silence({0});
    CHECK(plays() && playback.problem().empty());
    addTrack(project);
    CHECK(plays() && playback.problem().empty());
    playback.setMetronome(false);
    playback.silence({});
    CHECK(plays() && playback.problem().empty());
    playback.stop();
}
