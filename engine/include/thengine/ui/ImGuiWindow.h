#pragma once

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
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
    /// Called when the user asks to close the window. Return false to keep
    /// running, for example to confirm first in the frame callback. Unset closes.
    std::function<bool()> closeRequested{};
    /// File that keeps the main window's size, position and maximized state and the
    /// layout of ImGui windows between runs. Written a few seconds after a change and
    /// on exit. A missing or damaged file gives the default layout. Empty keeps nothing.
    /// The desktop may place the main window itself, as Wayland does.
    std::filesystem::path layoutFile{};
};

/// Writable per-user directory for an application's settings, created when missing.
/// Empty on failure.
std::filesystem::path userSettingsDirectory(const std::string& application);

/** The system's folder picker, for use in the frame callback of runImGuiWindow. The
 * picker runs beside the application, so poll take() every frame after open().
 */
class FolderDialog {
public:
    /// Ignored while a picker is open. The picker may ignore `initial`.
    void open(const std::filesystem::path& initial = {});
    [[nodiscard]] bool pending() const;
    /// The chosen folder, once. Empty while pending and after the user cancels.
    /// Throws std::runtime_error once when the system cannot show a picker.
    std::optional<std::filesystem::path> take();

private:
    struct State;
    std::shared_ptr<State> state_;
};

/** Run an ImGui application on the calling thread. Available from thengine::imgui.
 * The frame callback runs between NewFrame and Render. Return false to exit.
 * Returns 0 on normal exit and throws std::runtime_error for backend failures.
 */
int runImGuiWindow(const ImGuiWindowOptions& options, const std::function<bool()>& frame);

} // namespace thengine::ui
