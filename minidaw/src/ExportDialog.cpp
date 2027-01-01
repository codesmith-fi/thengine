#include "ExportDialog.h"

#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

#include <algorithm>
#include <chrono>

namespace minidaw {
namespace {

constexpr const char* kTitle = "Export Song";

std::string utf8(const std::filesystem::path& path) {
    const auto text = path.u8string();
    return {text.begin(), text.end()};
}
std::filesystem::path fromUtf8(const std::string& text) { return std::u8string(text.begin(), text.end()); }

std::string rateLabel(int rate) {
    auto text = std::to_string(rate / 1000);
    if (const int rest = rate % 1000) {
        auto decimals = std::to_string(1000 + rest).substr(1);
        decimals.erase(decimals.find_last_not_of('0') + 1);
        text += "." + decimals;
    }
    return text + " kHz";
}

} // namespace

ExportDialog::~ExportDialog() { progress_.cancel = true; }

void ExportDialog::open(const std::filesystem::path& project) {
    shown_ = true;
    replace_ = false;
    error_.clear();
    if (!name_.empty() && project_ == project.string()) return;
    project_ = project.string();
    auto name = utf8(project.filename());
    for (const char* suffix : {".json", ".minidaw", ".soundtrack"})
        if (name.ends_with(suffix)) name.resize(name.size() - std::string_view(suffix).size());
    name_ = name.empty() ? "song" : name;
    std::error_code error;
    if (!project.empty() || folder_.empty()) {
        const auto folder = std::filesystem::absolute(project, error).parent_path();
        folder_ = utf8(project.empty() || error ? std::filesystem::current_path(error) : folder);
    }
}

void ExportDialog::start(const Json& project, const std::filesystem::path& destination) {
    replace_ = false;
    destination_ = destination;
    progress_.cancel = false;
    progress_.done = 0;
    job_ = std::async(std::launch::async, [this, project, destination, format = format_, rate = sampleRate_] {
        exportSong(project, destination, format, rate, progress_);
    });
}

void ExportDialog::settings(const Json& project) {
    constexpr float width = 420;
    const auto& formats = audioFormats();
    const auto current = std::ranges::find(formats, format_, &AudioFormatInfo::format);
    ImGui::SetNextItemWidth(width);
    if (ImGui::BeginCombo("Format", current->label)) {
        for (const auto& entry : formats)
            if (ImGui::Selectable(entry.label, entry.format == format_)) { format_ = entry.format; replace_ = false; }
        ImGui::EndCombo();
    }
    ImGui::SetNextItemWidth(width);
    if (ImGui::InputText("Name", &name_)) replace_ = false;
    ImGui::SetNextItemWidth(width);
    if (ImGui::BeginCombo("Sample rate", rateLabel(sampleRate_).c_str())) {
        for (const int rate : exportSampleRates())
            if (ImGui::Selectable(rateLabel(rate).c_str(), rate == sampleRate_)) sampleRate_ = rate;
        ImGui::EndCombo();
    }
    ImGui::SetNextItemWidth(width);
    if (ImGui::InputText("Folder", &folder_)) replace_ = false;
    ImGui::SameLine();
    ImGui::BeginDisabled(picker_.pending());
    if (ImGui::Button("Browse...")) { error_.clear(); picker_.open(fromUtf8(folder_)); }
    ImGui::EndDisabled();

    std::filesystem::path destination;
    std::string problem;
    try { destination = exportPath(fromUtf8(folder_), name_, format_); }
    catch (const std::exception& e) { problem = e.what(); }
    std::error_code error;
    if (problem.empty() && !std::filesystem::is_directory(fromUtf8(folder_), error)) problem = "The folder does not exist.";
    if (replace_) problem = utf8(destination.filename()) + " already exists. Replace it?";
    else if (!error_.empty()) problem = error_;
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + width + 90);
    if (problem.empty()) ImGui::TextDisabled("%s", utf8(destination).c_str());
    else ImGui::TextColored({1, .77f, .43f, 1}, "%s", problem.c_str());
    ImGui::PopTextWrapPos();

    ImGui::BeginDisabled(!problem.empty() && !replace_ && error_.empty());
    if (ImGui::Button(replace_ ? "Replace" : "Export")) {
        error_.clear();
        if (!replace_ && std::filesystem::exists(destination, error)) replace_ = true;
        else if (!destination.empty()) start(project, destination);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || (ImGui::IsKeyPressed(ImGuiKey_Escape) && !ImGui::IsAnyItemActive())) shown_ = false;
}

std::string ExportDialog::frame(const Json& project) {
    std::string message;
    try {
        if (const auto folder = picker_.take()) { folder_ = utf8(*folder); replace_ = false; }
        if (job_.valid() && job_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            job_.get();
            message = "Exported " + utf8(destination_);
            shown_ = false;
        }
    } catch (const ExportCancelled&) {
        // The window stays open with the same settings.
    } catch (const std::exception& e) {
        error_ = e.what();
    }

    if (shown_ && !ImGui::IsPopupOpen(kTitle)) ImGui::OpenPopup(kTitle);
    const auto* view = ImGui::GetMainViewport();
    ImGui::SetNextWindowViewport(view->ID);
    ImGui::SetNextWindowPos(view->GetCenter(), ImGuiCond_Appearing, {.5f, .5f});
    if (!ImGui::BeginPopupModal(kTitle, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
        return message;
    if (job_.valid()) {
        ImGui::Text("Exporting %s", utf8(destination_.filename()).c_str());
        ImGui::ProgressBar(progress_.done, {420, 0});
        ImGui::BeginDisabled(progress_.cancel);
        if (ImGui::Button("Cancel")) progress_.cancel = true;
        ImGui::EndDisabled();
    } else if (shown_) {
        settings(project);
    }
    if (!shown_) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
    return message;
}

} // namespace minidaw
