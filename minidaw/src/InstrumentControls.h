#pragma once

#include "Project.h"
#include <array>
#include <cstddef>
#include <functional>

namespace minidaw {
using Changed = std::function<void()>;
void amplitude(Json& env, const Changed& changed);
/// Horizontal positions of the delay, attack, decay, sustain and release points of the envelope
/// graph, from its left end. A stage of zero seconds is zero wide; 10 seconds is one `segment`.
std::array<float, 5> envelopeX(const Json& env, float segment);
void filterGraph(const Json& filter);
void waveCards(Json& source, const Changed& changed);

/// ImGui's sliders and drag fields, with typing: right-click or Ctrl+click turns the control into a
/// text field, as does double-click on a drag field. Enter or leaving the field stores the number,
/// limited to [low, high]. Escape, or text that is not a number, keeps the old value.
bool sliderFloat(const char* label, float* value, float low, float high, const char* format = "%.3f");
bool sliderInt(const char* label, int* value, int low, int high, const char* format = "%d");
bool dragFloat(const char* label, float* value, float speed, float low, float high, const char* format = "%.3f");
bool dragInt(const char* label, int* value, float speed, int low, int high);

/// Current font size relative to the base size. The controls below grow with it.
float uiScale();
/// Packed ImGui color that identifies a track in the arrangement and the mixer.
unsigned trackColor(std::size_t track);
/// Channel fader in [0, 1]. Clicking the slot moves the cap there. True when the value changed.
bool fader(const char* id, float& value, float width, float height);
/// Pan knob in [-1, 1]. Double-click centers it. True when the value changed.
bool panKnob(float& pan);
/// Small square switch that fills with the given color while on. True when clicked.
bool lamp(const char* label, bool on, unsigned color, const char* tooltip);
} // namespace minidaw
