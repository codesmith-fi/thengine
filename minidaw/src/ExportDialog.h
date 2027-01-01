#pragma once

#include "Export.h"
#include "thengine/ui/ImGuiWindow.h"

#include <future>
#include <string>

namespace minidaw {

/// The Export Song window. Encoding runs in the background on a copy of the project.
class ExportDialog {
public:
    ~ExportDialog();
    /// Suggests the project's folder and name until the user has chosen others.
    void open(const std::filesystem::path& project);
    [[nodiscard]] bool shown() const { return shown_; }
    /// Call every frame. Returns a message when an export has finished.
    std::string frame(const Json& project);

private:
    void settings(const Json& project);
    void start(const Json& project, const std::filesystem::path& destination);

    bool shown_ = false;
    bool replace_ = false; ///< Waiting for an answer about an existing file.
    AudioFormat format_ = AudioFormat::Wav;
    int sampleRate_ = 44100;
    std::string project_;
    std::string name_;
    std::string folder_;
    std::string error_;
    thengine::ui::FolderDialog picker_;
    std::filesystem::path destination_;
    ExportProgress progress_;
    std::future<void> job_;
};

} // namespace minidaw
