#include "Editor.h"
#include "thengine/ui/ImGuiWindow.h"

#include <exception>
#include <iostream>
#include <string_view>

int main(int argc, char** argv) {
    try {
        bool smoke = false;
        minidaw::Editor editor;
        if (argc > 1) {
            const std::string_view command(argv[1]);
            if (command == "--ui-smoke") {
                smoke = true;
                if (argc == 3) editor.open(argv[2]);
                editor.openInstrument();
            }
            else if (command == "--help") {
                std::cout << "Usage: thengine_minidaw [project.json | soundtrack.json | --ui-smoke]\n";
                return 0;
            } else if (command == "--round-trip" && argc == 4) {
                const auto project = minidaw::importSoundtrack(minidaw::readDocument(argv[2]));
                minidaw::writeDocument(argv[3], minidaw::exportSoundtrack(project));
                return 0;
            } else editor.open(argv[1]);
        }
        if (!smoke) {
            editor.initializeAudio();
            editor.initializeMidi();
        }
        unsigned frames = 0;
        thengine::ui::ImGuiWindowOptions window{"thengine MiniDAW", 1440, 900, smoke, true};
        if (!smoke) {
            if (const auto settings = thengine::ui::userSettingsDirectory("MiniDAW"); !settings.empty()) {
                window.layoutFile = settings / "layout.ini";
                editor.openPresetBank(settings / "presets.json");
                editor.restoreSession(settings / "session.json");
            }
        }
        window.closeRequested = [&] { return editor.requestClose(); };
        return thengine::ui::runImGuiWindow(window, [&] {
            return editor.frame() && (!smoke || ++frames < 3);
        });
    } catch (const std::exception& e) {
        std::cerr << "MiniDAW: " << e.what() << '\n';
        return 1;
    }
}
