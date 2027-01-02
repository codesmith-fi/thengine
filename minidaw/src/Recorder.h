#pragma once

#include "Project.h"

#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace minidaw {

/** Turns played notes into patterns on one track while the song plays.
 *
 * Positions are "take time": beats that keep growing over loop rounds, so that a
 * note held across the loop point has a positive duration.
 */
class Recorder {
public:
    Recorder(const Json& project, std::size_t track, bool overwrite);
    /// Take time for the rendered song position, minus what has not been heard yet.
    double time(double renderedBeat, double latencyBeats);
    /// Call every frame before the notes of the frame. Overwrite erases old notes here.
    void advance(Json& project, double time);
    void noteOn(std::uint32_t id, int pitch, float velocity, double time);
    /// Writes the note into the project. Ignores IDs that are not sounding.
    void noteOff(Json& project, std::uint32_t id, double time);
    /// End the sounding notes.
    void finish(Json& project, double time);
    /// Snap the note starts that follow to this grid in beats. Zero keeps them as played.
    void setGrid(double beats) { grid_ = beats; }
    /// True when advance() has something to write at this time.
    [[nodiscard]] bool due(double time) const;
    /// Write a controller value into the lane of an automation target. The lane
    /// keeps one point per 1/32 beat, and points that the move passes are replaced.
    void control(Json& project, const AutomationTarget& target, float value, double time);
    /// False when the track or the song length changed, which ends the take.
    [[nodiscard]] bool matches(const Json& project) const;
    /// The latest take time, for when the transport has stopped.
    [[nodiscard]] double latest() const { return latest_; }
    [[nodiscard]] std::size_t track() const { return track_; }
    [[nodiscard]] bool overwrite() const { return overwrite_; }

private:
    struct Open { std::uint32_t id; int pitch; float velocity; double time; };
    struct Pending { Open note; double duration; };
    std::optional<std::size_t> place(Json& project, double beat, double duration);
    void sweep(Json& project, double time);
    void erase(Json& project, double from, double to);
    void add(Json& project, const Open& note, double duration);
    /// Song position of a take time. Rounds after the first one skip the intro.
    [[nodiscard]] double position(double time) const;
    /// Whole rounds to take off before snapping a take time to a grid.
    [[nodiscard]] double shift(double time) const;

    std::vector<Open> open_;
    /// Notes whose snapped end is ahead of the playhead, where they would sound twice.
    std::vector<Pending> pending_;
    std::string controlTarget_;
    double controlTime_ = 0;
    double grid_ = 0;
    std::set<std::string> takes_; ///< Patterns that this take may lengthen.
    std::string instrument_;
    std::size_t track_;
    std::size_t tracks_;
    double length_;
    double loopStart_;
    double bar_;
    bool overwrite_;
    double previousBeat_ = 0;
    double latest_ = 0;
    double rounds_ = 0;
    double start_ = -1; ///< Take time of the first frame.
    double swept_ = 0; ///< Overwrite has erased up to this take time.
};

/// Move the note onsets of a pattern to the nearest grid line. Returns true if any moved.
bool quantizeNotes(Json& pattern, double grid);

} // namespace minidaw
