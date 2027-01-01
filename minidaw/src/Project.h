#pragma once

#include "thengine/audio/MusicSequencer.h"
#include "thengine/nlohmann/json.hpp"

#include <filesystem>
#include <string>

namespace minidaw {

using Json = nlohmann::json;

struct Score {
    thengine::audio::MusicSequence sequence;
    thengine::audio::MusicLoopEffects effects;
};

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
