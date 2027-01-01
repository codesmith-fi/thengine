#include "Editor.h"

#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

#include <algorithm>
#include <array>

namespace minidaw {
namespace {

using Changed = std::function<void()>;

void slider(Json& object, const char* field, const char* label, float fallback, float low, float high,
            const Changed& changed, const char* format = "%.3f") {
    float value = object.value(field, fallback);
    if (ImGui::SliderFloat(label, &value, low, high, format, ImGuiSliderFlags_AlwaysClamp)) {
        changed();
        object[field] = value;
    }
}

void flag(Json& object, const char* field, const char* label, bool fallback, const Changed& changed) {
    bool value = object.value(field, fallback);
    if (ImGui::Checkbox(label, &value)) { changed(); object[field] = value; }
}

Json defaultEnvelope() {
    return {{"attack", .01}, {"decay", .05}, {"sustain", .7}, {"release", .1}};
}

void envelope(Json& value, const Changed& changed) {
    slider(value, "delay", "Delay (s)", 0, 0, 10, changed);
    slider(value, "attack", "Attack (s)", .01f, .001f, 10, changed);
    slider(value, "decay", "Decay (s)", .05f, 0, 10, changed);
    slider(value, "sustain", "Sustain", .7f, 0, 1, changed);
    slider(value, "release", "Release (s)", .1f, .001f, 10, changed);
}

void wave(Json& object, const Changed& changed) {
    const auto selection = object.value("waveform", std::string("sine"));
    if (ImGui::BeginCombo("Wave", selection.c_str())) {
        for (const auto* name : {"sine", "triangle", "saw", "pulse", "noise"}) {
            if (ImGui::Selectable(name, selection == name)) { changed(); object["waveform"] = name; }
        }
        ImGui::EndCombo();
    }
    if (selection == "pulse") slider(object, "pulseWidth", "Pulse width", .5f, .01f, .99f, changed);
}

void source(Json& object, const Changed& changed, bool osc) {
    wave(object, changed);
    slider(object, "gain", "Level", 1, 0, 1, changed);
    if (object.value("waveform", std::string("sine")) == "noise") return;
    slider(object, "ratio", "Frequency ratio", 1, .1f, 16, changed);
    if (!osc) return;
    slider(object, "detuneCents", "Detune (cents)", 0, -100, 100, changed);
    if (!object.contains("vibrato")) {
        if (ImGui::SmallButton("Add Vibrato")) {
            changed(); object["vibrato"] = {{"waveform", "sine"}, {"rateHz", 5}, {"depthCents", 10}};
        }
    } else {
        ImGui::PushID("vibrato");
        if (ImGui::TreeNode("Vibrato")) {
            auto& vibrato = object.at("vibrato");
            wave(vibrato, changed);
            slider(vibrato, "rateHz", "Rate (Hz)", 5, .01f, 30, changed);
            slider(vibrato, "depthCents", "Depth (cents)", 0, 0, 200, changed);
            if (ImGui::SmallButton("Remove Vibrato")) { changed(); object.erase("vibrato"); }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
}

void optionalEnvelope(Json& patch, const char* field, const char* label, const Changed& changed) {
    ImGui::PushID(field);
    if (!patch.contains(field)) {
        if (ImGui::SmallButton(label)) { changed(); patch[field] = defaultEnvelope(); }
    } else if (ImGui::TreeNode(label)) {
        envelope(patch.at(field), changed);
        if (ImGui::SmallButton("Remove Envelope")) { changed(); patch.erase(field); }
        ImGui::TreePop();
    }
    ImGui::PopID();
}

void filters(Json& patch, const Changed& changed) {
    if (!patch.contains("filter")) {
        if (ImGui::Button("Add Filter")) { changed(); patch["filter"] = {{"lowPassHz", 5000}}; }
        return;
    }
    auto& filter = patch.at("filter");
    for (const auto& names : {std::array{"highPassHz", "highPassPeakHz", "High-pass"},
                              std::array{"lowPassHz", "lowPassPeakHz", "Low-pass"}}) {
        ImGui::PushID(names[0]);
        float cutoff = filter.value(names[0], 0.0f);
        bool enabled = cutoff > 0;
        if (ImGui::Checkbox(names[2], &enabled)) {
            changed(); filter[names[0]] = enabled ? 1500 : 0;
            if (!enabled) filter.erase(names[1]);
        }
        if (enabled) {
            slider(filter, names[0], "Base (Hz)", 1500, 20, 20000, changed, "%.0f");
            bool sweep = filter.value(names[1], 0.0f) > 0;
            if (ImGui::Checkbox("Sweep", &sweep)) {
                changed();
                if (sweep) filter[names[1]] = filter.value(names[0], 1500.0f);
                else filter.erase(names[1]);
            }
            if (sweep) slider(filter, names[1], "Peak (Hz)", 2500, 20, 20000, changed, "%.0f");
        }
        ImGui::PopID();
    }
    optionalEnvelope(patch, "filterEnvelope", "Filter Envelope", changed);
}

void pitchSteps(Json& patch, const Changed& changed) {
    if (!patch.contains("pitchSequencer")) {
        if (ImGui::Button("Add Pitch Steps")) {
            changed();
            patch["pitchSequencer"] = {{"enabled", true}, {"rateHz", 8}, {"steps", Json::array({0, 4, 7})}};
        }
        return;
    }
    auto& pitch = patch.at("pitchSequencer");
    flag(pitch, "enabled", "Enabled", false, changed);
    bool loop = pitch.value("loop", true);
    if (ImGui::Checkbox("Repeat", &loop)) {
        changed();
        pitch["loop"] = loop;
        if (!loop) pitch["pingPong"] = false;
    }
    if (loop) flag(pitch, "pingPong", "Ping-pong", false, changed);
    flag(pitch, "keySync", "Restart with note", true, changed);
    slider(pitch, "rateHz", "Steps per second", 50, .125f, 1000, changed);
    if (!pitch.contains("steps")) return;
    auto& offsets = pitch.at("steps");
    for (std::size_t n = 0; n < offsets.size(); ++n) {
        ImGui::PushID(static_cast<int>(n));
        int offset = offsets.at(n).get<int>();
        if (ImGui::DragInt("Semitones", &offset, .15f, -48, 48)) {
            changed(); offsets.at(n) = std::clamp(offset, -48, 48);
        }
        ImGui::PopID();
    }
    if (offsets.size() < 32 && ImGui::SmallButton("+ Step")) { changed(); offsets.push_back(0); }
    ImGui::SameLine();
    if (offsets.size() > 1 && ImGui::SmallButton("Remove Last")) { changed(); offsets.erase(offsets.end() - 1); }
}

} // namespace

void Editor::inspector() {
    const Changed changed = [this] { record(); };
    ImGui::TextUnformatted("Instrument");
    if (ImGui::Button("+ Instrument")) {
        record();
        const auto id = nextId(project_["instruments"], "instrument-");
        project_["instruments"][id] = {{"envelope", defaultEnvelope()}, {"partials", Json::array({Json::array({1, .6})})}};
        activeInstrument_ = id;
        if (!project_.at("tracks").empty()) project_["tracks"][track_]["instrument"] = id;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(-1);
    auto& instruments = project_.at("instruments");
    if (ImGui::BeginCombo("##instrument", activeInstrument_.c_str())) {
        for (const auto& entry : instruments.items()) {
            if (ImGui::Selectable(entry.key().c_str(), entry.key() == activeInstrument_)) {
                record(); activeInstrument_ = entry.key();
                if (!project_.at("tracks").empty()) project_["tracks"][track_]["instrument"] = entry.key();
            }
        }
        ImGui::EndCombo();
    }
    ImGui::Checkbox("Keyboard preview", &keyboardPreview_);
    ImGui::SameLine();
    if (ImGui::Button("Audition C4")) audition(60);
    if (keyboardPreview_) ImGui::TextDisabled("Q–P upper octave, A–Ö lower octave");
    if (!instruments.contains(activeInstrument_)) return;
    if (ImGui::BeginChild("Instrument controls", {0, 452}, ImGuiChildFlags_Borders)) {
        auto& patch = instruments.at(activeInstrument_);
        bool dual = patch.contains("oscillators");
        if (ImGui::Checkbox("Dual oscillators", &dual)) {
            record();
            if (dual) {
                patch.erase("partials");
                patch["oscillators"] = {{"a", {{"waveform", "sine"}, {"gain", .6}}}};
            } else {
                patch.erase("oscillators");
                patch["partials"] = Json::array({Json::array({1, .6})});
            }
        }
        if (ImGui::CollapsingHeader("Oscillators", ImGuiTreeNodeFlags_DefaultOpen)) {
            if (dual) {
                auto& pair = patch.at("oscillators");
                for (const auto* key : {"a", "b"}) {
                    ImGui::PushID(key);
                    if (pair.contains(key) && ImGui::TreeNode(key, "Oscillator %c", key[0] == 'a' ? 'A' : 'B')) {
                        source(pair.at(key), changed, true);
                        if (key[0] == 'b' && ImGui::SmallButton("Remove B")) { record(); pair.erase("b"); }
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (!pair.contains("b") && ImGui::SmallButton("Add Oscillator B")) {
                    record(); pair["b"] = {{"waveform", "sine"}, {"gain", .3}};
                }
                if (pair.contains("b")) {
                    slider(pair, "bVelocityAmount", "B Velocity Amount", 0, 0, 1, changed);
                    optionalEnvelope(pair, "bEnvelope", "Oscillator B Envelope", changed);
                }
            } else {
                auto& partials = patch.at("partials");
                int remove = -1;
                for (int n = 0; n < static_cast<int>(partials.size()); ++n) {
                    ImGui::PushID(n);
                    if (ImGui::TreeNode("Partial", "Partial %d", n + 1)) {
                        auto& partial = partials.at(n);
                        if (partial.is_array()) {
                            Json updated = {{"ratio", partial.at(0)}, {"gain", partial.at(1)}, {"waveform", "sine"}};
                            const auto original = updated;
                            source(updated, changed, false);
                            if (updated != original) partial = std::move(updated);
                        } else source(partial, changed, false);
                        if (partials.size() > 1 && ImGui::SmallButton("Remove Partial")) remove = n;
                        ImGui::TreePop();
                    }
                    ImGui::PopID();
                }
                if (remove >= 0) { record(); partials.erase(partials.begin() + remove); }
                if (partials.size() < 8 && ImGui::SmallButton("+ Partial")) {
                    record(); partials.push_back({{"waveform", "sine"}, {"ratio", 2}, {"gain", .15}});
                }
            }
        }
        if (ImGui::CollapsingHeader("Amplitude Envelope")) envelope(patch.at("envelope"), changed);
        if (ImGui::CollapsingHeader("Filter")) filters(patch, changed);
        if (ImGui::CollapsingHeader("Pitch Steps")) pitchSteps(patch, changed);
        if (ImGui::CollapsingHeader("Portamento")) {
            if (!patch.contains("portamento")) {
                if (ImGui::Button("Enable Portamento")) { record(); patch["portamento"] = {{"enabled", true}, {"seconds", .08}}; }
            } else {
                auto& glide = patch.at("portamento");
                flag(glide, "enabled", "Enabled", false, changed);
                slider(glide, "seconds", "Glide (s)", .08f, .001f, 2, changed);
            }
        }
    }
    ImGui::EndChild();
    ImGui::SetNextItemWidth(-1);
    ImGui::InputTextWithHint("##preset", "Instrument preset path", &presetPath_);
    if (ImGui::Button("Save Preset")) runAction([&] {
        if (presetPath_.empty()) throw std::invalid_argument("Enter a preset path.");
        writeDocument(presetPath_, {{"formatVersion", 1}, {"instrument", instruments.at(activeInstrument_)}});
        status_ = "Preset saved.";
    });
    ImGui::SameLine();
    if (ImGui::Button("Load Preset")) runAction([&] {
        auto preset = readDocument(presetPath_);
        if (preset.at("formatVersion") != 1) throw std::invalid_argument("Unsupported preset format.");
        (void)decodeInstrument(preset.at("instrument"));
        record();
        const auto id = nextId(instruments, "instrument-");
        instruments[id] = std::move(preset.at("instrument"));
        activeInstrument_ = id;
        if (!project_.at("tracks").empty()) project_["tracks"][track_]["instrument"] = id;
    });
}

void Editor::mixer() {
    const Changed changed = [this] { record(); };
    auto& tracks = project_.at("tracks");
    ImGui::SeparatorText("Mixer");
    if (ImGui::BeginChild("Channel strips", {0, 147}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar)) {
        for (std::size_t i = 0; i < tracks.size(); ++i) {
            if (i != 0) ImGui::SameLine();
            ImGui::PushID(static_cast<int>(i));
            if (ImGui::BeginChild("Channel", {185, 125}, ImGuiChildFlags_Borders)) {
                auto& track = tracks.at(i);
                const auto label = track.value("name", track.at("instrument").get<std::string>());
                if (ImGui::Selectable(label.c_str(), track_ == i)) selectClip(i, 0);
                slider(track, "gain", "Gain", .6f, 0, 1, changed, "%.2f");
                slider(track, "pan", "Pan", 0, -1, 1, changed, "%.2f");
                flag(track, "mute", "Mute", false, changed);
                ImGui::SameLine();
                flag(track, "solo", "Solo", false, changed);
            }
            ImGui::EndChild();
            ImGui::PopID();
        }
    }
    ImGui::EndChild();
    if (ImGui::TreeNode("Effects")) {
        if (!tracks.empty() && ImGui::TreeNode("Selected Track Delay")) {
            auto& track = tracks.at(track_);
            if (!track.contains("delay")) {
                if (ImGui::Button("Enable Delay")) { record(); track["delay"] = {{"wet", .18}}; }
            } else {
                auto& delay = track.at("delay");
                slider(delay, "wet", "Wet##delay", 0, 0, 1, changed);
                slider(delay, "seconds", "Time (s)", .35f, .005f, 2, changed);
                slider(delay, "feedback", "Feedback", .25f, 0, .8f, changed);
            }
            ImGui::TreePop();
        }
        if (ImGui::TreeNode("Master Reverb")) {
            if (!project_.contains("reverb")) {
                if (ImGui::Button("Enable Reverb")) { record(); project_["reverb"] = {{"wet", .15}}; }
            } else {
                auto& reverb = project_.at("reverb");
                slider(reverb, "wet", "Wet##reverb", 0, 0, 1, changed);
                slider(reverb, "size", "Room Size", 1, .5f, 2, changed);
                slider(reverb, "decaySeconds", "Decay (s)", 2, .2f, 8, changed);
                slider(reverb, "dampingHz", "Damping (Hz)", 4200, 20, 20000, changed, "%.0f");
            }
            ImGui::TreePop();
        }
        ImGui::TreePop();
    }
}

} // namespace minidaw
