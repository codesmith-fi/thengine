#pragma once

#include "thengine/audio/MusicSequencer.h"
#include "thengine/nlohmann/json.hpp"

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace minidaw {

using Json = nlohmann::json;

struct Score {
    thengine::audio::MusicSequence sequence;
    thengine::audio::MusicLoopEffects effects;
};

/// A pattern lane controls one target. Project JSON stores the ID and display-scale values.
struct AutomationTarget {
    const char* id;
    const char* label;
    const char* format; ///< printf format for one value.
    float minimum;
    float maximum;
    std::optional<thengine::audio::MusicParameter> parameter; ///< Empty for the mixer targets.
};
[[nodiscard]] std::span<const AutomationTarget> automationTargets();
/// Null for a target this version does not know. Its lane stays in the project unchanged.
[[nodiscard]] const AutomationTarget* findAutomationTarget(std::string_view id);

Json newProject();
Json importSoundtrack(Json source);
Json exportSoundtrack(const Json& project);
Json readDocument(const std::filesystem::path& path);
void writeDocument(const std::filesystem::path& path, const Json& document);
Score compileScore(const Json& project, bool audition = false);
thengine::audio::MusicInstrument decodeInstrument(const Json& patch);
std::string nextId(const Json& objects, const std::string& prefix);
std::string addPattern(Json& project, double length);
void addTrack(Json& project);
Json copyTrack(const Json& project, std::size_t track);
std::size_t pasteTrack(Json& project, const Json& clipboard);
std::size_t placePattern(Json& project, std::size_t track, const std::string& id, double beat);
std::size_t pastePattern(Json& project, std::size_t track, const Json& pattern, double beat);
std::string makeUnique(Json& project, std::size_t track, std::size_t clip);

} // namespace minidaw
