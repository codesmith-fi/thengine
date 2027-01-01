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

    // A reopened song has the instruments as they were saved, unused ones too.
    Editor again;
    again.open(path);
    CHECK(again.requestClose());
    CHECK(readDocument(path).at("instruments").at("instrument-1").contains("oscillators"));
    std::cout << "Instrument tests passed\n";
}
