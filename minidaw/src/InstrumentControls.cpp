#include "InstrumentControls.h"
#include "imgui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace minidaw {
namespace {
constexpr auto mint = IM_COL32(92, 228, 198, 255);
constexpr auto amber = IM_COL32(255, 184, 104, 255);
constexpr auto panel = IM_COL32(13, 22, 32, 255);

void grid(ImVec2 p, float w, float h) {
    auto* d = ImGui::GetWindowDrawList();
    d->AddRectFilled(p, {p.x + w, p.y + h}, panel, 5);
    for (int i = 1; i < 12; ++i)
        d->AddLine({p.x + w * i / 12, p.y}, {p.x + w * i / 12, p.y + h}, IM_COL32(34, 48, 62, 255));
    for (int i = 1; i < 4; ++i)
        d->AddLine({p.x, p.y + h * i / 4}, {p.x + w, p.y + h * i / 4}, IM_COL32(34, 48, 62, 255));
}

struct Stage {
    const char* field;
    const char* name;
    float minimum;
    float maximum;
};
constexpr Stage stages[] = {{"delay", "Delay", 0, 10},
                            {"attack", "Attack", .001f, 10},
                            {"decay", "Decay", 0, 10},
                            {"sustain", "Sustain", 0, 1},
                            {"release", "Release", .001f, 10}};

void knob(Json& env, Stage stage, const Changed& changed) {
    const auto [field, name, lo, hi] = stage;
    float value = env.value(field, 0.f);
    const auto p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton(field, {68, 89});
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Drag vertically. Shift for fine adjustment.");
    if (ImGui::IsItemActive()) {
        const auto& io = ImGui::GetIO();
        const float delta = -io.MouseDelta.y * (io.KeyShift ? .0005f : .005f);
        const float next = std::clamp(value + delta * (hi == 1 ? 1 : std::max(.2f, value * 5)), lo, hi);
        if (next != value) {
            changed();
            env[field] = value = next;
        }
    }
    const float fraction = hi == 1 ? value : std::sqrt(value / hi);
    auto* d = ImGui::GetWindowDrawList();
    ImVec2 center{p.x + 34, p.y + 44};
    const float angle = 2.35f + 4.72f * fraction;
    d->AddCircleFilled(center, 20, IM_COL32(49, 65, 83, 255));
    d->PathArcTo(center, 24, 2.35f, 7.07f);
    d->PathStroke(IM_COL32(67, 84, 105, 255), 0, 3);
    d->PathArcTo(center, 24, 2.35f, angle);
    d->PathStroke(mint, 0, 3);
    d->AddLine(center, {center.x + 18 * std::cos(angle), center.y + 18 * std::sin(angle)}, mint, 2);
    char text[24];
    std::snprintf(text, sizeof text, hi == 1 ? "%.3f" : "%.3f s", value);
    d->AddText({center.x - ImGui::CalcTextSize(name).x / 2, p.y}, IM_COL32_WHITE, name);
    d->AddText({center.x - ImGui::CalcTextSize(text).x / 2, p.y + 72}, mint, text);
}
} // namespace

void amplitude(Json& env, const Changed& changed) {
    const auto p = ImGui::GetCursorScreenPos();
    const float width = std::max(240.f, ImGui::GetContentRegionAvail().x - 388);
    grid(p, width, 94);
    auto* d = ImGui::GetWindowDrawList();
    const float segment = (width - 20) / 5;
    const auto x = [&](int i) { return p.x + 10 + segment * (i + std::sqrt(env.value(stages[i].field, 0.f) / 10)); };
    const float top = p.y + 10, bottom = top + 74;
    const float sustain = bottom - 74 * env.value("sustain", 0.f);
    // Each time stage has its own square-root scale to keep short attacks editable.
    const ImVec2 points[] = {
        {x(0), bottom}, {x(1), top}, {x(2), sustain}, {p.x + 10 + 3.5f * segment, sustain}, {x(4), bottom}};
    ImVec2 last{p.x + 10, bottom};
    ImGui::Dummy({width, 94});
    for (int i = 0; i < 5; ++i) {
        const auto point = points[i];
        d->AddLine(last, point, mint, 2);
        last = point;
        ImGui::SetCursorScreenPos({point.x - 8, point.y - 8});
        ImGui::PushID(i);
        ImGui::InvisibleButton("handle", {16, 16});
        const auto [field, name, lo, hi] = stages[i];
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", name);
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
            const auto mouse = ImGui::GetMousePos();
            float t = std::clamp((mouse.x - p.x - 10) / segment - i, 0.f, 1.f);
            float next = std::clamp(i == 3 ? (bottom - mouse.y) / 74 : hi * t * t, lo, hi);
            if (next != env.value(field, 0.f)) {
                changed();
                env[field] = next;
            }
        }
        d->AddCircleFilled(point, 5, ImGui::IsItemHovered() ? amber : mint);
        ImGui::PopID();
    }
    ImGui::SetCursorScreenPos({p.x + width + 10, p.y});
    for (auto stage : stages) {
        knob(env, stage, changed);
        if (std::string_view(stage.field) != "release") ImGui::SameLine();
    }
    ImGui::SetCursorScreenPos({p.x, p.y + 98});
    ImGui::Dummy({0, 0});
}

void waveCards(Json& source, const Changed& changed) {
    auto* d = ImGui::GetWindowDrawList();
    for (const char* name : {"sine", "triangle", "saw", "pulse", "noise"}) {
        const auto p = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton(name, {70, 48})) {
            changed();
            source["waveform"] = name;
        }
        const bool active = source.contains("waveform") && source.at("waveform") == name;
        const auto ink = active ? mint : IM_COL32(167, 186, 211, 255);
        d->AddRectFilled(p, {p.x + 70, p.y + 48}, active ? IM_COL32(24, 64, 68, 255) : panel, 5);
        if (active || ImGui::IsItemHovered()) d->AddRect(p, {p.x + 70, p.y + 48}, mint, 5);
        ImVec2 last;
        const std::string_view type(name);
        for (int i = 0; i <= 54; ++i) {
            float t = i / 54.f;
            float y = type == "sine"       ? std::sin(6.283185f * t)
                      : type == "triangle" ? 1 - 4 * std::abs(t - .5f)
                      : type == "saw"      ? 2 * t - 1
                      : type == "pulse"    ? (t < source.value("pulseWidth", .5f) ? 1.f : -1.f)
                                           : ((i * 73 + i * i * 31) % 89) / 44.f - 1;
            ImVec2 point{p.x + 8 + i, p.y + 16 - 10 * y};
            if (i) d->AddLine(last, point, ink, 1.6f);
            last = point;
        }
        d->AddText({p.x + 35 - ImGui::CalcTextSize(name).x / 2, p.y + 30}, ink, name);
        ImGui::SameLine();
    }
}

void filterGraph(const Json& filter) {
    const auto p = ImGui::GetCursorScreenPos();
    float width = ImGui::GetContentRegionAvail().x;
    ImGui::Dummy({width, 82});
    grid(p, width, 82);
    auto* d = ImGui::GetWindowDrawList();
    for (bool peak : {true, false}) {
        auto cutoff = [&](const char* base, const char* end) {
            float target = filter.value(end, 0.f);
            return peak && target > 0 ? target : filter.value(base, 0.f);
        };
        float hp = cutoff("highPassHz", "highPassPeakHz"), lp = cutoff("lowPassHz", "lowPassPeakHz");
        float r = filter.value("resonance", 0.f);
        float bp = cutoff("bandPassHz", "bandPassPeakHz");
        ImVec2 last;
        for (int i = 0; i <= 128; ++i) {
            float t = i / 128.f, hz = 20 * std::pow(1000.f, t);
            float gain = hz / std::hypot(hz, hp);
            if (bp > 0) {
                float ratio = hz / bp;
                gain *= ratio / std::hypot(1 - ratio * ratio, ratio * std::lerp(1.414214f, .25f, r));
            }
            if (lp > 0) {
                float f = hz / lp;
                gain *=
                    std::lerp(1 / std::hypot(1.f, f), 1 / std::hypot(1 - f * f, f * std::lerp(1.414214f, .25f, r)), r);
            }
            ImVec2 point{p.x + width * t, p.y + std::clamp(24 - 30 * std::log10(gain), 3.f, 59.f)};
            if (i) d->AddLine(last, point, peak ? amber : mint, 2);
            last = point;
        }
    }
    d->AddText({p.x + 6, p.y + 63}, mint, "20 Hz    Base");
    d->AddText({p.x + 115, p.y + 63}, amber, "Envelope peak");
    d->AddText({p.x + width - 53, p.y + 63}, mint, "20 kHz");
}
} // namespace minidaw
