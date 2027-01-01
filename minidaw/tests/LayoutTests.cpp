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

// Runs the editor for a few frames, as a separate launch would.
void launch(const std::filesystem::path& folder, const std::function<void(Editor&)>& prepare,
            const std::function<void()>& inspect) {
    Editor editor;
    prepare(editor);
    editor.restoreSession(folder / "session.json");
    thengine::ui::ImGuiWindowOptions window{"Layout test", 1000, 700, true};
    window.layoutFile = folder / "layout.ini";
    int frames = 0;
    (void)thengine::ui::runImGuiWindow(window, [&] {
        const bool running = editor.frame();
        if (++frames == 3) inspect();
        return running && frames < 5;
    });
}

void write(const std::filesystem::path& path, std::string_view text) { std::ofstream(path) << text; }

bool shown(const char* name) {
    const auto* window = ImGui::FindWindowByName(name);
    return window && window->WasActive;
}

// Height of the track panel, a child of the main window.
float trackPanelHeight() {
    for (const auto* window : GImGui->Windows)
        if (window->WasActive && std::string_view(window->Name).find("Arrangement scroll") != std::string_view::npos)
            return window->Size.y;
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    CHECK(argc == 2);
    const std::filesystem::path folder(argv[1]);
    std::filesystem::create_directories(folder);
    for (const char* name : {"session.json", "layout.ini"}) std::filesystem::remove(folder / name);
    const auto nothing = [](Editor&) {};
    constexpr const char* instrument = "THENGINE    /    sine";

    launch(folder, nothing, [&] { CHECK(!shown("Mixer") && !shown(instrument)); });
    write(folder / "session.json", R"({"formatVersion":1,"mixer":true,"instruments":["sine","gone"],"project":""})");
    launch(folder, nothing, [&] {
        CHECK(shown("Mixer") && shown(instrument));
        ImGui::SetWindowPos("Mixer", {123, 210});
        ImGui::SetWindowSize("Mixer", {640, 350});
        ImGui::SetWindowPos(instrument, {310, 95});
    });
    const auto restored = [&] {
        CHECK(shown("Mixer") && shown(instrument));
        const auto* mixer = ImGui::FindWindowByName("Mixer");
        CHECK(mixer->Pos.x == 123 && mixer->Pos.y == 210 && mixer->SizeFull.x == 640 && mixer->SizeFull.y == 350);
        CHECK(ImGui::FindWindowByName(instrument)->Pos.x == 310);
    };
    launch(folder, nothing, restored);

    // The main window keeps its size. Instrument windows belong to their project.
    std::string layout;
    { std::ifstream input(folder / "layout.ini"); std::getline(input, layout, '\0'); }
    const auto size = layout.find("Size=1000,700");
    CHECK(layout.starts_with("[MainWindow][Main]\n") && size != std::string::npos);
    write(folder / "layout.ini", layout.replace(size, 13, "Size=1200,800"));
    const auto project = folder / "other.json";
    writeDocument(project, newProject());
    launch(folder, [&](Editor& editor) { editor.open(project); }, [&] {
        CHECK(ImGui::GetMainViewport()->Size.x == 1200 && ImGui::GetMainViewport()->Size.y == 800);
        CHECK(shown("Mixer") && !shown(instrument));
    });

    // The splitter position is kept, and only a larger window shows more than fits.
    const auto session = R"({"formatVersion":1,"mixer":false,"instruments":[],"project":"","trackHeight":)";
    write(folder / "session.json", std::string(session) + "180}");
    launch(folder, nothing, [&] { CHECK(trackPanelHeight() == 180); });
    write(folder / "session.json", std::string(session) + "3000}");
    launch(folder, nothing, [&] {
        CHECK(trackPanelHeight() > 180 && trackPanelHeight() < ImGui::GetMainViewport()->Size.y - 220);
    });

    // Damaged files give the defaults, and a newer session file is left alone.
    write(folder / "session.json", "{ damaged");
    write(folder / "layout.ini", "[MainWindow][Main]\nPos=1,2\nSize=-5,99999999\nMaximized=0\n[Window][Mixer]\nPos=");
    launch(folder, nothing, [&] { CHECK(!shown("Mixer") && ImGui::GetMainViewport()->Size.x == 1000); });
    const Json newer = {{"formatVersion", 2}, {"mixer", "docked"}};
    writeDocument(folder / "session.json", newer);
    launch(folder, [](Editor& editor) { editor.openInstrument(); }, [] {});
    CHECK(readDocument(folder / "session.json") == newer);
}
