// The preset bank window: groups on the left, the presets of the chosen group on the right.
#include "Editor.h"

#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

#include <algorithm>
#include <stdexcept>

namespace minidaw {
namespace {

// Where a preset added while All is shown goes.
constexpr const char* kDefaultGroup = "General";

} // namespace

void Editor::openPresetBank(const std::filesystem::path& file) {
    bank_ = {};
    bank_.file = file;
    std::error_code error;
    if (!std::filesystem::exists(file, error) && !error) return;
    // A file that cannot be read is left alone, so nothing is lost by running this version.
    try { bank_.data = readPresetBank(file); }
    catch (const std::exception& e) { bank_.problem = e.what(); }
}

void Editor::changeBank(const std::function<void(Json&)>& edit) {
    auto next = bank_.data;
    edit(next);
    // Written first, so a failed write leaves the bank as the file has it.
    if (!bank_.file.empty()) {
        if (bank_.file.has_parent_path()) std::filesystem::create_directories(bank_.file.parent_path());
        writeDocument(bank_.file, next);
    }
    bank_.data = std::move(next);
}

void Editor::useSelectedPreset() {
    if (!bank_.preset || project_.at("tracks").empty() || !takes_.empty() || countingTrack_) return;
    const auto& preset = bank_.data.at("groups").at(bank_.preset->first).at("presets").at(bank_.preset->second);
    auto next = project_;
    const auto previous = next.at("tracks").at(track_).at("instrument").get<std::string>();
    const auto name = usePreset(next, track_, preset);
    dropUnusedPreset(next, bank_.data, previous);
    // Not a drag, so the next edit gets an undo step of its own.
    lastEditItem_ = 0;
    record();
    project_ = std::move(next);
    activeInstrument_ = name;
    status_ = project_.at("tracks").at(track_).value("name", std::string("The track")) + " now plays " + name + ".";
}

void Editor::presetBank() {
    if (!bank_.open) return;
    const auto* view = ImGui::GetMainViewport();
    const ImVec2 size{std::min(view->WorkSize.x - 40, 760.f), std::min(view->WorkSize.y - 40, 520.f)};
    ImGui::SetNextWindowPos({view->WorkPos.x + (view->WorkSize.x - size.x) / 2,
                             view->WorkPos.y + (view->WorkSize.y - size.y) / 2}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(size, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints({620, 360}, {FLT_MAX, FLT_MAX});
    if (std::exchange(bank_.focus, false)) {
        ImGui::SetNextWindowFocus();
        ImGui::SetNextWindowCollapsed(false);
    }
    if (!ImGui::Begin("Preset bank", &bank_.open)) {
        ImGui::End();
        return;
    }
    if (!bank_.problem.empty()) {
        ImGui::TextWrapped("The preset bank could not be opened: %s", bank_.problem.c_str());
        ImGui::TextWrapped("The file is left as it is: %s", bank_.file.string().c_str());
        ImGui::End();
        return;
    }

    const auto run = [&](const std::function<void()>& action) {
        try {
            bank_.message.clear();
            action();
        } catch (const std::exception& e) { bank_.message = e.what(); }
    };
    // Dialogs are opened after the panels, so that they belong to this window's ID scope.
    auto ask = BankView::Ask::None;
    // Changing the bank replaces it, so edits wait until the panels no longer read it.
    std::function<void()> edit;
    const auto& groups = bank_.data.at("groups");
    if (bank_.group && *bank_.group >= groups.size()) bank_.group.reset();
    if (bank_.preset && (bank_.preset->first >= groups.size() ||
                         bank_.preset->second >= groups.at(bank_.preset->first).at("presets").size()))
        bank_.preset.reset();

    ImGui::SetNextItemWidth(std::max(200.f, ImGui::GetContentRegionAvail().x - 220));
    ImGui::InputTextWithHint("##bank-path", "Bank file path", &bank_.bankPath);
    ImGui::SameLine();
    if (ImGui::Button("Save bank")) run([&] {
        if (bank_.bankPath.empty()) throw std::invalid_argument("Enter a bank file path.");
        writeDocument(bank_.bankPath, bank_.data);
        bank_.message = "Preset bank saved to " + bank_.bankPath + ".";
    });
    ImGui::SetItemTooltip("Write a copy of the whole bank to this file.");
    ImGui::SameLine();
    if (ImGui::Button("Load bank")) run([&] {
        if (bank_.bankPath.empty()) throw std::invalid_argument("Enter a bank file path.");
        bank_.loaded = readPresetBank(bank_.bankPath);
        ask = BankView::Ask::LoadBank;
    });
    ImGui::SetItemTooltip("Replace the whole bank with the one in this file.");

    const float footer = ImGui::GetTextLineHeightWithSpacing();
    const float row = ImGui::GetFrameHeightWithSpacing();
    if (ImGui::BeginChild("Groups", {190, -footer}, ImGuiChildFlags_Borders)) {
        if (ImGui::BeginChild("Group list", {0, -row * 2})) {
            if (ImGui::Selectable("All", !bank_.group)) bank_.group.reset();
            for (std::size_t i = 0; i < groups.size(); ++i) {
                ImGui::PushID(static_cast<int>(i));
                const auto name = groups.at(i).at("name").get<std::string>();
                if (ImGui::Selectable(name.c_str(), bank_.group == i)) {
                    bank_.group = i;
                    bank_.preset.reset();
                }
                ImGui::PopID();
            }
        }
        ImGui::EndChild();
        if (ImGui::Button("New group")) ask = BankView::Ask::NewGroup;
        ImGui::BeginDisabled(!bank_.group);
        if (ImGui::Button("Rename group")) ask = BankView::Ask::RenameGroup;
        ImGui::SameLine();
        if (ImGui::Button("Delete##group")) {
            if (groups.at(*bank_.group).at("presets").empty()) edit = [&] {
                changeBank([&](Json& bank) { removePresetGroup(bank, *bank_.group); });
                bank_.group.reset();
                bank_.preset.reset();
            };
            else ask = BankView::Ask::DeleteGroup;
        }
        ImGui::EndDisabled();
    }
    ImGui::EndChild();
    ImGui::SameLine();

    if (ImGui::BeginChild("Presets", {0, -footer}, ImGuiChildFlags_Borders)) {
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##search", "Search by name", &bank_.search);
        if (ImGui::BeginChild("Preset list", {0, -row * 4 - 4}, ImGuiChildFlags_Borders)) {
            bool use = false;
            for (std::size_t g = 0; g < groups.size(); ++g) {
                if (bank_.group && *bank_.group != g) continue;
                const auto& list = groups.at(g).at("presets");
                for (std::size_t p = 0; p < list.size(); ++p) {
                    if (!presetMatches(list.at(p), bank_.search)) continue;
                    ImGui::PushID(static_cast<int>(g));
                    ImGui::PushID(static_cast<int>(p));
                    const auto name = list.at(p).at("name").get<std::string>();
                    const bool selected = bank_.preset == std::pair{g, p};
                    if (ImGui::Selectable(name.c_str(), selected, ImGuiSelectableFlags_AllowDoubleClick)) {
                        bank_.preset = {g, p};
                        use = ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
                    }
                    if (!bank_.group) {
                        ImGui::SameLine(ImGui::GetContentRegionAvail().x * .65f);
                        ImGui::TextDisabled("%s", groups.at(g).at("name").get<std::string>().c_str());
                    }
                    ImGui::PopID();
                    ImGui::PopID();
                }
            }
            if (use) run([&] { useSelectedPreset(); });
        }
        ImGui::EndChild();

        const Json* selected = bank_.preset
            ? &groups.at(bank_.preset->first).at("presets").at(bank_.preset->second) : nullptr;
        const auto& tracks = project_.at("tracks");
        ImGui::BeginDisabled(!selected || !usablePreset(*selected));
        ImGui::BeginDisabled(tracks.empty() || !takes_.empty() || countingTrack_);
        const auto track = tracks.empty() ? std::string("track")
            : tracks.at(track_).value("name", std::string("track"));
        if (ImGui::Button(("Use on " + track + "###use").c_str())) run([&] { useSelectedPreset(); });
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::Button("Audition C4");
        if (ImGui::IsItemActivated() && selected) run([&] {
            const auto& patch = selected->at("instrument");
            playback_.setVolume(project_.at("volume").get<int>());
            // No song instrument has an empty name, so edits never change this note.
            if (const auto id = playback_.noteOn(decodeInstrument(patch), 60, previewVelocity_))
                held_.push_back({id, 0, "", patch, 60, ImGui::GetTime()});
        });
        ImGui::EndDisabled();

        ImGui::BeginDisabled(!selected);
        if (ImGui::Button("Rename##preset")) ask = BankView::Ask::RenamePreset;
        ImGui::SameLine();
        if (ImGui::Button("Delete##preset")) ask = BankView::Ask::DeletePreset;
        ImGui::SameLine();
        ImGui::SetNextItemWidth(170);
        if (ImGui::BeginCombo("##move", "Move to group")) {
            for (std::size_t g = 0; bank_.preset && g < groups.size(); ++g) {
                if (g == bank_.preset->first) continue;
                ImGui::PushID(static_cast<int>(g));
                if (ImGui::Selectable(groups.at(g).at("name").get<std::string>().c_str())) edit = [this, g] {
                    std::size_t moved = 0;
                    const auto [from, preset] = *bank_.preset;
                    changeBank([&](Json& bank) { moved = movePreset(bank, from, preset, g); });
                    bank_.preset = {g, moved};
                    if (bank_.group) bank_.group = g;
                };
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        ImGui::EndDisabled();

        // New presets go to the chosen group. A search is cleared, so that they show.
        const auto add = [this](const std::string& name, const Json& instrument, const std::string& type) {
            std::size_t group = 0, preset = 0;
            changeBank([&](Json& bank) {
                group = bank_.group ? *bank_.group : presetGroup(bank, kDefaultGroup);
                preset = addPreset(bank, group, name, instrument, type);
            });
            bank_.preset = {group, preset};
            bank_.search.clear();
        };
        const auto& instruments = project_.at("instruments");
        if (!instruments.contains(bank_.source)) bank_.source.clear();
        const auto& source = bank_.source.empty() ? activeInstrument_ : bank_.source;
        ImGui::SetNextItemWidth(200);
        if (ImGui::BeginCombo("##source", source.c_str())) {
            for (const auto& entry : instruments.items())
                if (ImGui::Selectable(entry.key().c_str(), entry.key() == source)) bank_.source = entry.key();
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        ImGui::BeginDisabled(!instruments.contains(source));
        if (ImGui::Button("Add from song"))
            edit = [add, name = source, patch = instruments.at(source)] { add(name, patch, kSynthPreset); };
        ImGui::EndDisabled();

        ImGui::SetNextItemWidth(200);
        ImGui::InputTextWithHint("##preset-file", "Preset file path", &bank_.presetPath);
        ImGui::SameLine();
        if (ImGui::Button("Add from file")) edit = [this, add] {
            const std::filesystem::path path(bank_.presetPath);
            if (path.empty()) throw std::invalid_argument("Enter a preset file path.");
            const auto file = readDocument(path);
            if (file.at("formatVersion") != 1) throw std::invalid_argument("Unsupported preset format.");
            add(path.stem().string(), file.at("instrument"), file.value("type", std::string(kSynthPreset)));
        };
    }
    ImGui::EndChild();
    ImGui::TextUnformatted(bank_.message.c_str());
    if (edit) run(edit);

    if (ask != BankView::Ask::None) {
        bank_.ask = ask;
        bank_.name.clear();
        bank_.message.clear();
        if (ask == BankView::Ask::RenameGroup) bank_.name = groups.at(*bank_.group).at("name").get<std::string>();
        if (ask == BankView::Ask::RenamePreset)
            bank_.name = groups.at(bank_.preset->first).at("presets").at(bank_.preset->second)
                             .at("name").get<std::string>();
        ImGui::OpenPopup(ask == BankView::Ask::NewGroup || ask == BankView::Ask::RenameGroup ||
                         ask == BankView::Ask::RenamePreset ? "Bank name" : "Confirm");
    }
    bankDialogs();
    ImGui::End();
}

void Editor::bankDialogs() {
    using Ask = BankView::Ask;
    const auto apply = [&] {
        try {
            bank_.message.clear();
            switch (bank_.ask) {
            case Ask::NewGroup: {
                std::size_t added = 0;
                changeBank([&](Json& bank) { added = addPresetGroup(bank, bank_.name); });
                bank_.group = added;
                bank_.preset.reset();
                break;
            }
            case Ask::RenameGroup:
                changeBank([&](Json& bank) { renamePresetGroup(bank, bank_.group.value(), bank_.name); });
                break;
            case Ask::RenamePreset:
                changeBank([&](Json& bank) {
                    renamePreset(bank, bank_.preset.value().first, bank_.preset.value().second, bank_.name);
                });
                break;
            case Ask::DeleteGroup:
                changeBank([&](Json& bank) { removePresetGroup(bank, bank_.group.value()); });
                bank_.group.reset();
                bank_.preset.reset();
                break;
            case Ask::DeletePreset:
                changeBank([&](Json& bank) {
                    removePreset(bank, bank_.preset.value().first, bank_.preset.value().second);
                });
                bank_.preset.reset();
                break;
            case Ask::LoadBank:
                changeBank([&](Json& bank) { bank = bank_.loaded; });
                bank_.group.reset();
                bank_.preset.reset();
                bank_.message = "Preset bank loaded.";
                break;
            case Ask::None: break;
            }
        } catch (const std::exception& e) { bank_.message = e.what(); }
    };

    if (ImGui::BeginPopupModal("Bank name", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted(bank_.ask == Ask::NewGroup ? "New group"
                               : bank_.ask == Ask::RenameGroup ? "Rename group" : "Rename preset");
        if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(260);
        bool accept = ImGui::InputText("Name", &bank_.name,
                                       ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
        accept = ImGui::Button("OK") || accept;
        ImGui::SameLine();
        const bool cancel = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape);
        if (accept) apply();
        // A refused name keeps the dialog open with the reason.
        if (!bank_.message.empty()) ImGui::TextUnformatted(bank_.message.c_str());
        if (cancel || (accept && bank_.message.empty())) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopupModal("Confirm", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        const auto& groups = bank_.data.at("groups");
        if (bank_.ask == Ask::DeleteGroup && bank_.group) {
            const auto& group = groups.at(*bank_.group);
            ImGui::Text("Delete the group %s and its %zu presets?",
                        group.at("name").get<std::string>().c_str(), group.at("presets").size());
        } else if (bank_.ask == Ask::DeletePreset && bank_.preset) {
            const auto& preset = groups.at(bank_.preset->first).at("presets").at(bank_.preset->second);
            ImGui::Text("Delete the preset %s?", preset.at("name").get<std::string>().c_str());
        } else {
            ImGui::TextUnformatted("Replace the whole preset bank with the loaded one?");
        }
        const bool accept = ImGui::Button(bank_.ask == Ask::LoadBank ? "Replace" : "Delete");
        ImGui::SameLine();
        const bool cancel = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape);
        if (accept) apply();
        if (accept || cancel) ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
}

} // namespace minidaw
