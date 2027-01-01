// The preset bank: its file and edits, and the window driven through its own widgets.
#include "Editor.h"
#include "thengine/ui/ImGuiWindow.h"

#include "imgui.h"
#include "imgui_internal.h"

#include <cstdlib>
#include <fstream>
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

template <class Action> bool rejects(const Action& action) {
    try { action(); } catch (const std::exception&) { return true; }
    return false;
}

Json patch(double gain) {
    return {{"envelope", {{"attack", .01}, {"decay", .1}, {"sustain", .5}, {"release", .1}}},
            {"partials", Json::array({Json::array({1, gain})})}};
}

void model(const std::filesystem::path& folder) {
    auto bank = newPresetBank();
    const auto pads = addPresetGroup(bank, "Pads");
    const auto strings = addPresetGroup(bank, "Strings");
    CHECK(rejects([&] { addPresetGroup(bank, "Pads"); }) && rejects([&] { addPresetGroup(bank, "All"); }));
    CHECK(rejects([&] { renamePresetGroup(bank, strings, "Pads"); }) && rejects([&] { addPresetGroup(bank, ""); }));
    CHECK(presetGroup(bank, "Strings") == strings);
    CHECK(addPreset(bank, pads, "Star Pad", patch(.5)) == 0);
    CHECK(addPreset(bank, pads, "Star Pad", patch(.4)) == 1);
    CHECK(bank.at("groups").at(pads).at("presets").at(1).at("name") == "Star Pad 2");
    CHECK(rejects([&] { renamePreset(bank, pads, 1, "Star Pad"); }) && rejects([&] { renamePreset(bank, pads, 1, "a#b"); }));
    CHECK(rejects([&] { addPreset(bank, pads, "Broken", Json::object()); }));
    renamePreset(bank, pads, 1, "Bright lush");
    CHECK(movePreset(bank, pads, 1, strings) == 0 && bank.at("groups").at(pads).at("presets").size() == 1);
    const auto& star = bank.at("groups").at(pads).at("presets").at(0);
    CHECK(presetMatches(star, "star p") && presetMatches(star, "") && !presetMatches(star, "viola"));

    // A long taken name is cut between characters to make room for its number.
    std::string wide = "a";
    for (int i = 0; i < 31; ++i) wide += "ä";
    CHECK(wide.size() == 63);
    addPreset(bank, strings, wide, patch(.2));
    addPreset(bank, strings, wide, patch(.2));
    const auto cut = bank.at("groups").at(strings).at("presets").back().at("name").get<std::string>();
    CHECK(cut.size() <= 64 && cut.ends_with("ä 2"));

    // A type from a later version is kept in the file but cannot be used.
    addPreset(bank, strings, "Chip", {{"voices", 3}}, "sid");
    const auto file = folder / "bank.json";
    writeDocument(file, bank);
    CHECK(readPresetBank(file) == bank);
    auto project = newProject();
    CHECK(!usablePreset(bank.at("groups").at(strings).at("presets").back()));
    CHECK(rejects([&] { usePreset(project, 0, bank.at("groups").at(strings).at("presets").back()); }));

    // The song gets a copy. The same sound is reused, another sound under the name is kept.
    CHECK(usePreset(project, 0, star) == "Star Pad" && usePreset(project, 0, star) == "Star Pad");
    CHECK(project.at("instruments").size() == 2 && project.at("tracks").at(0).at("instrument") == "Star Pad");
    project["instruments"]["Star Pad"] = patch(.1);
    CHECK(usePreset(project, 0, star) == "Star Pad 2" && project.at("instruments").at("Star Pad") == patch(.1));
    (void)compileScore(project);

    // A tried preset leaves the song when no track plays it. Edited and shared ones stay.
    project["tracks"][0]["instrument"] = "sine";
    dropUnusedPreset(project, bank, "Star Pad 2");
    dropUnusedPreset(project, bank, "Star Pad"); // Edited above.
    dropUnusedPreset(project, bank, "sine");     // Still played.
    CHECK(!project.at("instruments").contains("Star Pad 2"));
    CHECK(project.at("instruments").contains("Star Pad") && project.at("instruments").contains("sine"));

    removePreset(bank, strings, 0);
    removePresetGroup(bank, strings);
    CHECK(bank.at("groups").size() == 1);
    writeDocument(file, newProject());
    CHECK(rejects([&] { readPresetBank(file); }));
    auto newer = newPresetBank();
    newer["formatVersion"] = 2;
    writeDocument(file, newer);
    CHECK(rejects([&] { readPresetBank(file); }));
}

ImGuiWindow* find(std::string_view part) {
    for (auto* window : GImGui->Windows)
        if (window->WasActive && std::string_view(window->Name).find(part) != std::string_view::npos) return window;
    std::cerr << "FAIL no window: " << part << "\n";
    std::exit(1);
}

void press(std::string_view window, const char* label) { ImGui::ActivateItemByID(find(window)->GetID(label)); }

// A preset is listed under the IDs of its group and its place in the group.
void select(int group, int preset, const char* name) {
    auto* list = find("/Preset list");
    const auto seed = ImHashData(&group, sizeof group, list->IDStack.back());
    const auto inner = ImHashData(&preset, sizeof preset, seed);
    ImGui::ActivateItemByID(ImHashStr(name, 0, inner));
}

void key(ImGuiKey code, bool down) { ImGui::GetIO().AddKeyEvent(code, down); }

void run(Editor& editor, const std::vector<std::function<void()>>& steps) {
    std::size_t frame = 0;
    (void)thengine::ui::runImGuiWindow({"Bank test", 1440, 900, true}, [&] {
        const bool running = editor.frame();
        if (++frame % 4 == 0) steps[frame / 4 - 1]();
        return running && frame / 4 < steps.size();
    });
    CHECK(frame / 4 == steps.size());
}

void window(const std::filesystem::path& folder) {
    const auto song = folder / "song.json", bank = folder / "settings" / "presets.json";
    std::filesystem::remove(bank);
    writeDocument(song, newProject());
    Editor editor;
    editor.openPresetBank(bank);
    editor.open(song);
    const auto group = [&](std::size_t n) { return readPresetBank(bank).at("groups").at(n); };

    run(editor, {
        [] { press("MiniDAW", "Presets"); },
        [] {},
        // While All is shown a new preset goes to General, which is created.
        [] { press("Preset bank/Presets", "Add from song"); },
        [] {},
        [&] { CHECK(group(0).at("name") == "General" && group(0).at("presets").at(0).at("name") == "sine"); },
        [] { press("Preset bank/Groups", "New group"); },
        [] {},
        [] { ImGui::GetIO().AddInputCharactersUTF8("Pads"); },
        [] { key(ImGuiKey_Enter, true); },
        [] { key(ImGuiKey_Enter, false); },
        [&] { CHECK(group(1).at("name") == "Pads"); },
        [] { press("Preset bank/Presets", "Add from song"); },
        [] {},
        [&] { CHECK(group(1).at("presets").size() == 1); },
        [] { select(1, 0, "sine"); },
        [] {},
        // Deleting asks first.
        [] { press("Preset bank/Presets", "Delete##preset"); },
        [] {},
        [&] { CHECK(group(1).at("presets").size() == 1); press("Confirm", "Cancel"); },
        [] {},
        [&] { CHECK(group(1).at("presets").size() == 1); },
        [] { press("Preset bank/Groups", "Delete##group"); },
        [] {},
        [] { press("Confirm", "Delete"); },
        [] {},
        [&] { CHECK(readPresetBank(bank).at("groups").size() == 1); },
    });

    // A preset of another sound is put on the track, and the song stores its own copy.
    auto stored = readPresetBank(bank);
    addPreset(stored, 0, "Star Pad", patch(.3));
    writeDocument(bank, stored);
    editor.openPresetBank(bank);
    run(editor, {
        [] { press("MiniDAW", "Presets"); },
        [] {},
        [] { select(0, 1, "Star Pad"); },
        [] {},
        [] { press("Preset bank/Presets", "###use"); },
        [] {},
        [] { press("MiniDAW", "File"); },
        [] { press("MiniDAW", "Save Project"); },
        [] {},
    });
    const auto saved = readDocument(song);
    CHECK(saved.at("tracks").at(0).at("instrument") == "Star Pad");
    CHECK(saved.at("instruments").at("Star Pad") == patch(.3));

    // A damaged file is reported and never overwritten.
    std::ofstream(bank, std::ios::trunc) << "not json";
    editor.openPresetBank(bank);
    run(editor, {[] { press("MiniDAW", "Presets"); }, [] {}, [] { CHECK(find("Preset bank")); }});
    std::string text;
    std::getline(std::ifstream(bank) >> std::ws, text);
    CHECK(text == "not json");
}

} // namespace

int main(int argc, char** argv) {
    CHECK(argc == 2);
    const std::filesystem::path folder(argv[1]);
    std::filesystem::create_directories(folder);
    model(folder);
    window(folder);
    std::cout << "Bank tests passed\n";
}
