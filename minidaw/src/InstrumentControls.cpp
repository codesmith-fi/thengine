#include "InstrumentControls.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "misc/cpp/imgui_stdlib.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <optional>
#include <string>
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

/// The one text field that can be open at a time.
struct Entry {
    ImGuiID id = 0;
    std::string text, initial;
    int opened = 0, seen = 0;
    bool focus = false;
};
Entry entry;

/// True while the control of this id is a text field. Opens the field when the control's area is
/// clicked for typing.
bool typing(ImGuiID id, ImVec2 size, bool doubleClick, const char* format, double value) {
    const int frame = ImGui::GetFrameCount();
    // A field whose control was not drawn on the last frame is gone, e.g. with its window.
    if (entry.id != 0 && (frame < entry.seen || frame > entry.seen + 1)) entry.id = 0;
    if (entry.id == id) return true;
    const auto p = ImGui::GetCursorScreenPos();
    const bool click = ImGui::IsMouseClicked(ImGuiMouseButton_Right) ||
        (ImGui::GetIO().KeyCtrl && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) ||
        (doubleClick && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left));
    if (!click || (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) || !ImGui::IsWindowHovered() ||
        !ImGui::IsMouseHoveringRect(p, {p.x + size.x, p.y + size.y}))
        return false;
    char text[32];
    std::snprintf(text, sizeof text, format, value);
    entry = {id, text, text, frame, frame, true};
    return true;
}

/// Draws the open field. Returns the number once the user has entered one.
std::optional<double> field(const char* label, double low, double high) {
    entry.seen = ImGui::GetFrameCount();
    // The opening click may move the window, as on a knob's dial, so wait until the button is up.
    const bool waiting = entry.focus && ImGui::IsAnyMouseDown();
    if (entry.focus && !waiting) {
        ImGui::SetKeyboardFocusHere();
        entry.focus = false;
        entry.opened = entry.seen;
    }
    ImGui::InputText(label, &entry.text, ImGuiInputTextFlags_AutoSelectAll);
    if (ImGui::IsItemActive()) ImGui::SetTooltip("%g to %g", low, high);
    // A field that never got the keyboard closes too.
    if (!ImGui::IsItemDeactivated() && (waiting || ImGui::IsItemActive() || entry.seen < entry.opened + 3)) return {};
    entry.id = 0;
    // Escape restores the initial text. The stored value may be more precise than it, so keep that.
    if (entry.text == entry.initial) return {};
    auto text = entry.text;
    std::replace(text.begin(), text.end(), ',', '.');
    text.erase(0, text.find_first_not_of(" +"));
    text.erase(text.find_last_not_of(' ') + 1);
    double number = 0;
    const auto* end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, number);
    if (result.ec != std::errc{} || result.ptr != end || !std::isfinite(number)) return {};
    return std::clamp(number, low, high);
}

ImVec2 frameSize() { return {ImGui::CalcItemWidth(), ImGui::GetFrameHeight()}; }

/// The part of a value format that is the number, e.g. "%.2f" of "%.2f s".
std::string numberFormat(std::string_view format) {
    return std::string(format.substr(0, format.find_first_of("fd") + 1));
}

template <class Control>
bool floatControl(const char* label, float* value, float low, float high, const char* format, bool doubleClick,
                  Control control) {
    if (!typing(ImGui::GetID(label), frameSize(), doubleClick, numberFormat(format).c_str(), *value))
        return control();
    const auto number = field(label, low, high);
    if (!number || static_cast<float>(*number) == *value) return false;
    *value = static_cast<float>(*number);
    return true;
}

template <class Control>
bool intControl(const char* label, int* value, int low, int high, bool doubleClick, Control control) {
    if (!typing(ImGui::GetID(label), frameSize(), doubleClick, "%.0f", *value)) return control();
    const auto number = field(label, low, high);
    if (!number || std::lround(*number) == *value) return false;
    *value = static_cast<int>(std::lround(*number));
    return true;
}

// ImGui's own text input stores every keystroke, so it stays off.
constexpr ImGuiSliderFlags controlFlags = ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_NoInput;

void knob(Json& env, Stage stage, const Changed& changed) {
    const auto [field, name, lo, hi] = stage;
    float value = env.value(field, 0.f);
    const auto p = ImGui::GetCursorScreenPos();
    const char* format = hi == 1 ? "%.3f" : "%.3f s";
    const auto id = ImGui::GetID(field);
    const bool typed = typing(id, {68, 89}, true, "%.3f", value);
    if (typed) {
        ImGui::SetCursorScreenPos({p.x, p.y + 68});
        ImGui::SetNextItemWidth(68);
        const auto number = minidaw::field((std::string("##") + field).c_str(), lo, hi);
        if (number && static_cast<float>(*number) != value) {
            changed();
            env[field] = value = static_cast<float>(*number);
        }
        ImGui::SetCursorScreenPos(p);
        ImGui::Dummy({68, 89});
    } else {
        ImGui::InvisibleButton(field, {68, 89});
        if (ImGui::IsItemHovered())
            ImGui::SetTooltip("Drag vertically. Shift for fine adjustment.\nRight-click to type a value.");
    }
    if (!typed && ImGui::IsItemActive()) {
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
    std::snprintf(text, sizeof text, format, value);
    d->AddText({center.x - ImGui::CalcTextSize(name).x / 2, p.y}, IM_COL32_WHITE, name);
    if (!typed) d->AddText({center.x - ImGui::CalcTextSize(text).x / 2, p.y + 72}, mint, text);
}
} // namespace

bool sliderFloat(const char* label, float* value, float low, float high, const char* format) {
    return floatControl(label, value, low, high, format, false,
                        [&] { return ImGui::SliderFloat(label, value, low, high, format, controlFlags); });
}

bool sliderInt(const char* label, int* value, int low, int high, const char* format) {
    return intControl(label, value, low, high, false,
                      [&] { return ImGui::SliderInt(label, value, low, high, format, controlFlags); });
}

bool dragFloat(const char* label, float* value, float speed, float low, float high, const char* format) {
    return floatControl(label, value, low, high, format, true,
                        [&] { return ImGui::DragFloat(label, value, speed, low, high, format, controlFlags); });
}

bool dragInt(const char* label, int* value, float speed, int low, int high) {
    return intControl(label, value, low, high, true,
                      [&] { return ImGui::DragInt(label, value, speed, low, high, "%d", controlFlags); });
}

std::array<float, 5> envelopeX(const Json& env, float segment) {
    // Each time stage has its own square-root scale to keep short attacks editable.
    const auto length = [&](int i) { return segment * std::sqrt(env.value(stages[i].field, 0.f) / 10); };
    const float delay = length(0), attack = delay + length(1), decay = attack + length(2);
    const float held = decay + segment; // Sustain lasts as long as the note, so its width is fixed.
    return {delay, attack, decay, held, held + length(4)};
}

void amplitude(Json& env, const Changed& changed) {
    const auto p = ImGui::GetCursorScreenPos();
    const float width = std::max(240.f, ImGui::GetContentRegionAvail().x - 388);
    grid(p, width, 94);
    auto* d = ImGui::GetWindowDrawList();
    const float segment = (width - 20) / 5;
    const auto offsets = envelopeX(env, segment);
    const float left = p.x + 10;
    const float top = p.y + 10, bottom = top + 74;
    const float sustain = bottom - 74 * env.value("sustain", 0.f);
    const ImVec2 points[] = {{left + offsets[0], bottom},
                             {left + offsets[1], top},
                             {left + offsets[2], sustain},
                             {left + offsets[3], sustain},
                             {left + offsets[4], bottom}};
    ImVec2 last{left, bottom};
    ImGui::Dummy({width, 94});
    for (int i = 0; i < 5; ++i) {
        const auto point = points[i];
        d->AddLine(last, point, mint, 2);
        last = point;
        ImGui::SetCursorScreenPos({point.x - 8, point.y - 8});
        ImGui::PushID(i);
        // Short stages put points on top of each other. The later one takes the mouse, so that dragging
        // it away uncovers the earlier one.
        ImGui::SetNextItemAllowOverlap();
        ImGui::InvisibleButton("handle", {16, 16});
        const auto [field, name, lo, hi] = stages[i];
        if (ImGui::IsItemHovered()) ImGui::SetTooltip("%s", name);
        if (ImGui::IsItemActive() && ImGui::IsMouseDragging(0)) {
            const auto mouse = ImGui::GetMousePos();
            const float start = i == 0 ? left : points[i - 1].x;
            float t = std::clamp((mouse.x - start) / segment, 0.f, 1.f);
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

float uiScale() { return ImGui::GetFontSize() / 13.0f; } // 13 is the size of ImGui's default font.

unsigned trackColor(std::size_t track) {
    constexpr std::array colors{IM_COL32(59, 113, 152, 255), IM_COL32(61, 123, 107, 255),
                                IM_COL32(115, 93, 158, 255), IM_COL32(150, 106, 66, 255)};
    return colors[track % colors.size()];
}

bool fader(const char* id, float& value, float width, float height) {
    const float s = uiScale();
    const float capHeight = 22 * s;
    const auto p = ImGui::GetCursorScreenPos();
    const float top = p.y + capHeight / 2, travel = height - capHeight;
    const float x = p.x + width / 2;
    ImGui::InvisibleButton(id, {width, height});
    const float mouse = ImGui::GetIO().MousePos.y;
    auto* grab = ImGui::GetStateStorage()->GetFloatRef(ImGui::GetItemID());
    if (ImGui::IsItemActivated()) {
        // Keep the cap under the pointer. A click outside the cap moves it there.
        const float offset = mouse - (top + travel * (1 - value));
        *grab = std::abs(offset) <= capHeight / 2 ? offset : 0;
    }
    bool edited = false;
    if (ImGui::IsItemActive()) {
        const float next = std::clamp(1 - (mouse - *grab - top) / travel, 0.f, 1.f);
        // Ignore the rounding error of a cap that has not moved.
        edited = std::abs(next - value) * travel > .01f;
        if (edited) value = next;
    }
    const bool lit = ImGui::IsItemActive() || ImGui::IsItemHovered();
    const float y = top + travel * (1 - value);
    auto* d = ImGui::GetWindowDrawList();
    for (int i = 0; i <= 10; ++i) {
        const float tick = top + travel * i / 10, length = (i % 5 ? 4.f : 8.f) * s;
        for (const float side : {-1.f, 1.f})
            d->AddLine({x + side * 9 * s, tick}, {x + side * (9 * s + length), tick}, IM_COL32(67, 84, 105, 255), s);
    }
    d->AddRectFilled({x - 3 * s, top}, {x + 3 * s, top + travel}, panel, 3 * s);
    d->AddRectFilled({x - 1.5f * s, y}, {x + 1.5f * s, top + travel}, mint, 1.5f * s);
    const ImVec2 low{x - 13 * s, y - capHeight / 2}, high{x + 13 * s, y + capHeight / 2};
    d->AddRectFilled({low.x + 1, low.y + 2}, {high.x + 1, high.y + 2}, IM_COL32(0, 0, 0, 110), 4 * s);
    d->AddRectFilled(low, high, lit ? IM_COL32(222, 231, 242, 255) : IM_COL32(184, 197, 214, 255), 4 * s);
    d->AddRectFilled({low.x, y}, high, IM_COL32(0, 0, 0, 38), 4 * s, ImDrawFlags_RoundCornersBottom);
    d->AddLine({low.x + 3 * s, y}, {high.x - 3 * s, y}, IM_COL32(24, 34, 47, 255), 2 * s);
    return edited;
}

bool panKnob(float& pan) {
    const float s = uiScale();
    const float size = 36 * s;
    const auto p = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("pan", {size, size});
    const bool active = ImGui::IsItemActive(), hovered = ImGui::IsItemHovered();
    const float before = pan;
    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) pan = 0;
    else if (active) {
        const auto& io = ImGui::GetIO();
        pan = std::clamp(pan - io.MouseDelta.y * (io.KeyShift ? .001f : .01f), -1.f, 1.f);
    }
    if (active || hovered) {
        const int percent = static_cast<int>(std::lround(std::abs(pan) * 100));
        if (percent == 0) ImGui::SetTooltip("Pan: center\nDrag vertically. Shift for fine adjustment.");
        else ImGui::SetTooltip("Pan: %d%% %s\nDouble-click to center.", percent, pan < 0 ? "left" : "right");
    }
    auto* d = ImGui::GetWindowDrawList();
    const ImVec2 center{p.x + size / 2, p.y + size / 2};
    constexpr float middle = 4.712389f;
    const float angle = middle + 2.36f * pan;
    d->AddCircleFilled(center, 12 * s, active || hovered ? IM_COL32(66, 86, 108, 255) : IM_COL32(49, 65, 83, 255));
    d->PathArcTo(center, 16 * s, middle - 2.36f, middle + 2.36f);
    d->PathStroke(IM_COL32(67, 84, 105, 255), 0, 3 * s);
    if (pan != 0) {
        d->PathArcTo(center, 16 * s, std::min(middle, angle), std::max(middle, angle));
        d->PathStroke(mint, 0, 3 * s);
    }
    d->AddLine(center, {center.x + 11 * s * std::cos(angle), center.y + 11 * s * std::sin(angle)}, mint, 2 * s);
    return pan != before;
}

bool lamp(const char* label, bool on, unsigned color, const char* tooltip) {
    const float s = uiScale();
    const float width = 28 * s, height = 20 * s;
    const auto p = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton(label, {width, height});
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) ImGui::SetTooltip("%s", tooltip);
    auto* d = ImGui::GetWindowDrawList();
    const ImVec2 end{p.x + width, p.y + height};
    d->AddRectFilled(p, end, on ? color : panel, 4 * s);
    d->AddRect(p, end, hovered ? mint : IM_COL32(67, 84, 105, 255), 4 * s);
    const auto text = ImGui::CalcTextSize(label);
    d->AddText({p.x + (width - text.x) / 2, p.y + (height - text.y) / 2},
               on ? IM_COL32(20, 26, 36, 255) : IM_COL32(167, 186, 211, 255), label);
    return clicked;
}
} // namespace minidaw
