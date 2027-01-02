#pragma once

#include "thengine/audio/RealtimeMusic.h"
#include "thengine/nlohmann/json.hpp"

#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace minidaw {

using Json = nlohmann::json;

struct Score {
    thengine::audio::MusicSequence sequence;
    thengine::audio::MusicLoopEffects effects;
    bool loop = true;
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

/// What the mixer makes audible for one track, with solo resolved into mute.
struct TrackMixer {
    thengine::audio::MusicTrackMix mix;
    thengine::audio::synth::DelaySettings delay;
    double delayBeats = 0; ///< Above zero, the delay time follows the tempo.
};
struct MixerSettings {
    std::vector<TrackMixer> tracks;
    thengine::audio::synth::ReverbSettings reverb;
};
[[nodiscard]] MixerSettings decodeMixer(const Json& project);

/// Where a looping song returns to, in beats. Zero when the project has no intro,
/// or when the song is now too short for the stored value, which stays unchanged.
[[nodiscard]] double loopStartBeats(const Json& project);

/** Keeps a playback slot for every track while tracks are added and removed. A new
 * track gets a slot of its own, and a track that undo brings back gets its old one.
 */
class TrackMap {
public:
    TrackMap() = default;
    explicit TrackMap(const Json& tracks);
    /// Call after every edit that changes the number of tracks.
    void follow(const Json& tracks);
    /// Current track index of each slot, or empty while the track is removed.
    [[nodiscard]] const std::vector<std::optional<std::size_t>>& current() const { return current_; }

private:
    Json tracks_ = Json::array();
    std::vector<std::optional<std::size_t>> current_;
    std::vector<Json> removed_;
};

Json newProject();
Json importSoundtrack(Json source);
Json exportSoundtrack(const Json& project);
Json readDocument(const std::filesystem::path& path);
void writeDocument(const std::filesystem::path& path, const Json& document);
Score compileScore(const Json& project, bool audition = false);
/// True when two projects have the same notes, automation, tempo, length and track
/// instruments. Mixer settings and the instruments' sounds may differ.
[[nodiscard]] bool sameArrangement(const Json& a, const Json& b);
/// Whether the song starts over at its end. Projects without the setting loop.
[[nodiscard]] bool loops(const Json& project);
thengine::audio::MusicInstrument decodeInstrument(const Json& patch);
/// Rename a patch and point its tracks at the new name. Throws, without changes,
/// when the name is empty, taken, longer than 64 bytes or contains '#'.
void renameInstrument(Json& project, const std::string& from, const std::string& to);
/// Store the instrument `from` as it is now under the new name `to`, and put
/// `original` back in `from`. The tracks keep playing `from`. Throws like
/// renameInstrument, also when `to` is `from`.
void saveInstrumentAs(Json& project, const std::string& from, const std::string& to, Json original);
std::string nextId(const Json& objects, const std::string& prefix);
std::string addPattern(Json& project, double length);
void addTrack(Json& project);
Json copyTrack(const Json& project, std::size_t track);
/// Remove a track and keep the other tracks' ducking pointed at their sources.
void removeTrack(Json& project, std::size_t track);
/// Update one track object after the track at `removed` is gone. Ducking from it is dropped.
void forgetTrack(Json& track, std::size_t removed);
std::size_t pasteTrack(Json& project, const Json& clipboard);
/// The name the editor shows for a track: its own, or else its instrument.
[[nodiscard]] std::string trackName(const Json& track);
/// Append an independent copy of a track, named "<name> - copy" and numbered when
/// that is taken. Returns its index. Throws, without changes, when there is no room.
std::size_t duplicateTrack(Json& project, std::size_t track);
/// Name a track, without the spaces around the name. Throws, without changes, when
/// nothing is left or it is longer than 64 bytes.
void renameTrack(Json& project, std::size_t track, const std::string& name);
std::size_t placePattern(Json& project, std::size_t track, const std::string& id, double beat);
/// Add an unplaced copy of a pattern, named "<id> - copy" and numbered when that
/// is taken. Returns its ID.
std::string duplicatePattern(Json& project, const std::string& id);
/// Change a pattern's ID and point its clips at the new one. The spaces around the
/// new ID are dropped and the result is returned. Throws, without changes, when it
/// is empty, taken, longer than 64 bytes or contains '#'.
std::string renamePattern(Json& project, const std::string& from, const std::string& to);
/// Remove a pattern and every clip that plays it.
void removePattern(Json& project, const std::string& id);
std::size_t pastePattern(Json& project, std::size_t track, const Json& pattern, double beat);
std::string makeUnique(Json& project, std::size_t track, std::size_t clip);

} // namespace minidaw
