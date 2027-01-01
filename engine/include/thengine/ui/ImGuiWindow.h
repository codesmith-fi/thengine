#pragma once

#include <functional>
#include <string>

namespace thengine::ui {

struct ImGuiWindowOptions {
    std::string title = "thengine";
    int width = 1280;
    int height = 800;
    bool hidden = false;
    /// Let ImGui windows leave the main window as separate desktop windows. Needs an
    /// SDL GPU device and a platform that can position windows (not Wayland).
    /// Otherwise they stay inside the main window.
    bool detachableWindows = false;
};

/** Run an ImGui application on the calling thread. Available from thengine::imgui.
 * The frame callback runs between NewFrame and Render. Return false to exit.
 * Returns 0 on normal exit and throws std::runtime_error for backend failures.
 */
int runImGuiWindow(const ImGuiWindowOptions& options, const std::function<bool()>& frame);

} // namespace thengine::ui
