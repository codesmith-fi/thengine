#pragma once

#include "Project.h"

#include <cstddef>
#include <filesystem>
#include <string>

// The preset bank is MiniDAW's own collection of instruments, grouped by category. It is
// stored apart from songs. A song gets a copy of a preset, so songs never depend on it.
//
// {"formatVersion": 1, "kind": "minidawPresetBank",
//  "groups": [{"name": "Pads",
//              "presets": [{"name": "Star Pad", "type": "synth", "instrument": {...}}]}]}
//
// "type" tells what "instrument" holds. Presets of a type this version does not know stay
// in the bank unchanged, but a song cannot use them.

namespace minidaw {

/// The preset type of the built-in synthesizer, also assumed when a preset has no type.
inline constexpr const char* kSynthPreset = "synth";

Json newPresetBank();
/// Throws when the file cannot be read or is not a bank that this version understands.
Json readPresetBank(const std::filesystem::path& path);

// The edits below throw without changing the bank when a name is not allowed.
std::size_t addPresetGroup(Json& bank, const std::string& name);
void renamePresetGroup(Json& bank, std::size_t group, const std::string& name);
/// Removes the group and its presets.
void removePresetGroup(Json& bank, std::size_t group);
/// Adds a copy of the instrument at the end of the group. A taken name gets a number.
std::size_t addPreset(Json& bank, std::size_t group, const std::string& name, const Json& instrument,
                      const std::string& type = kSynthPreset);
/// The group with this name, added when the bank does not have it.
std::size_t presetGroup(Json& bank, const std::string& name);
void renamePreset(Json& bank, std::size_t group, std::size_t preset, const std::string& name);
void removePreset(Json& bank, std::size_t group, std::size_t preset);
/// Moves a preset to the end of another group and returns its new index.
std::size_t movePreset(Json& bank, std::size_t group, std::size_t preset, std::size_t target);
[[nodiscard]] bool usablePreset(const Json& preset);
/// True when the name contains the search text. The case of ASCII letters is ignored.
[[nodiscard]] bool presetMatches(const Json& preset, const std::string& search);
/// Gives the track the preset's sound and returns the name of the song's instrument. An
/// instrument with the same name and sound is reused, otherwise the song gets a new one.
std::string usePreset(Json& project, std::size_t track, const Json& preset);
/// Removes a song instrument that no track plays when the bank has it unchanged, so presets
/// that were only tried do not pile up in the song. Edited instruments stay.
void dropUnusedPreset(Json& project, const Json& bank, const std::string& name);

} // namespace minidaw
