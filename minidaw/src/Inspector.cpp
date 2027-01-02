#include "Editor.h"
#include "InstrumentControls.h"

#include "imgui.h"
#include "imgui_internal.h"
#include "misc/cpp/imgui_stdlib.h"

#include <utility>
#include <algorithm>
#include <array>
#include <cmath>

namespace minidaw {
namespace {

void slider(Json& object, const char* field, const char* label, float fallback, float low, float high,
            const Changed& changed, const char* format = "%.3f") {
    float value = object.value(field, fallback);
    if (sliderFloat(label, &value, low, high, format)) {
        changed();
        object[field] = value;
    }
}

void flag(Json& object, const char* field, const char* label, bool fallback, const Changed& changed) {
    bool value = object.value(field, fallback);
    if (ImGui::Checkbox(label, &value)) {
        changed();
        object[field] = value;
    }
}

Json defaultEnvelope() { return {{"attack", .01}, {"decay", .05}, {"sustain", .7}, {"release", .1}}; }

void wave(Json& object, const Changed& changed) {
    const auto selection = object.value("waveform", std::string("sine"));
    if (ImGui::BeginCombo("Wave", selection.c_str())) {
        for (const auto* name : {"sine", "triangle", "saw", "pulse", "noise"}) {
            if (ImGui::Selectable(name, selection == name)) {
                changed();
                object["waveform"] = name;
            }
        }
        ImGui::EndCombo();
    }
    if (selection == "pulse") slider(object, "pulseWidth", "Pulse width", .5f, .01f, .99f, changed);
}

void source(Json& object, const Changed& changed, bool osc) {
    waveCards(object, changed);
    const auto& shape = object.at("waveform");
    // Only noise may be louder than 1, so another wave takes the level back down.
    const float loudest = shape == "noise" ? 4.0f : 1.0f;
    if (object.value("gain", 1.0f) > loudest) object["gain"] = loudest;
    ImGui::SetNextItemWidth(105);
    slider(object, "gain", "Level", 1, 0, loudest, changed);
    if (shape != "noise") {
        ImGui::SameLine();
        ImGui::SetNextItemWidth(106);
        slider(object, "ratio", "Ratio", 1, .1f, 16, changed);
        if (osc) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(90);
            slider(object, "detuneCents", "Cents", 0, -100, 100, changed, "%.1f");
        }
    }
    if (shape == "pulse") {
        ImGui::SetNextItemWidth(130);
        slider(object, "pulseWidth", "Width", .5f, .01f, .99f, changed);
        if (osc) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(130);
            slider(object, "pwmHz", "PWM Hz", 2, .01f, 30, changed);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(130);
            slider(object, "pwmDepth", "PWM depth", 0, 0, .49f, changed);
        }
    }
    if (!osc) return;
    for (const auto& names : {std::array{"enabled", "Filter"}, std::array{"resonance", "Res"},
                              std::array{"keyTrack", "Key"}, std::array{"lfo", "LFO"},
                              std::array{"velocityCutoff", "Vel > Hz"}, std::array{"velocityResonance", "Vel > Res"}}) {
        bool on = !object.contains("filterRouting") || object.at("filterRouting").value(names[0], true);
        if (ImGui::Checkbox(names[1], &on)) {
            changed();
            object["filterRouting"][names[0]] = on;
        }
        ImGui::SameLine();
    }
    if (shape == "noise") {
        ImGui::NewLine();
        return;
    }
    if (!object.contains("vibrato")) {
        if (ImGui::SmallButton("Add Vibrato")) {
            changed();
            object["vibrato"] = {{"waveform", "sine"}, {"rateHz", 5}, {"depthCents", 10}};
        }
    } else {
        ImGui::PushID("vibrato");
        if (ImGui::TreeNode("Vibrato")) {
            auto& vibrato = object.at("vibrato");
            wave(vibrato, changed);
            slider(vibrato, "rateHz", "Rate (Hz)", 5, .01f, 30, changed);
            slider(vibrato, "depthCents", "Depth (cents)", 0, 0, 200, changed);
            if (ImGui::SmallButton("Remove Vibrato")) {
                changed();
                object.erase("vibrato");
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
}

void envelopes(Json& patch, int& target, const Changed& changed) {
    const bool hasB = patch.contains("oscillators") && patch.at("oscillators").contains("b");
    if (!hasB && target == 1) target = 0;
    ImGui::TextColored({.36f, .89f, .78f, 1}, "04   DADSR");
    ImGui::SameLine();
    ImGui::RadioButton(hasB ? "Osc A" : "Amplitude", &target, 0);
    if (hasB) {
        ImGui::SameLine();
        ImGui::RadioButton("Osc B", &target, 1);
    }
    ImGui::SameLine();
    ImGui::RadioButton("Filter", &target, 2);
    auto& main = patch.at("envelope");
    auto& parent = target == 1 ? patch.at("oscillators") : patch;
    const char* field = target == 1 ? "bEnvelope" : "filterEnvelope";
    bool linked = target != 0 && !parent.contains(field);
    ImGui::SameLine();
    if (target != 0) {
        if (ImGui::Checkbox("Follow amplitude", &linked)) {
            changed();
            if (linked)
                parent.erase(field);
            else
                parent[field] = main;
        }
        ImGui::SameLine();
    }
    ImGui::TextDisabled(linked ? "Unlink to edit independently"
                               : "Drag points or knobs   /   Shift for fine adjustment");
    ImGui::PushID(target);
    ImGui::BeginDisabled(linked);
    amplitude(target == 0 || linked ? main : parent.at(field), changed);
    ImGui::EndDisabled();
    ImGui::PopID();
}

void filters(Json& patch, Json& defaults, const Changed& changed) {
    auto& filter = patch.contains("filter") ? patch.at("filter") : defaults;
    filterGraph(filter);
    for (const auto& names : {std::array{"bandPassHz", "bandPassPeakHz", "Band-pass"},
                              std::array{"highPassHz", "highPassPeakHz", "High-pass"},
                              std::array{"lowPassHz", "lowPassPeakHz", "Low-pass"}}) {
        ImGui::PushID(names[0]);
        float cutoff = filter.value(names[0], 0.0f);
        bool enabled = cutoff > 0;
        if (ImGui::Checkbox(names[2], &enabled)) {
            changed();
            filter[names[0]] = enabled ? 1500 : 0;
            if (!enabled) filter.erase(names[1]);
        }
        if (enabled) {
            ImGui::SameLine(105);
            ImGui::SetNextItemWidth(100);
            slider(filter, names[0], "Base (Hz)", 1500, 20, 20000, changed, "%.0f");
            ImGui::SameLine();
            bool sweep = filter.value(names[1], 0.0f) > 0;
            if (ImGui::Checkbox("Sweep", &sweep)) {
                changed();
                if (sweep)
                    filter[names[1]] = filter.value(names[0], 1500.0f);
                else
                    filter.erase(names[1]);
            }
            if (sweep) {
                ImGui::SameLine();
                ImGui::SetNextItemWidth(90);
                slider(filter, names[1], "Peak Hz", 2500, 20, 20000, changed, "%.0f");
            }
        }
        ImGui::PopID();
    }
    ImGui::PushItemWidth(124);
    slider(filter, "resonance", "Resonance", 0, 0, 1, changed);
    ImGui::SameLine(250);
    slider(filter, "keyTrack", "Key track", 0, -1, 1, changed);
    slider(filter, "velocityOctaves", "Vel > Oct", 0, -4, 4, changed);
    ImGui::SameLine(250);
    slider(filter, "velocityResonance", "Vel > Res", 0, -1, 1, changed);
    slider(filter, "lfoHz", "LFO Hz", 2, .01f, 30, changed);
    ImGui::SameLine(250);
    slider(filter, "lfoOctaves", "LFO octaves", 0, 0, 4, changed);
    ImGui::PopItemWidth();
    if (!defaults.empty()) {
        patch["filter"] = std::move(defaults);
        defaults = Json::object();
    }
}

void pitchSteps(Json& patch, const Changed& changed) {
    if (!patch.contains("pitchSequencer")) {
        ImGui::TextDisabled("Semitone offsets per step");
        if (ImGui::Button("Add Pitch Steps")) {
            changed();
            patch["pitchSequencer"] = {{"enabled", true}, {"rateHz", 8}, {"steps", Json::array({0, 4, 7})}};
        }
        return;
    }
    auto& pitch = patch.at("pitchSequencer");
    flag(pitch, "enabled", "Enabled", false, changed);
    bool loop = pitch.value("loop", true);
    ImGui::SameLine();
    if (ImGui::Checkbox("Repeat", &loop)) {
        changed();
        pitch["loop"] = loop;
        if (!loop) pitch["pingPong"] = false;
    }
    if (loop) {
        ImGui::SameLine();
        flag(pitch, "pingPong", "Ping-pong", false, changed);
    }
    flag(pitch, "keySync", "Restart with note", true, changed);
    slider(pitch, "rateHz", "Steps per second", 50, .125f, 1000, changed);
    if (!pitch.contains("steps")) return;
    auto& offsets = pitch.at("steps");
    for (std::size_t n = 0; n < offsets.size(); ++n) {
        ImGui::PushID(static_cast<int>(n));
        int offset = offsets.at(n).get<int>();
        if (n % 6) ImGui::SameLine();
        ImGui::SetNextItemWidth(40);
        if (dragInt("##Semitones", &offset, .15f, -48, 48)) {
            changed();
            offsets.at(n) = std::clamp(offset, -48, 48);
        }
        ImGui::SetItemTooltip("Step %d (semitones)", static_cast<int>(n + 1));
        ImGui::PopID();
    }
    if (offsets.size() < 32 && ImGui::SmallButton("+ Step")) {
        changed();
        offsets.push_back(0);
    }
    if (offsets.size() < 32) ImGui::SameLine();
    if (offsets.size() > 1 && ImGui::SmallButton("Remove Last")) {
        changed();
        offsets.erase(offsets.end() - 1);
    }
}

void sources(Json& patch, Json& scratch, const Changed& changed) {
    bool dual = patch.contains("oscillators");
    if (ImGui::Checkbox("Dual oscillators", &dual)) {
        changed();
        if (dual) {
            patch.erase("partials");
            patch["oscillators"] = {{"a", {{"waveform", "sine"}, {"gain", .6}}},
                                    {"b", {{"waveform", "triangle"}, {"gain", .3}, {"ratio", 2}}}};
        } else {
            patch.erase("oscillators");
            patch["partials"] = Json::array({Json::array({1, .6})});
        }
    }
    ImGui::SetItemTooltip("Switching resets the source bank. Undo restores the previous bank.");
    if (dual) {
        auto& pair = patch.at("oscillators");
        if (pair.contains("b")) {
            ImGui::SameLine();
            const bool pitched = pair.at("a").at("waveform") != "noise" && pair.at("b").at("waveform") != "noise";
            ImGui::BeginDisabled(!pitched);
            flag(pair, "hardSync", "Hard sync A > B", false, changed);
            ImGui::EndDisabled();
            if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
                ImGui::SetTooltip("Restart B on each A cycle. Requires two pitched waves.");
            ImGui::SameLine();
            flag(pair, "ringMod", "Ring B x A", false, changed);
            ImGui::SetItemTooltip("Multiply B by A's raw wave. Set A level to zero to hear B alone.");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(110);
            slider(pair, "bVelocityAmount", "B velocity", 0, 0, 1, changed);
        }
        for (const auto* key : {"a", "b"}) {
            ImGui::PushID(key);
            if (pair.contains(key)) {
                ImGui::Separator();
                ImGui::TextColored({.36f, .89f, .78f, 1}, "OSC %c", key[0] == 'a' ? 'A' : 'B');
                ImGui::SameLine();
                source(pair.at(key), changed, true);
            }
            ImGui::PopID();
        }
        if (!pair.contains("b") && ImGui::SmallButton("Add Oscillator B")) {
            changed();
            pair["b"] = {{"waveform", "sine"}, {"gain", .3}};
        }
        if (pair.contains("b") && ImGui::SmallButton("Remove B")) {
            changed();
            pair.erase("b");
        }
    } else {
        auto& partials = patch.at("partials");
        int remove = -1;
        for (int n = 0; n < static_cast<int>(partials.size()); ++n) {
            ImGui::PushID(n);
            {
                ImGui::TextColored({.36f, .89f, .78f, 1}, "P %02d", n + 1);
                ImGui::SameLine();
                auto& partial = partials.at(n);
                if (partial.is_array()) {
                    scratch["ratio"] = partial.at(0);
                    scratch["gain"] = partial.at(1);
                    scratch["waveform"] = "sine";
                    scratch.erase("pulseWidth");
                    bool edited = false;
                    source(
                        scratch,
                        [&] {
                            changed();
                            edited = true;
                        },
                        false);
                    if (edited) partial = scratch;
                } else
                    source(partial, changed, false);
                ImGui::SameLine();
                if (partials.size() > 1 && ImGui::SmallButton("Remove")) remove = n;
            }
            ImGui::PopID();
        }
        if (remove >= 0) {
            changed();
            partials.erase(partials.begin() + remove);
        }
        if (partials.size() < 8 && ImGui::SmallButton("+ Partial")) {
            changed();
            partials.push_back({{"waveform", "sine"}, {"ratio", 2}, {"gain", .15}});
        }
    }
}

} // namespace

void Editor::openInstrument() {
    auto& window = windows_[activeInstrument_];
    window.focus = true;
}

void Editor::instrumentBar() {
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("Instrument");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(150);
    bool editOnly = false;
    auto& instruments = project_.at("instruments");
    if (ImGui::BeginCombo("##instrument", activeInstrument_.c_str())) {
        for (const auto& entry : instruments.items()) {
            if (ImGui::Selectable(entry.key().c_str(), entry.key() == activeInstrument_)) {
                record();
                activeInstrument_ = entry.key();
                if (!project_.at("tracks").empty()) project_["tracks"][track_]["instrument"] = entry.key();
            }
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                activeInstrument_ = entry.key();
                editOnly = true;
                ImGui::CloseCurrentPopup();
            }
            ImGui::SetItemTooltip("Right-click to edit without changing the track.");
        }
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    if (ImGui::Button("Edit instrument") || editOnly) openInstrument();
    ImGui::SameLine();
    if (ImGui::Button("New Instrument")) {
        record();
        const auto id = nextId(project_["instruments"], "instrument-");
        project_["instruments"][id] = {{"envelope", defaultEnvelope()},
                                       {"partials", Json::array({Json::array({1, .6})})}};
        // Stays selected for Edit instrument. The selected track keeps playing its own.
        activeInstrument_ = id;
        openInstrument();
        status_ = id + " created. Choose it in the instrument list to use it on the selected track.";
    }
}

void Editor::inspector() {
    const Changed changed = [this] { record(); };
    auto& instruments = project_.at("instruments");
    const auto* view = ImGui::GetMainViewport();
    // A rename changes the keys of windows_, so it waits until the windows are drawn.
    std::optional<std::pair<std::string, std::string>> rename;
    std::optional<std::pair<std::string, std::string>> copy;
    int index = 0;
    for (auto it = windows_.begin(); it != windows_.end();) {
        auto current = it++;
        const auto& id = current->first;
        auto& window = current->second;
        if (!instruments.contains(id)) {
            if (previewInstrument_ == id) previewInstrument_.clear();
            windows_.erase(current);
            continue;
        }
        const float offset = 24.f * (index++ % 5);
        ImGui::SetNextWindowPos({view->WorkPos.x + 35 + offset, view->WorkPos.y + 45 + offset}, ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize({std::min(view->WorkSize.x, 1000.f), std::min(view->WorkSize.y - 60, 810.f)},
                                 ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSizeConstraints({440, 310}, {FLT_MAX, FLT_MAX});
        if (window.place) {
            ImGui::SetNextWindowPos({window.place->x, window.place->y});
            ImGui::SetNextWindowSize({window.place->z, window.place->w});
            window.place.reset();
        }
        if (window.focus) {
            ImGui::SetNextWindowFocus();
            ImGui::SetNextWindowCollapsed(false);
            window.focus = false;
        }
        bool open = true;
        if (window.original.is_null()) window.original = instruments.at(id);

        ImGui::PushStyleColor(ImGuiCol_ChildBg, {0.105f, .139f, .19f, 1});
        ImGui::PushStyleColor(ImGuiCol_SliderGrab, {.29f, .78f, .69f, 1});
        ImGui::PushStyleColor(ImGuiCol_CheckMark, {.39f, .92f, .8f, 1});
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 7);
        if (window.title.empty()) window.title = "THENGINE    /    " + id;
        if (ImGui::Begin(window.title.c_str(), &open, ImGuiWindowFlags_HorizontalScrollbar)) {
            ImGui::SetNextItemWidth(260);
            ImGui::BeginDisabled(!takes_.empty() || countingTrack_.has_value());
            if (!window.naming) window.name = id;
            ImGui::InputText("Name", &window.name);
            window.naming = ImGui::IsItemActive();
            if (ImGui::IsItemDeactivatedAfterEdit() && window.name != id) {
                const auto pos = ImGui::GetWindowPos();
                const auto size = ImGui::GetWindowSize();
                window.place = ImVec4{pos.x, pos.y, size.x, size.y};
                rename.emplace(id, window.name);
            }
            ImGui::SameLine();
            if (ImGui::Button("Save as New")) {
                for (unsigned n = 2; ; ++n) {
                    window.copyName = id + " " + std::to_string(n);
                    if (!instruments.contains(window.copyName)) break;
                }
                ImGui::OpenPopup("Save as New Instrument");
            }
            ImGui::SetItemTooltip("Store these edits as a new instrument. This one returns to how it was\n"
                                  "when you opened the editor or last saved the project.");
            ImGui::EndDisabled();
            if (ImGui::BeginPopupModal("Save as New Instrument", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
                if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
                ImGui::SetNextItemWidth(260);
                bool save = ImGui::InputText("New name", &window.copyName,
                                             ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                save = ImGui::Button("Save") || save;
                ImGui::SameLine();
                const bool cancel = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape);
                const bool taken = instruments.contains(window.copyName);
                if (taken) ImGui::TextUnformatted("That name is already in use.");
                if (save && !taken) copy.emplace(id, window.copyName);
                if ((save && !taken) || cancel) ImGui::CloseCurrentPopup();
                ImGui::EndPopup();
            }
            bool preview = previewInstrument_ == id;
            if (ImGui::Checkbox("Keyboard preview", &preview)) previewInstrument_ = preview ? id : "";
            ImGui::SameLine();
            ImGui::Button("Audition C4");
            if (ImGui::IsItemActivated()) audition(60, id);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(115);
            sliderFloat("Velocity", &previewVelocity_, .01f, 1.f, "%.2f");
            ImGui::SameLine();
            ImGui::SetNextItemWidth(260);
            ImGui::InputTextWithHint("##preset", "Preset file path", &window.presetPath);
            ImGui::SetItemTooltip("A preset file copies one instrument between songs.\n"
                                  "The project file already stores every instrument.");
            ImGui::SameLine();
            if (ImGui::Button("Save preset"))
                runAction([&] {
                    if (window.presetPath.empty()) throw std::invalid_argument("Enter a preset path.");
                    writeDocument(window.presetPath, {{"formatVersion", 1}, {"instrument", instruments.at(id)}});
                    status_ = "Preset saved.";
                });
            ImGui::SameLine();
            if (ImGui::Button("Load as new"))
                runAction([&] {
                    auto preset = readDocument(window.presetPath);
                    if (preset.at("formatVersion") != 1) throw std::invalid_argument("Unsupported preset format.");
                    (void)decodeInstrument(preset.at("instrument"));
                    record();
                    activeInstrument_ = nextId(instruments, "instrument-");
                    instruments[activeInstrument_] = std::move(preset.at("instrument"));
                    if (!project_.at("tracks").empty()) project_["tracks"][track_]["instrument"] = activeInstrument_;
                    openInstrument();
                });
            auto& patch = instruments.at(id);
            const float width = std::max(925.f, ImGui::GetContentRegionAvail().x);
            ImGui::SeparatorText("01   SOUND SOURCE");
            ImGui::BeginChild("Sources", {width, 257}, ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeY);
            sources(patch, window.partial, changed);
            ImGui::EndChild();
            ImGui::BeginChild("Filter", {width * .58f, 294}, ImGuiChildFlags_Borders);
            ImGui::SeparatorText("02   FILTER   /   MODULATION");
            filters(patch, window.emptyFilter, changed);
            ImGui::EndChild();
            ImGui::SameLine();
            ImGui::BeginChild("Motion", {width * .42f - 8, 294}, ImGuiChildFlags_Borders);
            ImGui::SeparatorText("03   PITCH STEPS");
            ImGui::PushItemWidth(160);
            pitchSteps(patch, changed);
            ImGui::SeparatorText("PORTAMENTO");
            ImGui::PushID("glide");
            {
                if (!patch.contains("portamento")) {
                    if (ImGui::Button("Enable Portamento")) {
                        record();
                        patch["portamento"] = {{"enabled", true}, {"seconds", .08}};
                    }
                } else {
                    auto& glide = patch.at("portamento");
                    flag(glide, "enabled", "Enabled", false, changed);
                    slider(glide, "seconds", "Glide (s)", .08f, .001f, 2, changed);
                }
            }
            ImGui::PopID();
            ImGui::PopItemWidth();
            ImGui::EndChild();
            ImGui::BeginChild("Amplitude", {width, 148}, ImGuiChildFlags_Borders);
            envelopes(patch, window.envelopeTarget, changed);
            ImGui::EndChild();
        }
        ImGui::End();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor(3);
        if (!open) {
            if (previewInstrument_ == id) previewInstrument_.clear();
            windows_.erase(current);
        }
    }
    if (rename) runAction([&] { renameSelected(rename->first, rename->second); });
    if (copy) runAction([&] { saveAsNew(copy->first, copy->second); });
}

void Editor::saveAsNew(const std::string& from, const std::string& to) {
    auto next = project_;
    saveInstrumentAs(next, from, to, windows_.at(from).original);
    // Not a drag, so the next edit gets an undo step of its own.
    lastEditItem_ = 0;
    record();
    project_ = std::move(next);
    auto window = windows_.extract(from);
    const auto* shown = ImGui::FindWindowByName(window.mapped().title.c_str());
    window.mapped().place = ImVec4{shown->Pos.x, shown->Pos.y, shown->SizeFull.x, shown->SizeFull.y};
    window.mapped().title.clear();
    window.mapped().original = nullptr;
    window.mapped().focus = true;
    window.key() = to;
    windows_.insert(std::move(window));
    activeInstrument_ = to;
    if (previewInstrument_ == from) previewInstrument_ = to;
    for (auto& note : held_)
        if (note.instrument == from) note.instrument = to;
    status_ = to + " saved as a new instrument. " + from + " is unchanged.";
}

void Editor::renameSelected(const std::string& from, const std::string& to) {
    auto next = project_;
    try {
        renameInstrument(next, from, to);
    } catch (...) {
        if (windows_.contains(from)) windows_.at(from).place.reset();
        throw;
    }
    // Not a drag, so the next edit gets an undo step of its own.
    lastEditItem_ = 0;
    record();
    project_ = std::move(next);
    if (auto window = windows_.extract(from)) {
        window.key() = to;
        window.mapped().title.clear();
        window.mapped().focus = true;
        windows_.insert(std::move(window));
    }
    for (auto* selection : {&activeInstrument_, &previewInstrument_})
        if (*selection == from) *selection = to;
    for (auto& note : held_)
        if (note.instrument == from) note.instrument = to;
    status_ = from + " renamed to " + to + ".";
}

void Editor::mixer() {
    const Changed changed = [this] { record(); };
    auto& tracks = project_.at("tracks");
    if (!mixerOpen_) return;
    const auto* view = ImGui::GetMainViewport();
    const ImVec2 size{std::min(view->WorkSize.x - 40, 1100.f), 400};
    ImGui::SetNextWindowPos({view->WorkPos.x + (view->WorkSize.x - size.x) / 2,
                             view->WorkPos.y + std::max(20.f, view->WorkSize.y - size.y - 20)}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(size, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints({440, 310}, {FLT_MAX, FLT_MAX});
    if (!ImGui::Begin("Mixer", &mixerOpen_)) {
        ImGui::End();
        return;
    }
    // A larger window enlarges the whole mixer. Extra height alone lengthens the faders.
    const auto window = ImGui::GetWindowSize();
    const float s = std::clamp(std::min(window.x / 1100, window.y / 400), 1.f, 2.5f);
    ImGui::PushFont(nullptr, ImGui::GetStyle().FontSizeBase * s);
    const float stripWidth = 80 * s, gap = 4 * s;
    const float height = ImGui::GetContentRegionAvail().y;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, {0.105f, .139f, .19f, 1});
    ImGui::PushStyleColor(ImGuiCol_SliderGrab, {.29f, .78f, .69f, 1});
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 7);

    // Draws the strip and its heading. Returns true when the heading or empty space is clicked.
    const auto strip = [&](ImVec2 p, float stripHeight, ImU32 color, const char* number, const char* name,
                           bool selected) {
        auto* d = ImGui::GetWindowDrawList();
        const ImVec2 end{p.x + stripWidth, p.y + stripHeight};
        d->AddRectFilled(p, end, IM_COL32(34, 45, 61, 255), 5);
        d->AddRectFilled(p, end, (color & ~IM_COL32_A_MASK) | IM_COL32(0, 0, 0, selected ? 90 : 40), 5);
        d->AddRectFilled(p, {end.x, p.y + 36 * s}, color, 5, ImDrawFlags_RoundCornersTop);
        d->PushClipRect({p.x + 6 * s, p.y}, {end.x - 4 * s, p.y + 36 * s}, true);
        d->AddText({p.x + 6 * s, p.y + 2 * s}, IM_COL32(255, 255, 255, 170), number);
        d->AddText({p.x + 6 * s, p.y + 17 * s}, IM_COL32_WHITE, name);
        d->PopClipRect();
        if (selected) d->AddRect(p, end, IM_COL32(242, 207, 123, 255), 5, 0, 1.5f);
        ImGui::SetCursorScreenPos(p);
        ImGui::SetNextItemAllowOverlap();
        const bool clicked = ImGui::InvisibleButton("strip", {stripWidth, stripHeight});
        if (ImGui::IsItemHovered() && ImGui::GetIO().MousePos.y < p.y + 36 * s) ImGui::SetTooltip("%s", name);
        return clicked;
    };

    constexpr auto flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {6, 6});
    if (ImGui::BeginChild("Master strip", {stripWidth + 12, height}, ImGuiChildFlags_Borders, flags)) {
        const auto p = ImGui::GetCursorScreenPos();
        const float h = ImGui::GetContentRegionAvail().y;
        strip(p, h, IM_COL32(72, 88, 108, 255), "Master", "Volume", false);
        const int volume = project_.at("volume").get<int>();
        float level = static_cast<float>(volume) / 100;
        ImGui::SetCursorScreenPos({p.x, p.y + 42 * s});
        if (fader("volume", level, stripWidth, h - 72 * s)) setVolume(static_cast<int>(std::lround(level * 100)));
        ImGui::SetCursorScreenPos({p.x + 10 * s, p.y + h - 26 * s});
        ImGui::SetNextItemWidth(stripWidth - 20 * s);
        int typed = volume;
        if (ImGui::DragInt("##level", &typed, .3f, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp)) setVolume(typed);
    }
    ImGui::EndChild();
    ImGui::SameLine();

    // In a narrow window the effects scroll, so that they leave room for the track strips.
    const float available = ImGui::GetContentRegionAvail().x;
    const float channels = std::max(180.f * s, available - std::min(410 * s, available / 2) - 8);
    if (ImGui::BeginChild("Channel strips", {channels, height}, ImGuiChildFlags_Borders,
                          ImGuiWindowFlags_HorizontalScrollbar)) {
        const auto origin = ImGui::GetCursorScreenPos();
        const float h = ImGui::GetContentRegionAvail().y;
        const bool solo = std::ranges::any_of(tracks, [](const Json& t) { return t.value("solo", false); });
        for (std::size_t i = 0; i < tracks.size(); ++i) {
            ImGui::PushID(static_cast<int>(i));
            auto& track = tracks.at(i);
            const ImVec2 p{origin.x + static_cast<float>(i) * (stripWidth + gap), origin.y};
            const auto name = track.value("name", track.at("instrument").get<std::string>());
            const auto number = std::to_string(i + 1);
            if (strip(p, h, trackColor(i), number.c_str(), name.c_str(), track_ == i)) selectClip(i, 0);

            ImGui::SetCursorScreenPos({p.x + (stripWidth - 36 * s) / 2, p.y + 40 * s});
            float pan = track.value("pan", 0.f);
            if (panKnob(pan)) { record(); track["pan"] = pan; }

            const bool muted = track.value("mute", false), soloed = track.value("solo", false);
            ImGui::SetCursorScreenPos({p.x + 10 * s, p.y + 80 * s});
            if (lamp("M", muted, IM_COL32(240, 112, 104, 255), "Mute")) { record(); track["mute"] = !muted; }
            ImGui::SetCursorScreenPos({p.x + stripWidth - 38 * s, p.y + 80 * s});
            if (lamp("S", soloed, IM_COL32(242, 207, 123, 255), "Solo")) { record(); track["solo"] = !soloed; }

            // Silent tracks look dimmed, also when another track's solo silences them.
            const bool silent = muted || (solo && !soloed);
            ImGui::SetCursorScreenPos({p.x, p.y + 104 * s});
            float gain = track.value("gain", .6f);
            if (fader("gain", gain, stripWidth, h - 134 * s)) { record(); track["gain"] = gain; }
            ImGui::SetCursorScreenPos({p.x + 10 * s, p.y + h - 26 * s});
            ImGui::SetNextItemWidth(stripWidth - 20 * s);
            if (ImGui::DragFloat("##value", &gain, .003f, 0, 1, "%.2f", ImGuiSliderFlags_AlwaysClamp)) {
                record();
                track["gain"] = gain;
            }
            if (silent)
                ImGui::GetWindowDrawList()->AddRectFilled({p.x + 1, p.y + 102 * s}, {p.x + stripWidth - 1, p.y + h - 2},
                                                          IM_COL32(18, 22, 31, 150), 5);
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::SameLine();

    if (ImGui::BeginChild("Effects", {0, height}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar)) {
        const auto origin = ImGui::GetCursorPos();
        ImGui::PushItemWidth(100 * s);
        ImGui::BeginGroup();
        ImGui::TextUnformatted("Selected Track Delay");
        if (!tracks.empty()) {
            auto& track = tracks.at(track_);
            if (!track.contains("delay")) {
                if (ImGui::Button("Enable Delay")) { record(); track["delay"] = {{"wet", .18}}; }
            } else {
                auto& delay = track.at("delay");
                slider(delay, "wet", "Wet##delay", 0, 0, 1, changed);
                slider(delay, "seconds", "Time (s)", .35f, .005f, 2, changed);
                slider(delay, "feedback", "Feedback", .25f, 0, .8f, changed);
            }
        }
        ImGui::EndGroup();
        ImGui::SetCursorPos({origin.x + 190 * s, origin.y});
        ImGui::BeginGroup();
        ImGui::TextUnformatted("Master Reverb");
        if (!project_.contains("reverb")) {
            if (ImGui::Button("Enable Reverb")) { record(); project_["reverb"] = {{"wet", .15}}; }
        } else {
            auto& reverb = project_.at("reverb");
            slider(reverb, "wet", "Wet##reverb", 0, 0, 1, changed);
            slider(reverb, "size", "Room Size", 1, .5f, 2, changed);
            slider(reverb, "decaySeconds", "Decay (s)", 2, .2f, 8, changed);
            slider(reverb, "dampingHz", "Damping (Hz)", 4200, 20, 20000, changed, "%.0f");
        }
        ImGui::EndGroup();
        ImGui::PopItemWidth();
    }
    ImGui::EndChild();
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    ImGui::PopFont();
    ImGui::End();
}

} // namespace minidaw
