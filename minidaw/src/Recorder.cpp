#include "Recorder.h"

#include <algorithm>
#include <cmath>
#include <map>

namespace minidaw {
namespace {

constexpr double kEpsilon = 1e-6;
constexpr double kShortestNote = .02;
constexpr std::size_t kNoteLimit = 4096;

double songLength(const Json& project) {
    thengine::audio::MusicSequence song;
    const auto meter = project.value("timeSignature", Json::object());
    song.timeSignature = {meter.value("numerator", 4), meter.value("denominator", 4)};
    song.loopBars = project.value("loopBars", 0u);
    song.loopBeats = project.at("loopBeats").get<double>();
    return thengine::audio::musicLoopBeats(song);
}

struct Span { double start; double end; };

Span span(const Json& project, const Json& clip) {
    const auto start = clip.at("beat").get<double>();
    const auto& pattern = project.at("patterns").at(clip.at("pattern").get<std::string>());
    return {start, start + pattern.at("length").get<double>()};
}

// Give the clip a pattern of its own before it changes, so other placements keep theirs.
std::string ownPattern(Json& project, std::size_t track, std::size_t clip) {
    const auto id = project.at("tracks").at(track).at("clips").at(clip).at("pattern").get<std::string>();
    std::size_t uses = 0;
    for (const auto& other : project.at("tracks"))
        for (const auto& placed : other.at("clips")) uses += placed.at("pattern") == id;
    return uses > 1 ? makeUnique(project, track, clip) : id;
}

} // namespace

Recorder::Recorder(const Json& project, std::size_t track, bool overwrite)
    : instrument_(project.at("tracks").at(track).at("instrument").get<std::string>()),
      track_(track), tracks_(project.at("tracks").size()), length_(songLength(project)),
      overwrite_(overwrite) {
    const auto meter = project.value("timeSignature", Json::object());
    bar_ = thengine::audio::musicBeatsPerBar({meter.value("numerator", 4), meter.value("denominator", 4)});
    // An empty pattern that is placed once, as on a new track, may grow with the take.
    std::map<std::string, int> uses;
    for (const auto& other : project.at("tracks"))
        for (const auto& clip : other.at("clips")) ++uses[clip.at("pattern").get<std::string>()];
    for (const auto& clip : project.at("tracks").at(track).at("clips")) {
        const auto id = clip.at("pattern").get<std::string>();
        const auto& pattern = project.at("patterns").at(id);
        if (uses[id] == 1 && pattern.at("notes").empty() && pattern.value("automation", Json::array()).empty())
            takes_.insert(id);
    }
}

bool Recorder::matches(const Json& project) const {
    const auto& tracks = project.at("tracks");
    return tracks.size() == tracks_ && tracks.at(track_).at("instrument") == instrument_ &&
           std::abs(songLength(project) - length_) < kEpsilon;
}

double Recorder::time(double renderedBeat, double latencyBeats) {
    if (renderedBeat < previousBeat_ - length_ / 2) rounds_ += length_;
    previousBeat_ = renderedBeat;
    latest_ = std::max({latest_, 0.0, rounds_ + renderedBeat - latencyBeats});
    return latest_;
}

bool Recorder::due(double time) const {
    return std::ranges::any_of(pending_, [&](const Pending& p) { return p.note.time + p.duration <= time; });
}

void Recorder::advance(Json& project, double time) {
    sweep(project, time);
    for (std::size_t i = 0; i < pending_.size();) {
        if (pending_[i].note.time + pending_[i].duration > time) {
            ++i;
            continue;
        }
        const auto pending = pending_[i];
        pending_.erase(pending_.begin() + static_cast<std::ptrdiff_t>(i));
        add(project, pending.note, pending.duration);
    }
}

void Recorder::sweep(Json& project, double time) {
    if (start_ < 0) {
        start_ = swept_ = time;
        if (!overwrite_) return;
        // An old note that sounds into the take ends where the take begins.
        const double beat = std::fmod(time, length_);
        auto& clips = project.at("tracks").at(track_).at("clips");
        for (std::size_t c = 0; c < clips.size(); ++c) {
            const double local = beat - clips.at(c).at("beat").get<double>();
            const auto rings = [&](const Json& note) {
                const auto onset = note.at(0).get<double>();
                return onset < local - kEpsilon && onset + note.at(1).get<double>() > local + kEpsilon;
            };
            const auto& notes = project.at("patterns").at(clips.at(c).at("pattern").get<std::string>()).at("notes");
            if (std::ranges::none_of(notes, rings)) continue;
            const auto id = ownPattern(project, track_, c);
            for (auto& note : project.at("patterns").at(id).at("notes"))
                if (rings(note)) note.at(1) = local - note.at(0).get<double>();
        }
        return;
    }
    const double from = swept_;
    if (!overwrite_ || time <= from) return;
    if (time - from >= length_) erase(project, 0, length_);
    else if (const double a = std::fmod(from, length_), b = a + (time - from); b <= length_) erase(project, a, b);
    else {
        erase(project, a, length_);
        erase(project, 0, b - length_);
    }
    swept_ = time;
}

void Recorder::erase(Json& project, double from, double to) {
    auto& clips = project.at("tracks").at(track_).at("clips");
    for (std::size_t c = 0; c < clips.size(); ++c) {
        const double offset = clips.at(c).at("beat").get<double>();
        const auto inside = [&](const Json& note) {
            const double beat = offset + note.at(0).get<double>();
            return beat >= from && beat < to;
        };
        const auto& notes = project.at("patterns").at(clips.at(c).at("pattern").get<std::string>()).at("notes");
        if (std::ranges::none_of(notes, inside)) continue;
        const auto id = ownPattern(project, track_, c);
        auto& owned = project.at("patterns").at(id).at("notes").get_ref<Json::array_t&>();
        std::erase_if(owned, inside);
    }
}

void Recorder::noteOn(std::uint32_t id, int pitch, float velocity, double time) {
    open_.push_back({id, pitch, velocity, time});
}

void Recorder::noteOff(Json& project, std::uint32_t id, double time) {
    const auto found = std::ranges::find(open_, id, &Open::id);
    if (found == open_.end()) return;
    auto note = *found;
    open_.erase(found);
    const double duration = std::clamp(time - note.time, kShortestNote, length_);
    if (grid_ > 0) note.time = std::round(note.time / grid_) * grid_;
    if (note.time + duration > time + kEpsilon) pending_.push_back({note, duration});
    else add(project, note, duration);
}

void Recorder::finish(Json& project, double time) {
    advance(project, time);
    while (!open_.empty()) noteOff(project, open_.front().id, time);
    for (const auto& pending : pending_) add(project, pending.note, pending.duration);
    pending_.clear();
}

void Recorder::add(Json& project, const Open& note, double duration) {
    std::size_t count = 0;
    for (const auto& track : project.at("tracks"))
        for (const auto& clip : track.at("clips"))
            count += project.at("patterns").at(clip.at("pattern").get<std::string>()).at("notes").size();
    if (count >= kNoteLimit) throw std::runtime_error("The song has no room for more notes.");

    double beat = std::fmod(note.time, length_);
    if (beat > length_ - kEpsilon) beat = 0; // Snapped onto the loop point.
    const auto target = place(project, beat, duration);
    const auto id = ownPattern(project, track_, *target);
    auto& clips = project.at("tracks").at(track_).at("clips");
    const double offset = clips.at(*target).at("beat").get<double>();
    project.at("patterns").at(id).at("notes").push_back(
        Json::array({beat - offset, duration, note.pitch, note.velocity}));
}

// The clip that takes something at this beat, made or lengthened when none covers it.
std::optional<std::size_t> Recorder::place(Json& project, double beat, double duration) {
    auto& clips = project.at("tracks").at(track_).at("clips");
    // The gap around the note, if no clip covers it.
    Span gap{0, length_};
    std::optional<std::size_t> target;
    for (std::size_t c = 0; c < clips.size() && !target; ++c) {
        const auto placed = span(project, clips.at(c));
        if (beat >= placed.start - kEpsilon && beat < placed.end - kEpsilon) target = c;
        else if (placed.end <= beat + kEpsilon) gap.start = std::max(gap.start, placed.end);
        else gap.end = std::min(gap.end, placed.start);
    }
    const double barEnd = (std::floor((beat + std::min(duration, bar_) - kEpsilon) / bar_) + 1) * bar_;
    if (!target) {
        // Lengthen this take's pattern in the same gap, or else start a new one.
        for (std::size_t c = 0; c < clips.size(); ++c) {
            const auto placed = span(project, clips.at(c));
            const auto id = clips.at(c).at("pattern").get<std::string>();
            if (!takes_.contains(id) || std::abs(placed.end - gap.start) > kEpsilon) continue;
            project.at("patterns").at(id).at("length") = std::min(gap.end, barEnd) - placed.start;
            target = c;
            break;
        }
    }
    if (!target) {
        // A new pattern starts at the bar where the take started, when that is in this gap.
        const double first = std::fmod(std::max(0.0, start_), length_);
        const double from = std::max(gap.start, std::floor(std::min(first, beat) / bar_ + kEpsilon) * bar_);
        const auto id = addPattern(project, std::min(gap.end, barEnd) - from);
        takes_.insert(id);
        clips.push_back({{"pattern", id}, {"beat", from}});
        target = clips.size() - 1;
    }
    return target;
}

void Recorder::control(Json& project, const AutomationTarget& target, float value, double time) {
    constexpr double kStep = .125;
    const double slot = std::floor(time / kStep + kEpsilon) * kStep;
    const double beat = std::fmod(slot, length_);
    const auto clip = place(project, beat, kStep);
    const auto id = ownPattern(project, track_, *clip);
    const double offset = project.at("tracks").at(track_).at("clips").at(*clip).at("beat").get<double>();
    auto& pattern = project.at("patterns").at(id);
    if (!pattern.contains("automation")) pattern["automation"] = Json::array();
    auto& lanes = pattern.at("automation");
    auto lane = std::ranges::find_if(lanes, [&](const Json& item) { return item.at("target") == target.id; });
    if (lane == lanes.end()) {
        lanes.push_back({{"target", target.id}, {"points", Json::array()}});
        lane = lanes.end() - 1;
    }
    auto& points = lane->at("points").get_ref<Json::array_t&>();
    const double local = beat - offset;
    // While the same control keeps moving, it replaces what it passes over.
    const bool moving = controlTarget_ == target.id && time - controlTime_ < bar_;
    const double from = moving ? std::floor(controlTime_ / kStep + kEpsilon) * kStep + kStep - (slot - local) : local;
    std::erase_if(points, [&](const Json& point) {
        const auto at = point.at(0).get<double>();
        return at > std::min(from, local) - kEpsilon && at < local + kStep - kEpsilon;
    });
    const auto after = std::ranges::find_if(points, [&](const Json& point) { return point.at(0).get<double>() > local; });
    points.insert(after, Json::array({local, std::clamp(value, target.minimum, target.maximum), lane->value("linear", true)}));
    controlTarget_ = target.id;
    controlTime_ = time;
}

bool quantizeNotes(Json& pattern, double grid) {
    const auto length = pattern.at("length").get<double>();
    bool moved = false;
    for (auto& note : pattern.at("notes")) {
        const auto onset = note.at(0).get<double>();
        double snapped = std::round(onset / grid) * grid;
        if (snapped >= length - kEpsilon) snapped = std::max(0.0, std::ceil(length / grid - kEpsilon) - 1) * grid;
        if (std::abs(snapped - onset) < kEpsilon) continue;
        note.at(0) = snapped;
        moved = true;
    }
    return moved;
}

} // namespace minidaw
