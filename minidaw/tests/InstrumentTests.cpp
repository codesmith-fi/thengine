// Drives the editor's own widgets: instrument edits must survive closing the editor.
#include "Editor.h"
#include "InstrumentControls.h"
#include "thengine/ui/ImGuiWindow.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <cstdlib>
#include <iostream>

using namespace minidaw;

#define CHECK(condition)                                                        \
    do {                                                                       \
        if (!(condition)) {                                                    \
            std::cerr << "FAIL line " << __LINE__ << ": " #condition << "\n";  \
            std::exit(1);                                                      \
        }                                                                      \
    } while (0)

namespace {

const std::string kTitle = "THENGINE    /    ";

bool shown(const std::string& name) {
    const auto* window = ImGui::FindWindowByName(name.c_str());
    return window && window->WasActive;
}

// The first window drawn this frame whose name contains the given text.
ImGuiWindow* find(std::string_view part) {
    for (auto* window : GImGui->Windows)
        if (window->WasActive && std::string_view(window->Name).find(part) != std::string_view::npos) return window;
    std::cerr << "FAIL no window: " << part << "\n";
    std::exit(1);
}

void press(std::string_view window, const char* label) { ImGui::ActivateItemByID(find(window)->GetID(label)); }

void key(ImGuiKey code, bool down) { ImGui::GetIO().AddKeyEvent(code, down); }

// Runs one step on every fourth frame, so that each action has taken effect before the next.
void run(Editor& editor, const std::vector<std::function<void()>>& steps) {
    std::size_t frame = 0;
    (void)thengine::ui::runImGuiWindow({"Instrument test", 1440, 900, true}, [&] {
        const bool running = editor.frame();
        if (++frame % 4 == 0) steps[frame / 4 - 1]();
        return running && frame / 4 < steps.size();
    });
    CHECK(frame / 4 == steps.size());
}

} // namespace

int main(int argc, char** argv) {
    CHECK(argc == 2);
    const std::filesystem::path folder(argv[1]);
    std::filesystem::create_directories(folder);
    const auto path = folder / "song.json";
    writeDocument(path, newProject());

    // A stage of zero seconds takes no room in the envelope graph, and 10 seconds takes one segment.
    const auto zero = envelopeX({{"attack", 0}, {"decay", 0}, {"release", 0}}, 100);
    CHECK((zero == std::array<float, 5>{0, 0, 0, 100, 100}));
    const auto longest = envelopeX({{"delay", 10}, {"attack", 10}, {"decay", 10}, {"release", 10}}, 100);
    CHECK((longest == std::array<float, 5>{100, 200, 300, 400, 500}));

    Editor editor;
    editor.open(path);
    CHECK(editor.requestClose());
    const auto save = std::vector<std::function<void()>>{
        [] { press("MiniDAW", "File"); }, [] { press("MiniDAW", "Save Project"); },
        [] { press("MiniDAW", "File"); }, [] {}}; // A press takes effect on the next frame.
    const auto then = [](std::vector<std::function<void()>> steps, const auto& more) {
        steps.insert(steps.end(), more.begin(), more.end());
        return steps;
    };

    run(editor, then({
        [] { press("MiniDAW", "New Instrument"); },
        [] { press("instrument-1/Sources", "Dual oscillators"); },
        [&] { CHECK(!editor.requestClose()); },
        [] { press(kTitle + "instrument-1", "#CLOSE"); },
        [] { CHECK(!shown(kTitle + "instrument-1")); press("MiniDAW", "Edit instrument"); },
        // The editor that opens again is the one that was closed.
        [] { CHECK(shown(kTitle + "instrument-1") && !shown(kTitle + "sine")); },
    }, save));
    CHECK(editor.requestClose());
    auto saved = readDocument(path);
    CHECK(saved.at("instruments").at("instrument-1").contains("oscillators"));
    CHECK(saved.at("tracks").at(0).at("instrument") == "sine");

    // A new name follows the window, and the tracks come along. Reopening selects the track's instrument.
    editor.open(path);
    run(editor, then({
        [] { press("MiniDAW", "Edit instrument"); },
        [] {},
        [] { press(kTitle + "sine", "Name"); },
        [] { key(ImGuiMod_Ctrl, true); key(ImGuiKey_A, true); },
        [] { key(ImGuiKey_A, false); key(ImGuiMod_Ctrl, false); },
        [] { ImGui::GetIO().AddInputCharactersUTF8("lead"); },
        [] { key(ImGuiKey_Enter, true); },
        [] { key(ImGuiKey_Enter, false); },
        [] { CHECK(shown(kTitle + "lead") && !shown(kTitle + "sine")); },
    }, save));
    saved = readDocument(path);
    CHECK(saved.at("instruments").contains("lead") && !saved.at("instruments").contains("sine"));
    CHECK(saved.at("tracks").at(0).at("instrument") == "lead");

    // Right-click in the instrument list edits without changing the track.
    ImVec2 item;
    run(editor, then({
        [] { press(kTitle + "lead", "#CLOSE"); },
        [] { press("MiniDAW", "##instrument"); },
        [&] {
            const auto* list = find("##Combo");
            item = {list->Pos.x + 30, list->DC.CursorStartPos.y + ImGui::GetTextLineHeight() / 2};
            ImGui::GetIO().AddMousePosEvent(item.x, item.y); // "instrument-1" sorts before "lead".
        },
        [] { ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Right, true); },
        [] { ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Right, false); },
        [] { CHECK(shown(kTitle + "instrument-1") && !shown(kTitle + "lead")); },
    }, save));
    CHECK(readDocument(path).at("tracks").at(0).at("instrument") == "lead");

    // Save as New gives the edits to the copy and leaves the original and the tracks alone.
    const auto lead = readDocument(path).at("instruments").at("lead");
    editor.open(path);
    run(editor, then({
        [] { press("MiniDAW", "Edit instrument"); },
        [] {},
        [] { press(kTitle + "lead/Sources", "Dual oscillators"); },
        [] {},
        [] { press(kTitle + "lead", "Save as New"); },
        [] {},
        [] { CHECK(find("Save as New Instrument")); key(ImGuiKey_Enter, true); },
        [] { key(ImGuiKey_Enter, false); },
        [] { CHECK(shown(kTitle + "lead 2") && !shown(kTitle + "lead")); },
    }, save));
    saved = readDocument(path);
    CHECK(saved.at("instruments").at("lead") == lead);
    CHECK(saved.at("instruments").at("lead 2") != lead);
    CHECK(saved.at("tracks").at(0).at("instrument") == "lead");

    // Right-click turns a slider into a text field. The number is stored once, within the slider's range.
    editor.open(path);
    using Steps = std::vector<std::function<void()>>;
    const auto click = [](int button) {
        return Steps{[button] { ImGui::GetIO().AddMouseButtonEvent(button, true); },
                     [button] { ImGui::GetIO().AddMouseButtonEvent(button, false); },
                     [] {}}; // The field takes the keyboard on the frame after it appears.
    };
    const auto enter = [&](const char* text, ImGuiKey last) {
        return then(click(ImGuiMouseButton_Right), Steps{
            [text] { CHECK(ImGui::GetIO().WantTextInput); ImGui::GetIO().AddInputCharactersUTF8(text); },
            [last] { key(last, true); },
            [last] { key(last, false); },
            [] {}});
    };
    bool found = false;
    float probe = 0;
    Steps pointAtResonance{[] { press("MiniDAW", "Edit instrument"); }, [] {}};
    for (int i = 0; i < 40; ++i)
        pointAtResonance.push_back([&] {
            const auto* filter = find("lead/Filter");
            found = found || GImGui->HoveredId == find("lead/Filter")->GetID("Resonance");
            if (!found) ImGui::GetIO().AddMousePosEvent(filter->Pos.x + 40, filter->Pos.y + 30 + (probe += 6));
        });
    // Saves the song and checks the resonance in the file.
    const auto stored = [&](float expected) {
        return then(save, Steps{[&, expected] {
            CHECK(readDocument(path).at("instruments").at("lead").at("filter").at("resonance").get<float>() == expected);
        }});
    };
    auto steps = then(pointAtResonance, Steps{[&] { CHECK(found); }});
    steps = then(then(steps, enter("0,75", ImGuiKey_Enter)), stored(.75f));
    steps = then(then(steps, enter("5", ImGuiKey_Enter)), stored(1));
    steps = then(then(steps, enter("0.25", ImGuiKey_Escape)), stored(1));
    steps = then(then(steps, enter("nan", ImGuiKey_Enter)), stored(1));
    // One entry is one undo step.
    steps = then(then(steps, Steps{[] { press("MiniDAW", "Undo"); }, [] {}}), stored(.75f));
    run(editor, steps);

    // A drag field opens on double-click, and a knob of the envelope on Ctrl+click.
    editor.open(path);
    bool onTempo = false, onKnob = false;
    float x = 0;
    Steps typed{[] { press("MiniDAW", "Edit instrument"); }, [] {}};
    // Moves the mouse to the right until it is over the control.
    const auto pointAt = [&](bool& on, const char* name, float y, auto id) {
        for (int i = 0; i < 30; ++i)
            typed.push_back([&on, &x, name, y, id, i] {
                const auto* window = find(name);
                if (i == 0) x = 0;
                on = on || GImGui->HoveredId == id();
                if (!on) ImGui::GetIO().AddMousePosEvent(window->Pos.x + (x += 40), window->Pos.y + y);
            });
    };
    const auto type = [](const char* text) {
        return Steps{[text] { CHECK(ImGui::GetIO().WantTextInput); ImGui::GetIO().AddInputCharactersUTF8(text); },
                     [] { key(ImGuiKey_Enter, true); }, [] { key(ImGuiKey_Enter, false); }, [] {}};
    };
    pointAt(onTempo, "MiniDAW", 18, [] { return find("MiniDAW")->GetID("BPM"); });
    // The test frames are slow, so the two clicks may be far apart.
    typed.push_back([] { ImGui::GetIO().MouseDoubleClickTime = 30; });
    for (int i = 0; i < 2; ++i) typed = then(typed, click(ImGuiMouseButton_Left));
    typed = then(typed, type("999"));
    pointAt(onKnob, "lead/Amplitude", 75, [] {
        auto* window = find("lead/Amplitude");
        return ImHashStr("attack", 0, window->GetID(0));
    });
    typed = then(then(typed, Steps{[] { key(ImGuiMod_Ctrl, true); }}), click(ImGuiMouseButton_Left));
    typed = then(then(typed, Steps{[] { key(ImGuiMod_Ctrl, false); }}), type("2.5"));
    run(editor, then(typed, save));
    CHECK(onTempo && onKnob);
    saved = readDocument(path);
    CHECK(saved.at("bpm") == 300);
    CHECK(saved.at("instruments").at("lead").at("envelope").at("attack") == 2.5);

    // A reopened song has the instruments as they were saved, unused ones too.
    Editor again;
    again.open(path);
    CHECK(again.requestClose());
    CHECK(readDocument(path).at("instruments").at("instrument-1").contains("oscillators"));
    // The right-click menu of a track name duplicates, renames and deletes the track.
    writeDocument(path, newProject());
    Editor menu;
    menu.open(path);
    const auto rightClickTrack = [](int row) {
        return Steps{[row] {
                         const auto* panel = find("Arrangement scroll");
                         ImGui::GetIO().AddMousePosEvent(panel->Pos.x + 40,
                                                         panel->DC.CursorStartPos.y + 23 + 33 * row + 16);
                     },
                     [] { ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Right, true); },
                     [] { ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Right, false); }, [] {}};
    };
    const auto choose = [](const char* item) { return Steps{[item] { press("##Popup", item); }, [] {}, [] {}}; };
    const auto tracks = [&] { return readDocument(path).at("tracks"); };

    run(menu, then(then(then(rightClickTrack(0), choose("Duplicate")), save), Steps{}));
    CHECK(tracks().size() == 2 && tracks().at(1).at("name") == "Track 1 - copy");

    const auto rename = then(rightClickTrack(1), choose("Rename..."));
    run(menu, then(then(rename, Steps{
        [] { CHECK(shown("Rename track") && ImGui::GetIO().WantTextInput); ImGui::GetIO().AddInputCharactersUTF8("Bass"); },
        [] { key(ImGuiKey_Enter, true); },
        [] { key(ImGuiKey_Enter, false); },
        [] { CHECK(!shown("Rename track")); },
    }), save));
    CHECK(tracks().at(1).at("name") == "Bass" && tracks().at(0).at("name") == "Track 1");

    const auto remove = then(rightClickTrack(1), choose("Delete..."));
    run(menu, then(then(remove, Steps{
        [] { press("Delete track", "Cancel"); }, [] {},
        [] { CHECK(!shown("Delete track")); },
    }), save));
    CHECK(tracks().size() == 2);
    run(menu, then(then(remove, Steps{[] { press("Delete track", "Delete"); }, [] {}, [] {}}), save));
    CHECK(tracks().size() == 1 && tracks().at(0).at("name") == "Track 1");
    run(menu, then({[] { press("MiniDAW", "Undo"); }, [] {}}, save));
    CHECK(tracks().size() == 2 && tracks().at(1).at("name") == "Bass");

    // The pattern list has the same menu. Renaming and deleting reach the clips.
    writeDocument(path, newProject());
    Editor list;
    list.open(path);
    const auto rightClickPattern = [](int row) {
        return Steps{[row] {
                         const auto* names = find("Pattern names");
                         const float line = ImGui::GetTextLineHeightWithSpacing();
                         ImGui::GetIO().AddMousePosEvent(names->Pos.x + 20,
                                                         names->DC.CursorStartPos.y + line * row + line / 2);
                     },
                     [] { ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Right, true); },
                     [] { ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Right, false); }, [] {}};
    };
    const auto document = [&] { return readDocument(path); };
    run(list, then(then(rightClickPattern(0), choose("Duplicate")), save));
    CHECK(document().at("patterns").contains("pattern-1 - copy"));
    CHECK(document().at("tracks").at(0).at("clips").size() == 1);

    run(list, then(then(then(rightClickPattern(0), choose("Rename...")), Steps{
        [] { CHECK(shown("Rename pattern") && ImGui::GetIO().WantTextInput); ImGui::GetIO().AddInputCharactersUTF8("Verse"); },
        [] { key(ImGuiKey_Enter, true); },
        [] { key(ImGuiKey_Enter, false); },
        [] { CHECK(!shown("Rename pattern")); },
    }), save));
    CHECK(document().at("patterns").contains("Verse") && !document().at("patterns").contains("pattern-1"));
    CHECK(document().at("tracks").at(0).at("clips").at(0).at("pattern") == "Verse");

    // "Verse" sorts before "pattern-1 - copy".
    run(list, then(then(then(rightClickPattern(0), choose("Delete...")),
                        Steps{[] { press("Delete pattern", "Delete"); }, [] {}, [] {}}), save));
    CHECK(!document().at("patterns").contains("Verse") && document().at("patterns").size() == 1);
    CHECK(document().at("tracks").at(0).at("clips").empty());
    run(list, then({[] { press("MiniDAW", "Undo"); }, [] {}}, save));
    CHECK(document().at("tracks").at(0).at("clips").at(0).at("pattern") == "Verse");

    std::cout << "Instrument tests passed\n";
}
