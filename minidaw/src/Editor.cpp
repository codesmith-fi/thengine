#include "Editor.h"
#include "InstrumentControls.h"

#include "imgui.h"
#include "misc/cpp/imgui_stdlib.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <tuple>
#include <utility>

namespace minidaw {
namespace {

constexpr ImU32 kGrid = IM_COL32(62, 76, 96, 140);
constexpr ImU32 kHead = IM_COL32(242, 207, 123, 255);
constexpr ImU32 kNote = IM_COL32(164, 140, 239, 255);
constexpr ImU32 kCurve = IM_COL32(101, 202, 180, 255);

constexpr float kKeyWidth = 48;
// Beats of Off, 1/4, 1/8, 1/16, 1/32, 1/8T and 1/16T.
constexpr std::array kInputGrids{0.0, 1.0, .5, .25, .125, 1.0 / 3, 1.0 / 6};
constexpr float kPatternListWidth = 176;
constexpr float kMinTrackHeight = 96;
constexpr float kMinEditorHeight = 220;
constexpr float kGroupGap = 22;
constexpr float kSplitterHeight = 8;
double quantize(double beat, double step) { return std::floor(beat / step + 1e-6) * step; }
const char* noteName(int pitch) {
    constexpr std::array names{"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return names[pitch % 12];
}

void grid(ImDrawList* draw, ImVec2 origin, float height, float scale, double length,
          double interval, double bar, bool labels = false) {
    for (double beat = 0; beat <= length; beat += interval) {
        const float x = origin.x + static_cast<float>(beat) * scale;
        if (x < draw->GetClipRectMin().x || x > draw->GetClipRectMax().x) continue;
        const double barIndex = beat / bar;
        const bool strong = std::abs(barIndex - std::round(barIndex)) < 1e-6;
        draw->AddLine({x, origin.y}, {x, origin.y + height}, kGrid, strong ? 1.5f : .65f);
        if (labels && strong)
            draw->AddText({x + 5, origin.y + 4}, IM_COL32(147, 161, 181, 255),
                          std::to_string(static_cast<int>(std::round(barIndex)) + 1).c_str());
    }
}

// Orders "pattern-2" before "pattern-10".
auto naturalKey(const std::string& id) {
    const auto last = id.find_last_not_of("0123456789");
    const auto split = last == std::string::npos ? 0 : last + 1;
    return std::tuple(id.substr(0, split), id.size() - split, id.substr(split));
}

// Explain a lane that the instrument cannot express. Null when it is audible.
const char* inactiveReason(const AutomationTarget& target, const Json& patch) {
    using thengine::audio::MusicParameter;
    if (!target.parameter) return nullptr;
    const auto instrument = decodeInstrument(patch);
    const auto& pair = instrument.oscillators;
    const auto& filter = instrument.filter;
    const auto source = [&](const auto& accepts) {
        return pair && (accepts(pair->a) || (pair->bEnabled && accepts(pair->b)));
    };
    const auto pulse = [](const auto& partial) {
        return partial.waveform == thengine::audio::MusicWaveform::Pulse;
    };
    switch (*target.parameter) {
    case MusicParameter::Pitch: return nullptr;
    case MusicParameter::FilterCutoff:
        return filter.lowPassHz || filter.highPassHz || filter.bandPassHz
            ? nullptr : "No effect until the instrument has a filter.";
    case MusicParameter::FilterResonance:
        return filter.lowPassHz || filter.bandPassHz
            ? nullptr : "No effect until the instrument has a low-pass or band-pass filter.";
    case MusicParameter::PulseWidth:
        return source([&](const auto& osc) { return pulse(osc.partial); }) ||
               (!pair && std::ranges::any_of(instrument.partials, pulse))
            ? nullptr : "No effect until the instrument has a pulse wave.";
    case MusicParameter::VibratoDepth:
        return source([](const auto& osc) { return osc.vibrato && osc.vibrato->depthCents != 0; })
            ? nullptr : "No effect until an oscillator has vibrato.";
    case MusicParameter::OscillatorBLevel:
        return pair && pair->bEnabled ? nullptr : "No effect until oscillator B is enabled.";
    }
    return nullptr;
}

double barBeats(const Json& project) {
    const auto meter = project.value("timeSignature", Json::object());
    return thengine::audio::musicBeatsPerBar({meter.value("numerator", 4), meter.value("denominator", 4)});
}

// A group of toolbar controls follows the previous one behind a divider, and starts a new line
// when its width, measured on the last frame, does not fit.
// A window in the middle of the main one, opened when the question is first asked.
bool beginQuestion(const char* title, bool& opening) {
    if (opening) ImGui::OpenPopup(title);
    opening = false;
    const auto* view = ImGui::GetMainViewport();
    ImGui::SetNextWindowViewport(view->ID);
    ImGui::SetNextWindowPos(view->GetCenter(), ImGuiCond_Appearing, {.5f, .5f});
    return ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize);
}

// The name field of a rename window. True when the user accepts the name.
bool nameField(std::string& name, bool& cancel) {
    if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
    ImGui::SetNextItemWidth(260);
    bool accept = ImGui::InputText("Name", &name,
                                   ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    accept = ImGui::Button("OK") || accept;
    ImGui::SameLine();
    cancel = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape);
    return accept;
}

void beginGroup(const char* id, bool first = false) {
    if (!first) {
        const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
        const float width = ImGui::GetStateStorage()->GetFloat(ImGui::GetID(id));
        const ImVec2 end = ImGui::GetItemRectMax();
        if (end.x + kGroupGap + width <= right) {
            ImGui::SameLine(0, kGroupGap);
            const auto at = ImGui::GetCursorScreenPos();
            ImGui::GetWindowDrawList()->AddLine({at.x - kGroupGap / 2, at.y + 2},
                {at.x - kGroupGap / 2, at.y + ImGui::GetFrameHeight() - 2}, ImGui::GetColorU32(ImGuiCol_Separator));
        }
    }
    ImGui::BeginGroup();
}

void endGroup(const char* id) {
    ImGui::EndGroup();
    ImGui::GetStateStorage()->SetFloat(ImGui::GetID(id), ImGui::GetItemRectSize().x);
}

// Names the control or buttons that follow on the same line.
void caption(const char* text) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextDisabled("%s", text);
    ImGui::SameLine();
}

} // namespace

Editor::Editor() : project_(newProject()), saved_(project_.dump()) { selectClip(0, 0); }
void Editor::initializeAudio() {
    if (!playback_.initialize()) status_ = "Audio device unavailable. Editing and rendering are available.";
}

void Editor::open(const std::filesystem::path& path) {
    auto document = readDocument(path);
    const bool soundtrack = document.contains("schemaVersion");
    if (soundtrack) document = importSoundtrack(std::move(document));
    else (void)compileScore(document);
    takes_.clear();
    countingTrack_.reset();
    playback_.stop();
    // Ducking names a track of the project that it was copied from.
    if (trackClipboard_) trackClipboard_->at("track").erase("ducking");
    project_ = std::move(document);
    saved_ = project_.dump();
    windows_.clear(); previewInstrument_.clear(); undo_.clear();
    redo_.clear();
    auto destination = path;
    if (soundtrack) destination.replace_extension(".minidaw.json");
    path_ = destination.string();
    selectClip(0, 0);
    if (!activePattern_.empty()) selectPattern(activePattern_);
    status_ = soundtrack ? "Emberborn soundtrack imported." : "Project opened.";
}

void Editor::record() {
    const auto item = ImGui::IsItemActive() ? ImGui::GetItemID() : 0u;
    const auto frame = ImGui::GetFrameCount();
    const bool continuingDrag = item != 0 && item == lastEditItem_ && frame <= lastEditFrame_ + 1 &&
                                ImGui::IsMouseDragging(ImGuiMouseButton_Left);
    lastEditItem_ = item;
    lastEditFrame_ = frame;
    if (continuingDrag) return;
    if (undo_.size() == 64) undo_.erase(undo_.begin());
    undo_.push_back(project_);
    redo_.clear();
}

void Editor::setVolume(int volume) {
    if (project_.at("volume") == volume) return;
    record();
    project_["volume"] = volume;
    playback_.setVolume(volume);
}

void Editor::undo() {
    stopRecording();
    if (undo_.empty()) return;
    redo_.push_back(std::move(project_));
    project_ = std::move(undo_.back());
    undo_.pop_back();
    reselect();
}

void Editor::redo() {
    stopRecording();
    if (redo_.empty()) return;
    undo_.push_back(std::move(project_));
    project_ = std::move(redo_.back());
    redo_.pop_back();
    reselect();
}

void Editor::runAction(const std::function<void()>& action) {
    try { action(); }
    catch (const std::exception& e) { status_ = e.what(); }
}

double Editor::loopBeats() const {
    const auto bars = project_.value("loopBars", 0u);
    return bars ? bars * barBeats(project_) : project_.at("loopBeats").get<double>();
}

void Editor::selectPattern(const std::string& id) {
    activePattern_ = id;
    note_ = -1;
    drag_.reset();
    const auto& notes = project_.at("patterns").at(id).at("notes");
    if (!notes.empty()) {
        const auto first = std::ranges::min_element(notes, {}, [](const Json& n) { return n.at(0).get<double>(); });
        bottomPitch_ = std::clamp(first->at(2).get<int>() - 6, 0, 104);
    }
}

void Editor::selectClip(std::size_t track, int clip) {
    if (project_.at("tracks").empty()) {
        track_ = 0;
        clip_ = -1;
        activePattern_.clear();
        activeInstrument_ = project_.at("instruments").begin().key();
        return;
    }
    track_ = std::min(track, project_.at("tracks").size() - 1);
    const auto& item = project_.at("tracks").at(track_);
    activeInstrument_ = item.at("instrument").get<std::string>();
    const auto& clips = item.at("clips");
    clip_ = clips.empty() ? -1 : std::clamp(clip, 0, static_cast<int>(clips.size()) - 1);
    activePattern_.clear();
    if (clip_ >= 0) selectPattern(clips.at(clip_).at("pattern").get<std::string>());
}

void Editor::showPattern(const std::string& id) {
    const auto& tracks = project_.at("tracks");
    const auto plays = [&](std::size_t t, int c) {
        return tracks.at(t).at("clips").at(c).at("pattern") == id;
    };
    // Stay on the current clip or track when it plays the pattern.
    if (track_ < tracks.size() && clip_ >= 0 && plays(track_, clip_)) {
        selectPattern(id);
        return;
    }
    for (std::size_t i = 0; i <= tracks.size(); ++i) {
        const auto t = i == 0 ? track_ : i - 1;
        if (t >= tracks.size()) continue;
        for (int c = 0; c < static_cast<int>(tracks.at(t).at("clips").size()); ++c)
            if (plays(t, c)) {
                selectClip(t, c);
                return;
            }
    }
    clip_ = -1;
    selectPattern(id);
}

void Editor::reselect() {
    const auto unplaced = clip_ < 0 ? activePattern_ : std::string();
    selectClip(track_, clip_);
    if (project_.at("patterns").contains(unplaced)) showPattern(unplaced);
}

std::string Editor::trackInstrument() const {
    const auto& tracks = project_.at("tracks");
    return track_ < tracks.size() ? tracks.at(track_).at("instrument").get<std::string>() : activeInstrument_;
}

void Editor::audition(int pitch, const std::string& instrument, int key, std::optional<float> velocity,
                      std::optional<std::size_t> track, const std::string& device) {
    if (pitch < 0 || pitch > 127) return;
    runAction([&] {
        playback_.setVolume(project_.at("volume").get<int>());
        const auto& patch = project_.at("instruments").at(instrument);
        const float strength = velocity.value_or(previewVelocity_);
        const auto id = playback_.noteOn(decodeInstrument(patch), pitch, strength);
        if (!id) return;
        // The computer keyboard records on the selected track.
        if (key > 0) track = takes_.empty() ? countingTrack_ : takes_.front().track();
        held_.push_back({id, key, instrument, patch, pitch, ImGui::GetTime(), strength, false, track, device});
        if (key && track && !takes_.empty()) {
            auto& take = joinTake(*track);
            take.noteOn(id, pitch, strength, takeTime(take));
        }
    });
}

void Editor::releaseNotes() {
    std::erase_if(held_, [this](const HeldNote& note) {
        const bool down = note.key < 0 ? !note.ended || pedals_.contains(note.device)
            : note.key ? ImGui::IsKeyDown(static_cast<ImGuiKey>(note.key))
                       : ImGui::IsMouseDown(ImGuiMouseButton_Left);
        if (!down) release(note.id);
        return !down;
    });
}

void Editor::release(std::uint32_t id) {
    playback_.noteOff(id);
    // Only the take that has the note writes it.
    for (auto& take : takes_) runAction([&] {
        const double now = takeTime(take);
        editTake([&](Json& project) { take.noteOff(project, id, now); });
    });
}

std::string Editor::playedInstrument(const std::string& fallback) const {
    // A take plays the instrument of its track.
    const auto track = takes_.empty() ? countingTrack_ : std::optional(takes_.front().track());
    return track && *track < project_.at("tracks").size()
        ? project_.at("tracks").at(*track).at("instrument").get<std::string>() : fallback;
}

Recorder* Editor::take(std::size_t track) {
    const auto found = std::ranges::find(takes_, track, &Recorder::track);
    return found == takes_.end() ? nullptr : &*found;
}

Recorder& Editor::joinTake(std::size_t track) {
    if (auto* found = take(track)) return *found;
    auto& joined = takes_.emplace_back(project_, track, overwrite_);
    joined.setGrid(kInputGrids.at(static_cast<std::size_t>(inputGrid_)));
    const double now = takeTime(joined);
    editTake([&](Json& project) { joined.advance(project, now); });
    if (overwrite_) {
        std::set<std::size_t> silent;
        for (const auto& each : takes_) silent.insert(each.track());
        playback_.silence(std::move(silent));
    }
    return joined;
}

std::optional<std::size_t> Editor::inputTrack(const std::string& device) const {
    const auto& tracks = project_.at("tracks");
    for (std::size_t i = 0; i < tracks.size() && !device.empty(); ++i)
        if (tracks[i].value("midiInput", "") == device) return i;
    return {};
}

bool Editor::selectedController(const std::string& device) const {
    if (controller_ == "off") return false;
    if (device.empty()) return true;
    return device == (controller_.empty() && midiInput_ ? midiInput_->preferred() : controller_);
}

void Editor::pollMidi() {
    if (!midiInput_) return;
    midiMessages_.clear();
    midiInput_->poll(midiMessages_);
    for (const auto& message : midiMessages_) midi(message);
}

void Editor::midi(const MidiMessage& incoming) {
    auto message = incoming;
    if (message.type == MidiMessage::Type::NoteOn && message.value == 0) message.type = MidiMessage::Type::NoteOff;
    const int key = -1 - (message.channel * 128 + message.number);
    const auto same = [&](const HeldNote& note) { return note.key == key && note.device == message.device; };
    const auto own = inputTrack(message.device);
    if (message.type == MidiMessage::Type::NoteOn || message.type == MidiMessage::Type::NoteOff) {
        // A new strike ends the note that the pedal still holds on the same key.
        std::erase_if(held_, [&](const HeldNote& note) {
            const bool again = message.type == MidiMessage::Type::NoteOn && same(note);
            if (again) release(note.id);
            return again;
        });
        if (message.type == MidiMessage::Type::NoteOff) {
            for (auto& note : held_)
                if (same(note)) note.ended = true;
            return;
        }
        std::optional<std::size_t> track = own;
        std::string instrument;
        if (own) {
            instrument = project_.at("tracks").at(*own).at("instrument").get<std::string>();
        } else {
            if (!selectedController(message.device)) return;
            track = takes_.empty() ? countingTrack_ : takes_.front().track();
            instrument = playedInstrument(
                project_.at("instruments").contains(previewInstrument_) ? previewInstrument_ : trackInstrument());
        }
        if (project_.at("instruments").contains(instrument))
            audition(message.number, instrument, key, message.value / 127.0f, track, message.device);
        return;
    }
    if (message.number == 64) {
        if (message.value >= 64) pedals_.insert(message.device);
        else pedals_.erase(message.device);
        return;
    }
    const auto* target = findAutomationTarget(controlLane_);
    if (!target || takes_.empty() || !playback_.playing() || (!own && !selectedController(message.device))) return;
    const auto track = own.value_or(takes_.front().track());
    if (!takes_.front().matches(project_)) return;
    const float value = std::lerp(target->minimum, target->maximum, message.value / 127.0f);
    runAction([&] {
        auto& take = joinTake(track);
        const double now = takeTime(take);
        editTake([&](Json& project) { take.control(project, *target, value, now); });
    });
}

void Editor::syncNotes() {
    const auto& instruments = project_.at("instruments");
    for (auto& note : held_) {
        const auto patch = instruments.find(note.instrument);
        if (patch == instruments.end() || *patch == note.patch) continue;
        if (playback_.setNoteInstrument(note.id, decodeInstrument(*patch))) note.patch = *patch;
    }
}

void Editor::keys() {
    const auto& io = ImGui::GetIO();
    if (io.WantTextInput || export_.shown() || request_.kind != Request::Kind::None) return;
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z, false)) io.KeyShift ? redo() : undo();
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y, false)) redo();
    const auto instrument = playedInstrument(previewInstrument_);
    if (io.KeyCtrl || io.KeyAlt || instrument.empty() || !project_.at("instruments").contains(instrument)) return;
    constexpr std::array lower{ImGuiKey_A, ImGuiKey_Z, ImGuiKey_S, ImGuiKey_X, ImGuiKey_D, ImGuiKey_F,
        ImGuiKey_V, ImGuiKey_G, ImGuiKey_B, ImGuiKey_H, ImGuiKey_N, ImGuiKey_J, ImGuiKey_K,
        ImGuiKey_Comma, ImGuiKey_L, ImGuiKey_Period, ImGuiKey_Semicolon};
    constexpr std::array upper{ImGuiKey_Q, ImGuiKey_2, ImGuiKey_W, ImGuiKey_3, ImGuiKey_E, ImGuiKey_R,
        ImGuiKey_5, ImGuiKey_T, ImGuiKey_6, ImGuiKey_Y, ImGuiKey_7, ImGuiKey_U, ImGuiKey_I,
        ImGuiKey_9, ImGuiKey_O, ImGuiKey_0, ImGuiKey_P};
    for (int i = 0; i < static_cast<int>(lower.size()); ++i) {
        if (ImGui::IsKeyPressed(lower[i], false)) audition(48 + i, instrument, lower[i]);
        if (ImGui::IsKeyPressed(upper[i], false)) audition(60 + i, instrument, upper[i]);
    }
}

double Editor::takeTime(Recorder& take) {
    if (!playback_.playing()) return take.latest();
    // The keyboard is read once per frame, so a press is half a frame old on average.
    const double frame = ImGui::GetIO().DeltaTime * .5 * project_.at("bpm").get<double>() / 60;
    return take.time(playback_.beat(), playback_.latencyBeats() + frame);
}

void Editor::editTake(const std::function<void(Json&)>& edit) {
    auto next = project_;
    edit(next);
    if (next == project_) return;
    if (!takeChanged_) {
        if (undo_.size() == 64) undo_.erase(undo_.begin());
        undo_.push_back(takeStart_);
        redo_.clear();
        takeChanged_ = true;
        lastEditItem_ = 0;
    }
    project_ = std::move(next);
}

void Editor::startRecording() {
    if (project_.at("tracks").empty()) throw std::runtime_error("Add a track to record on.");
    if (playback_.playing()) {
        if (!playback_.live()) throw std::runtime_error("Restart playback before you record.");
        countingTrack_ = track_;
        beginTake();
        return;
    }
    playback_.setVolume(project_.at("volume").get<int>());
    playback_.countIn(project_);
    countingTrack_ = track_;
    status_.clear();
}

void Editor::beginTake() {
    const auto track = countingTrack_.value();
    countingTrack_.reset();
    takes_.clear();
    takeStart_ = project_;
    takeChanged_ = false;
    playback_.setMetronome(metronome_);
    joinTake(track);
}

void Editor::updateRecording() {
    if (countingTrack_) {
        if (!playback_.countingIn() || *countingTrack_ >= project_.at("tracks").size()) {
            countingTrack_.reset();
        } else if (playback_.countedIn()) {
            playback_.play(project_);
            if (!playback_.live()) {
                countingTrack_.reset();
                playback_.stop();
                throw std::runtime_error("This song is too dense to record over.");
            }
            beginTake();
            // A note that started just before the first beat belongs to the take.
            for (const auto& note : held_)
                if (note.key && note.track && !note.ended && ImGui::GetTime() - note.since < .15)
                    joinTake(*note.track).noteOn(note.id, note.pitch, note.velocity, 0);
        }
        return;
    }
    if (takes_.empty()) return;
    if (!playback_.playing() ||
        !std::ranges::all_of(takes_, [&](const Recorder& take) { return take.matches(project_); })) {
        stopRecording();
        return;
    }
    playback_.setMetronome(metronome_);
    for (auto& take : takes_) {
        const double now = takeTime(take);
        if (take.overwrite() || take.due(now)) editTake([&](Json& project) { take.advance(project, now); });
    }
}

void Editor::stopRecording() {
    if (countingTrack_) {
        countingTrack_.reset();
        if (playback_.countingIn()) playback_.stop();
    }
    if (takes_.empty()) return;
    for (auto& take : takes_) {
        if (!take.matches(project_)) continue;
        runAction([&] {
            const double now = takeTime(take);
            editTake([&](Json& project) { take.finish(project, now); });
        });
    }
    const auto track = takes_.front().track();
    takes_.clear();
    playback_.silence({});
    playback_.setMetronome(false);
    // Show what was recorded.
    if (takeChanged_ && track < project_.at("tracks").size())
        selectClip(track, track == track_ ? std::max(0, clip_) : 0);
}

void Editor::recordingControls() {
    const bool active = !takes_.empty() || countingTrack_;
    if (active) {
        ImGui::PushStyleColor(ImGuiCol_Button, {.75f, .18f, .2f, 1});
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, {.85f, .26f, .28f, 1});
    }
    const char* label = countingTrack_ ? "Count-in###rec" : !takes_.empty() ? "Recording###rec" : "Rec###rec";
    const bool pressed = ImGui::Button(label);
    if (active) ImGui::PopStyleColor(2);
    ImGui::SetItemTooltip("Play the selected track's instrument on the computer keyboard.");
    if (pressed) {
        if (active) stopRecording();
        else runAction([&] { startRecording(); });
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!takes_.empty());
    ImGui::SetNextItemWidth(110);
    int mode = overwrite_;
    if (ImGui::Combo("##record-mode", &mode, "Mix\0Overwrite\0")) overwrite_ = mode == 1;
    ImGui::SetItemTooltip("Mix adds notes. Overwrite replaces the notes of the recorded span, rests included.");
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::Checkbox("Metronome", &metronome_);
    ImGui::SetItemTooltip("Click while recording.");
    ImGui::SameLine();
    midiControls();
}

void Editor::midiControls() {
    if (ImGui::Button("MIDI")) ImGui::OpenPopup("midi");
    if (!ImGui::BeginPopup("midi")) return;
    const auto devices = midiInput_ ? midiInput_->devices() : std::vector<std::string>{};
    const auto automatic = "Automatic (" + (midiInput_ && !midiInput_->preferred().empty()
        ? midiInput_->preferred() : std::string("none connected")) + ")";
    const auto shown = controller_ == "off" ? std::string("Off") : controller_.empty() ? automatic : controller_;
    ImGui::SetNextItemWidth(360);
    if (ImGui::BeginCombo("Controller", shown.c_str())) {
        if (ImGui::Selectable(automatic.c_str(), controller_.empty())) controller_.clear();
        if (ImGui::Selectable("Off", controller_ == "off")) controller_ = "off";
        for (const auto& name : devices)
            if (ImGui::Selectable(name.c_str(), controller_ == name)) controller_ = name;
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("Plays the selected track. A track can have a controller of its own in its right-click menu.");
    if (midiInput_ && !midiInput_->problem().empty()) ImGui::TextWrapped("%s", midiInput_->problem().c_str());
    ImGui::SetNextItemWidth(150);
    if (ImGui::Combo("Input quantize", &inputGrid_, "Off\0""1/4\0""1/8\0""1/16\0""1/32\0""1/8T\0""1/16T\0")) {
        for (auto& take : takes_) take.setGrid(kInputGrids.at(static_cast<std::size_t>(inputGrid_)));
    }
    ImGui::SetItemTooltip("Snap the starts of recorded notes to this grid.");
    const auto* current = findAutomationTarget(controlLane_);
    ImGui::SetNextItemWidth(150);
    if (ImGui::BeginCombo("Knobs record", current ? current->label : "Nothing")) {
        if (ImGui::Selectable("Nothing", !current)) controlLane_.clear();
        for (const auto& target : automationTargets())
            if (ImGui::Selectable(target.label, controlLane_ == target.id)) controlLane_ = target.id;
        ImGui::EndCombo();
    }
    ImGui::SetItemTooltip("While recording, a knob or the mod wheel writes this automation lane.");
    ImGui::EndPopup();
}

void Editor::toolbar() {
    beginGroup("file-group", true);
    if (ImGui::Button("File")) openFilePanel_ = !openFilePanel_;
    ImGui::SameLine();
    if (ImGui::Button("Undo")) undo();
    ImGui::SameLine();
    if (ImGui::Button("Redo")) redo();
    endGroup("file-group");
    beginGroup("transport-group");
    ImGui::BeginDisabled(playback_.rendering() || playback_.playing() || playback_.countingIn());
    if (ImGui::Button("Play")) runAction([&] {
        stopRecording();
        playback_.setVolume(project_.at("volume").get<int>());
        playback_.play(project_);
        status_ = playback_.live() ? "" : "Buffered preview. Restart playback to hear edits.";
    });
    ImGui::EndDisabled();
    ImGui::SameLine();
    if (ImGui::Button("Stop")) {
        status_.clear();
        stopRecording();
        playback_.stop();
    }
    ImGui::SameLine();
    recordingControls();
    endGroup("transport-group");
    beginGroup("tempo-group");
    bool loop = loops(project_);
    if (ImGui::Checkbox("Loop", &loop)) { record(); project_["loop"] = loop; }
    ImGui::SetItemTooltip("Saved with the song. Off plays it once, in games too.");
    ImGui::SameLine();
    int bpm = static_cast<int>(std::round(project_.at("bpm").get<double>()));
    ImGui::SetNextItemWidth(125);
    if (dragInt("BPM", &bpm, .25f, 20, 300)) { record(); project_["bpm"] = std::clamp(bpm, 20, 300); }
    ImGui::SameLine();
    auto meter = project_.value("timeSignature", Json::object());
    int numerator = meter.value("numerator", 4);
    ImGui::SetNextItemWidth(60);
    if (dragInt("##numerator", &numerator, .15f, 1, 32)) {
        record(); project_["timeSignature"] = {{"numerator", std::clamp(numerator, 1, 32)}, {"denominator", meter.value("denominator", 4)}};
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(70);
    if (ImGui::BeginCombo("Meter", std::to_string(meter.value("denominator", 4)).c_str())) {
        for (const int denominator : {2, 4, 8, 16}) {
            if (ImGui::Selectable(std::to_string(denominator).c_str())) {
                record(); project_["timeSignature"] = {{"numerator", numerator}, {"denominator", denominator}};
            }
        }
        ImGui::EndCombo();
    }
    endGroup("tempo-group");

    // The second line: the sound of the selected track and the output.
    beginGroup("instrument-group", true);
    instrumentBar();
    endGroup("instrument-group");
    beginGroup("output-group");
    int volume = project_.at("volume").get<int>();
    caption("Master");
    ImGui::SetNextItemWidth(100);
    if (sliderInt("##Master", &volume, 0, 100, "%d%%")) setVolume(volume);
    ImGui::SameLine();
    if (ImGui::Button("Mixer")) mixerOpen_ = !mixerOpen_;
    ImGui::SameLine();
    if (ImGui::Button("Presets")) {
        bank_.open = !bank_.open;
        bank_.focus = bank_.open;
    }
    endGroup("output-group");
    if (project_.dump() != saved_) {
        ImGui::SameLine(0, kGroupGap);
        ImGui::TextColored({1, .77f, .43f, 1}, "Unsaved");
    }
    ImGui::Separator();

    if (openFilePanel_) {
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##project-path", "Project or soundtrack path", &path_);
        const auto perform = [&] {
            if (fileAction_ == 1) {
                takes_.clear(); countingTrack_.reset();
                playback_.stop(); project_ = newProject(); saved_ = project_.dump();
                if (trackClipboard_) trackClipboard_->at("track").erase("ducking");
                windows_.clear(); previewInstrument_.clear(); undo_.clear(); redo_.clear(); path_.clear(); selectClip(0, 0);
            } else if (fileAction_ == 2) open(path_);
        };
        const auto request = [&](int action) {
            fileAction_ = action;
            if (project_.dump() != saved_) fileConfirmation_ = true;
            else runAction(perform);
        };
        if (ImGui::Button("New")) request(1);
        ImGui::SameLine();
        if (ImGui::Button("Open")) request(2);
        ImGui::SameLine();
        if (ImGui::Button("Save Project")) runAction([&] {
            if (path_.empty()) throw std::invalid_argument("Enter a project path.");
            (void)compileScore(project_);
            writeDocument(path_, project_);
            saved_ = project_.dump();
            for (auto& entry : windows_) entry.second.original = nullptr;
            status_ = "Project saved.";
        });
        ImGui::SameLine();
        if (ImGui::Button("Export Song")) export_.open(path_);
        ImGui::SameLine();
        if (ImGui::Button("Export Emberborn JSON")) runAction([&] {
            if (path_.empty()) throw std::invalid_argument("Enter a destination path.");
            const auto destination = std::filesystem::path(path_).replace_extension(".soundtrack.json");
            (void)compileScore(project_);
            writeDocument(destination, exportSoundtrack(project_));
            status_ = "Exported " + destination.string();
        });
        if (fileConfirmation_) { ImGui::OpenPopup("Discard changes?"); fileConfirmation_ = false; }
        if (ImGui::BeginPopupModal("Discard changes?", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
            ImGui::TextUnformatted("Save the current project to keep your edits.");
            if (ImGui::Button("Discard")) { ImGui::CloseCurrentPopup(); runAction(perform); }
            ImGui::SameLine();
            if (ImGui::Button("Cancel")) ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }
}

void Editor::arrangement(float footer) {
    auto& tracks = project_.at("tracks");
    beginGroup("track-group", true);
    caption("Track");
    if (ImGui::Button("New##track")) runAction([&] { record(); addTrack(project_); selectClip(tracks.size() - 1, 0); });
    ImGui::SameLine();
    ImGui::BeginDisabled(tracks.empty());
    if (ImGui::Button("Copy##track")) trackClipboard_ = copyTrack(project_, track_);
    ImGui::SameLine();
    if (ImGui::Button("Cut##track")) {
        trackClipboard_ = copyTrack(project_, track_);
        record(); removeTrack(project_, track_); forgetTrack(trackClipboard_->at("track"), track_);
        selectClip(track_, 0);
    }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!trackClipboard_.has_value());
    if (ImGui::Button("Paste##track")) runAction([&] {
        record(); selectClip(pasteTrack(project_, *trackClipboard_), 0);
    });
    ImGui::EndDisabled();
    endGroup("track-group");

    beginGroup("pattern-group");
    caption("Pattern");
    ImGui::BeginDisabled(tracks.empty());
    if (ImGui::Button("New##pattern")) runAction([&] {
        const double length = std::min(barBeats(project_), loopBeats());
        record();
        const auto id = addPattern(project_, length);
        auto& clips = tracks.at(track_).at("clips");
        clips.push_back({{"pattern", id}, {"beat", 0.0}});
        selectClip(track_, static_cast<int>(clips.size()) - 1);
    });
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(activePattern_.empty());
    if (ImGui::Button("Copy##pattern")) patternClipboard_ = project_.at("patterns").at(activePattern_);
    ImGui::EndDisabled();
    endGroup("pattern-group");

    beginGroup("clip-group");
    caption("Clip");
    ImGui::BeginDisabled(clip_ < 0);
    if (ImGui::Button("Repeat##clip")) runAction([&] {
        const auto next = tracks.at(track_).at("clips").at(clip_).at("beat").get<double>() +
            project_.at("patterns").at(activePattern_).at("length").get<double>();
        record(); selectClip(track_, static_cast<int>(placePattern(project_, track_, activePattern_, next)));
    });
    ImGui::SameLine();
    if (ImGui::Button("Make Unique")) { record(); selectPattern(makeUnique(project_, track_, clip_)); }
    ImGui::SameLine();
    if (ImGui::Button("Cut##clip")) {
        patternClipboard_ = project_.at("patterns").at(activePattern_);
        record();
        auto& clips = tracks.at(track_).at("clips");
        clips.erase(clips.begin() + clip_);
        selectClip(track_, clip_ - 1);
    }
    ImGui::EndDisabled();
    endGroup("clip-group");

    beginGroup("view-group");
    caption("Zoom");
    ImGui::SetNextItemWidth(100);
    sliderFloat("##Zoom-arr", &arrangementScale_, 7, 85, "%.0f");
    ImGui::SameLine();
    float beats = static_cast<float>(loopBeats());
    caption(loops(project_) ? "Loop beats" : "Song beats");
    ImGui::SetNextItemWidth(80);
    if (dragFloat("##length", &beats, .1f, 1, 1500, "%.2f")) {
        record(); project_.erase("loopBars"); project_["loopBeats"] = std::clamp(beats, 1.0f, 1500.0f);
    }
    endGroup("view-group");

    // The tracks take the height set with the splitter, as far as the window allows.
    const auto controlsId = ImGui::GetID("track-controls-height");
    const float controls = ImGui::GetStateStorage()->GetFloat(controlsId, ImGui::GetFrameHeightWithSpacing());
    const float largest = std::max(kMinTrackHeight, ImGui::GetContentRegionAvail().y - footer - controls -
        kSplitterHeight - 2 * ImGui::GetStyle().ItemSpacing.y - kMinEditorHeight);
    const float visible = std::clamp(trackHeight_, kMinTrackHeight, largest);
    if (ImGui::BeginChild("Arrangement scroll", {0, visible}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar)) {
        constexpr float label = 104;
        constexpr float row = 33;
        constexpr float ruler = 23;
        const auto origin = ImGui::GetCursorScreenPos();
        const ImVec2 start{origin.x + label, origin.y};
        const auto extent = static_cast<float>(loopBeats()) * arrangementScale_;
        const auto height = ruler + row * static_cast<float>(tracks.size());
        auto* draw = ImGui::GetWindowDrawList();
        ImGui::InvisibleButton("arrangement-grid", {label + extent, height},
                               ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        grid(draw, start, height, arrangementScale_, loopBeats(), 1, barBeats(project_), true);
        const auto mouse = ImGui::GetMousePos();
        const float scroll = ImGui::GetScrollY();
        // The ruler stays on top of the scrolled tracks and takes their clicks.
        const bool onRuler = scroll > 0 && mouse.y < origin.y + scroll + ruler;
        const bool hovered = ImGui::IsItemHovered() && !onRuler;
        const bool click = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left);
        const bool dbl = click && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
        const bool destination = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
        // Bring a newly selected track into view.
        if (shownTrack_ != track_) {
            shownTrack_ = track_;
            const float top = row * static_cast<float>(track_);
            const float room = visible - ruler - 2 * ImGui::GetStyle().WindowPadding.y - ImGui::GetStyle().ScrollbarSize;
            if (top < scroll) ImGui::SetScrollY(top);
            else if (top + row > scroll + room) ImGui::SetScrollY(top + row - room);
        }
        const auto& patterns = project_.at("patterns");
        bool hit = false;
        for (std::size_t t = 0; t < tracks.size(); ++t) {
            const auto& track = tracks[t];
            const float y = start.y + ruler + t * row;
            draw->AddRectFilled({origin.x, y + 1}, {start.x - 4, y + row - 2},
                                take(t) || countingTrack_ == t
                                    ? IM_COL32(150, 45, 55, 255)
                                    : t == track_ ? IM_COL32(49, 65, 87, 255) : IM_COL32(34, 45, 61, 255), 3);
            const auto labelText = trackName(track);
            draw->AddText({origin.x + 7, y + 7}, IM_COL32_WHITE, labelText.c_str());
            const auto& clips = track.at("clips");
            for (int c = static_cast<int>(clips.size()) - 1; c >= 0; --c) {
                const auto& clip = clips.at(c);
                const auto id = clip.at("pattern").get<std::string>();
                const float x = start.x + clip.at("beat").get<float>() * arrangementScale_;
                const auto& pattern = patterns.at(id);
                const float right = x + pattern.at("length").get<float>() * arrangementScale_ - 2;
                const auto color = trackColor(t);
                draw->AddRectFilled({x, y + 2}, {right, y + row - 2}, color, 3);
                draw->PushClipRect({x, y + 2}, {right, y + row - 2}, true);
                draw->AddText({x + 5, y + 3}, IM_COL32_WHITE, id.c_str());
                for (const auto& note : pattern.at("notes")) {
                    const float nx = x + note.at(0).get<float>() * arrangementScale_;
                    const float ny = y + 19 + (12 - note.at(2).get<int>() % 12) * .75f;
                    draw->AddLine({nx, ny}, {std::min(right, nx + std::max(2.0f, note.at(1).get<float>() * arrangementScale_)), ny},
                                  IM_COL32(213, 230, 238, 175), 1.4f);
                }
                draw->PopClipRect();
                if (track_ == t && clip_ == c) draw->AddRect({x, y + 2}, {right, y + row - 2}, kHead, 3);
                if (click && !hit && mouse.x >= x && mouse.x < right && mouse.y >= y && mouse.y < y + row) {
                    selectClip(t, c);
                    hit = true;
                }
            }
            if (destination && mouse.y >= y && mouse.y < y + row) {
                selectClip(t, 0);
                if (mouse.x < start.x) ImGui::OpenPopup("Track menu");
                else placementBeat_ = static_cast<float>(std::max(0.0, quantize((mouse.x - start.x) / arrangementScale_, snap_)));
            }
            if (click && mouse.y >= y && mouse.y < y + row && !hit) {
                if (mouse.x < start.x) { selectClip(t, 0); if (dbl) openInstrument(); }
                else if (dbl) {
                    const auto beat = quantize((mouse.x - start.x) / arrangementScale_, barBeats(project_));
                    const auto length = std::min(barBeats(project_), loopBeats() - beat);
                    if (length > 0) {
                        record();
                        const auto id = addPattern(project_, length);
                        auto& destination = tracks.at(t).at("clips");
                        destination.push_back({{"pattern", id}, {"beat", beat}});
                        selectClip(t, static_cast<int>(destination.size()) - 1);
                    }
                }
            }
        }
        if (scroll > 0) {
            const auto corner = ImGui::GetWindowPos();
            const float top = origin.y + scroll;
            draw->AddRectFilled({corner.x + 1, corner.y + 1}, {corner.x + ImGui::GetWindowWidth() - 1, top + ruler},
                                ImGui::GetColorU32(ImGuiCol_WindowBg));
            grid(draw, {start.x, top}, ruler, arrangementScale_, loopBeats(), 1, barBeats(project_), true);
        }
        if (playback_.playing()) {
            const auto x = start.x + static_cast<float>(playback_.beat()) * arrangementScale_;
            draw->AddLine({x, start.y}, {x, start.y + height}, kHead, 2);
        }
        if (ImGui::BeginPopup("Track menu")) {
            if (track_ < tracks.size()) {
                using Kind = Request::Kind;
                if (ImGui::MenuItem("Duplicate")) request_ = {Kind::DuplicateTrack, track_};
                if (ImGui::MenuItem("Rename..."))
                    request_ = {Kind::RenameTrack, track_, trackName(tracks.at(track_))};
                if (ImGui::MenuItem("Delete...")) request_ = {Kind::DeleteTrack, track_};
                ImGui::Separator();
            }
            if (track_ < tracks.size() && ImGui::BeginMenu("Instrument")) {
                const auto current = tracks.at(track_).at("instrument").get<std::string>();
                for (const auto& entry : project_.at("instruments").items()) {
                    if (ImGui::MenuItem(entry.key().c_str(), nullptr, entry.key() == current) && entry.key() != current) {
                        record();
                        tracks.at(track_)["instrument"] = entry.key();
                        selectClip(track_, clip_);
                    }
                }
                ImGui::EndMenu();
            }
            if (track_ < tracks.size() && ImGui::BeginMenu("MIDI input")) {
                const auto current = tracks.at(track_).value("midiInput", "");
                const auto choose = [&](const std::string& name) {
                    if (name == current) return;
                    record();
                    if (name.empty()) tracks.at(track_).erase("midiInput");
                    else tracks.at(track_)["midiInput"] = name;
                };
                if (ImGui::MenuItem("Selected controller", nullptr, current.empty())) choose("");
                auto devices = midiInput_ ? midiInput_->devices() : std::vector<std::string>{};
                if (!current.empty() && std::ranges::find(devices, current) == devices.end()) {
                    const auto missing = current + " (not connected)";
                    ImGui::MenuItem(missing.c_str(), nullptr, true);
                }
                for (const auto& name : devices)
                    if (ImGui::MenuItem(name.c_str(), nullptr, name == current)) choose(name);
                ImGui::EndMenu();
            }
            if (ImGui::MenuItem("Preset bank...")) bank_.open = bank_.focus = true;
            ImGui::EndPopup();
        }
    }
    ImGui::EndChild();
    const float controlsTop = ImGui::GetCursorPosY();
    beginGroup("place-group", true);
    ImGui::BeginDisabled(tracks.empty());
    caption("At beat");
    ImGui::SetNextItemWidth(70);
    dragFloat("##Place at", &placementBeat_, .05f, 0, static_cast<float>(loopBeats()), "%.2f");
    ImGui::SameLine();
    ImGui::BeginDisabled(!patternClipboard_.has_value());
    if (ImGui::Button("Paste Pattern")) runAction([&] {
        record();
        selectClip(track_, static_cast<int>(pastePattern(project_, track_, *patternClipboard_, placementBeat_)));
    });
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::SetNextItemWidth(150);
    if (ImGui::BeginCombo("##place-pattern", placeSource_.empty() ? "Link a pattern" : placeSource_.c_str())) {
        for (const auto& entry : project_.at("patterns").items())
            if (ImGui::Selectable(entry.key().c_str(), entry.key() == placeSource_)) placeSource_ = entry.key();
        ImGui::EndCombo();
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!project_.at("patterns").contains(placeSource_));
    if (ImGui::Button("Place Link")) runAction([&] {
        record(); selectClip(track_, static_cast<int>(placePattern(project_, track_, placeSource_, placementBeat_)));
    });
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    endGroup("place-group");
    if (clip_ >= 0) {
        auto& clip = tracks.at(track_).at("clips").at(clip_);
        float start = clip.at("beat").get<float>();
        beginGroup("selected-group");
        caption("Clip start");
        ImGui::SetNextItemWidth(70);
        // The id keeps a typed value from landing on a clip selected while the field is open.
        ImGui::PushID(static_cast<int>(track_));
        ImGui::PushID(static_cast<int>(clip_));
        if (dragFloat("##Start", &start, .05f, 0, static_cast<float>(loopBeats()), "%.2f")) {
            record(); clip["beat"] = start;
        }
        ImGui::PopID();
        ImGui::PopID();
        ImGui::SameLine();
        caption("plays");
        ImGui::SetNextItemWidth(145);
        if (ImGui::BeginCombo("##Pattern", activePattern_.c_str())) {
            for (const auto& entry : project_.at("patterns").items()) {
                if (ImGui::Selectable(entry.key().c_str(), entry.key() == activePattern_)) {
                    record(); clip["pattern"] = entry.key(); selectPattern(entry.key());
                }
            }
            ImGui::EndCombo();
        }
        endGroup("selected-group");
    }
    ImGui::GetStateStorage()->SetFloat(controlsId, ImGui::GetCursorPosY() - controlsTop);
    splitter(visible, largest);
}

void Editor::deleteTrack(std::size_t track) {
    stopRecording();
    record();
    removeTrack(project_, track);
    if (trackClipboard_) forgetTrack(trackClipboard_->at("track"), track);
    selectClip(track, 0);
}

void Editor::deletePattern(const std::string& id) {
    stopRecording();
    record();
    const auto shown = activePattern_;
    removePattern(project_, id);
    if (placeSource_ == id) placeSource_.clear();
    drag_.reset();
    note_ = -1;
    // The clips of the track have moved, so look the selection up again.
    clip_ = -1;
    if (shown != id && project_.at("patterns").contains(shown)) showPattern(shown);
    else selectClip(track_, 0);
}

void Editor::listRequests() {
    using Kind = Request::Kind;
    const auto kind = request_.kind;
    if (kind == Kind::None) return;
    const bool ofPattern = kind == Kind::DuplicatePattern || kind == Kind::RenamePattern || kind == Kind::DeletePattern;
    if (ofPattern ? !project_.at("patterns").contains(request_.pattern)
                  : request_.track >= project_.at("tracks").size()) {
        request_ = {};
        return;
    }
    if (kind == Kind::DuplicateTrack || kind == Kind::DuplicatePattern) {
        const auto request = std::exchange(request_, {});
        auto next = project_;
        if (ofPattern) {
            const auto copy = duplicatePattern(next, request.pattern);
            record();
            project_ = std::move(next);
            showPattern(copy);
        } else {
            const auto copy = duplicateTrack(next, request.track);
            record();
            project_ = std::move(next);
            selectClip(copy, 0);
        }
        return;
    }
    const auto name = ofPattern ? request_.pattern : trackName(project_.at("tracks").at(request_.track));
    const bool renaming = kind == Kind::RenameTrack || kind == Kind::RenamePattern;
    const char* title = renaming ? (ofPattern ? "Rename pattern" : "Rename track")
                                 : (ofPattern ? "Delete pattern" : "Delete track");
    if (!beginQuestion(title, request_.opening)) {
        request_ = {};
        return;
    }
    bool done = false;
    if (renaming) {
        bool cancel = false;
        if (nameField(request_.name, cancel)) {
            try {
                // A take knows its patterns by their IDs.
                if (ofPattern) stopRecording();
                auto next = project_;
                std::string renamed;
                if (ofPattern) renamed = renamePattern(next, request_.pattern, request_.name);
                else {
                    renameTrack(next, request_.track, request_.name);
                    renamed = trackName(next.at("tracks").at(request_.track));
                }
                // The same name again is not an edit.
                if (renamed != name) {
                    record();
                    project_ = std::move(next);
                    if (ofPattern && activePattern_ == name) activePattern_ = renamed;
                    if (ofPattern && placeSource_ == name) placeSource_ = renamed;
                }
                done = true;
            } catch (const std::invalid_argument& e) { request_.problem = e.what(); }
        }
        done = done || cancel;
        // A refused name keeps the window open with the reason.
        if (!request_.problem.empty()) ImGui::TextUnformatted(request_.problem.c_str());
    } else {
        ImGui::Text("Delete the %s %s?", ofPattern ? "pattern" : "track", name.c_str());
        if (ofPattern) {
            int clips = 0;
            for (const auto& track : project_.at("tracks"))
                for (const auto& clip : track.at("clips")) clips += clip.at("pattern") == name;
            if (clips == 1) ImGui::TextUnformatted("The clip that plays it is removed too.");
            else if (clips > 1) ImGui::Text("The %d clips that play it are removed too.", clips);
        }
        const bool accept = ImGui::Button("Delete");
        ImGui::SameLine();
        done = ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape) || accept;
        if (accept) {
            if (ofPattern) deletePattern(request_.pattern);
            else deleteTrack(request_.track);
        }
    }
    if (done) {
        ImGui::CloseCurrentPopup();
        request_ = {};
    }
    ImGui::EndPopup();
}

void Editor::splitter(float visible, float largest) {
    const auto position = ImGui::GetCursorScreenPos();
    const float width = std::max(1.0f, ImGui::GetContentRegionAvail().x);
    ImGui::InvisibleButton("##splitter", {width, kSplitterHeight});
    resizing_ = ImGui::IsItemActive();
    if (ImGui::IsItemActivated()) resizeStart_ = visible;
    // A plain click keeps a height that a small window only shows in part.
    if (resizing_ && ImGui::IsMouseDragging(ImGuiMouseButton_Left, 0))
        trackHeight_ = std::clamp(resizeStart_ + ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0).y,
                                  kMinTrackHeight, largest);
    const bool hot = resizing_ || ImGui::IsItemHovered();
    if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    auto* draw = ImGui::GetWindowDrawList();
    const float middle = position.y + kSplitterHeight / 2;
    draw->AddLine({position.x, middle}, {position.x + width, middle}, hot ? kHead : kGrid, hot ? 2.0f : 1.0f);
    draw->AddRectFilled({position.x + width / 2 - 24, middle - 3}, {position.x + width / 2 + 24, middle + 3},
                        hot ? kHead : IM_COL32(100, 116, 140, 255), 3);
}

void Editor::patternList() {
    ImGui::TextUnformatted("Patterns");
    ImGui::Separator();
    if (ImGui::BeginChild("Pattern names")) {
        std::map<std::string, int> uses;
        for (const auto& track : project_.at("tracks"))
            for (const auto& clip : track.at("clips")) ++uses[clip.at("pattern").get<std::string>()];
        std::vector<std::string> ids;
        for (const auto& entry : project_.at("patterns").items()) ids.push_back(entry.key());
        std::ranges::sort(ids, {}, naturalKey);
        const bool changed = listedPattern_ != activePattern_;
        listedPattern_ = activePattern_;
        std::string picked;
        for (const auto& id : ids) {
            const int count = uses[id];
            const bool selected = id == activePattern_;
            const float right = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x;
            if (ImGui::Selectable(id.c_str(), selected)) picked = id;
            if (selected && changed && !ImGui::IsItemVisible()) ImGui::SetScrollHereY();
            if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) picked = id;
            if (ImGui::BeginPopupContextItem()) {
                using Kind = Request::Kind;
                if (ImGui::MenuItem("Duplicate")) request_ = {.kind = Kind::DuplicatePattern, .pattern = id};
                if (ImGui::MenuItem("Rename..."))
                    request_ = {.kind = Kind::RenamePattern, .name = id, .pattern = id};
                if (ImGui::MenuItem("Delete...")) request_ = {.kind = Kind::DeletePattern, .pattern = id};
                ImGui::EndPopup();
            }
            if (count == 1) continue;
            const auto note = count ? "x" + std::to_string(count) : std::string("unused");
            ImGui::SameLine(right - ImGui::CalcTextSize(note.c_str()).x);
            ImGui::TextDisabled("%s", note.c_str());
        }
        if (!picked.empty()) showPattern(picked);
    }
    ImGui::EndChild();
}

void Editor::pianoRoll() {
    if (activePattern_.empty()) {
        ImGui::TextDisabled("Select a clip or a pattern to edit it.");
        return;
    }
    auto& pattern = project_.at("patterns").at(activePattern_);
    auto& notes = pattern.at("notes");
    beginGroup("editor-title", true);
    ImGui::AlignTextToFramePadding();
    ImGui::Text("Pattern Editor  /  %s", activePattern_.c_str());
    endGroup("editor-title");
    beginGroup("editor-length");
    float length = pattern.at("length").get<float>();
    caption("Beats");
    ImGui::SetNextItemWidth(70);
    ImGui::PushID(activePattern_.c_str());
    if (dragFloat("##Beats", &length, .125f, .25f, static_cast<float>(loopBeats()), "%.2f")) {
        record(); pattern["length"] = std::clamp<double>(length, .25, loopBeats());
    }
    ImGui::PopID();
    endGroup("editor-length");
    beginGroup("editor-view");
    caption("Zoom");
    ImGui::SetNextItemWidth(86);
    sliderFloat("##Zoom-notes", &zoom_, 18, 180, "%.0f");
    ImGui::SameLine();
    caption("Lowest MIDI");
    ImGui::SetNextItemWidth(60);
    dragInt("##Lowest MIDI", &bottomPitch_, .5f, 0, 104);
    bottomPitch_ = std::clamp(bottomPitch_, 0, 104);
    endGroup("editor-view");
    beginGroup("editor-snap");
    caption("Snap");
    ImGui::SetNextItemWidth(68);
    float snap = static_cast<float>(snap_);
    if (dragFloat("##Snap", &snap, .01f, .0625f, 2.0f, "%.3f")) snap_ = std::clamp(snap, .0625f, 2.0f);
    ImGui::SameLine();
    if (ImGui::Button("Quantize")) {
        auto snapped = pattern;
        if (quantizeNotes(snapped, snap_)) { record(); pattern = std::move(snapped); }
    }
    ImGui::SetItemTooltip("Move the note starts of this pattern to the Snap grid. Undo restores them.");
    endGroup("editor-snap");
    if (note_ >= 0 && static_cast<std::size_t>(note_) < notes.size()) {
        auto& current = notes.at(note_);
        ImGui::SetNextItemWidth(135);
        float velocity = current.at(3).get<float>();
        ImGui::PushID(activePattern_.c_str());
        ImGui::PushID(static_cast<int>(note_));
        if (sliderFloat("Velocity", &velocity, 0, 1, "%.2f")) { record(); current.at(3) = velocity; }
        ImGui::PopID();
        ImGui::PopID();
        ImGui::SameLine();
        if (ImGui::Button("Delete Note")) { record(); notes.erase(notes.begin() + note_); note_ = -1; }
    }

    constexpr float row = 12;
    // Show more rows in a tall window, after leaving room for the automation lanes below.
    const auto lanes = pattern.contains("automation") ? pattern.at("automation").size() : 0;
    const float spare = ImGui::GetContentRegionAvail().y - 32 - 108 * static_cast<float>(lanes);
    const int count = std::clamp(static_cast<int>((spare - 24) / row), 24, 60);
    const float height = std::max(300.f, 24 + row * static_cast<float>(count));
    bottomPitch_ = std::min(bottomPitch_, 128 - count);
    if (ImGui::BeginChild("Roll scroll", {0, height}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar)) {
        const auto cursor = ImGui::GetCursorScreenPos();
        const ImVec2 origin{cursor.x + kKeyWidth, cursor.y};
        const auto width = static_cast<float>(length) * zoom_;
        auto* draw = ImGui::GetWindowDrawList();
        const auto mouse = ImGui::GetMousePos();
        ImGui::InvisibleButton("Piano roll", {kKeyWidth + width, row * count},
                               ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        const bool hover = ImGui::IsItemHovered();
        for (int r = 0; r < count; ++r) {
            const int pitch = bottomPitch_ + count - 1 - r;
            const float y = cursor.y + r * row;
            const bool black = std::string_view(noteName(pitch)).size() == 2;
            draw->AddRectFilled({cursor.x, y}, {origin.x - 3, y + row - 1},
                                black ? IM_COL32(69, 78, 94, 255) : IM_COL32(199, 205, 217, 255), 2);
            draw->AddRectFilled({origin.x, y}, {origin.x + width, y + row - 1},
                                black ? IM_COL32(24, 31, 44, 255) : IM_COL32(32, 41, 56, 255));
            if (pitch % 12 == 0) draw->AddText({cursor.x + 5, y - 1}, IM_COL32(30, 43, 61, 255),
                                                ("C" + std::to_string(pitch / 12 - 1)).c_str());
        }
        grid(draw, origin, row * count, zoom_, length, snap_, barBeats(project_));
        int hit = -1;
        double pointerBeat = (mouse.x - origin.x) / zoom_;
        int pointerPitch = std::clamp(bottomPitch_ + count - 1 - static_cast<int>((mouse.y - origin.y) / row), 0, 127);
        for (std::size_t n = 0; n < notes.size(); ++n) {
            const auto& note = notes[n];
            const auto pitch = note.at(2).get<int>();
            const auto beat = note.at(0).get<double>();
            const auto duration = note.at(1).get<double>();
            float x = origin.x + static_cast<float>(beat) * zoom_;
            float y = origin.y + (bottomPitch_ + count - 1 - pitch) * row;
            float w = std::max(3.0f, static_cast<float>(duration) * zoom_);
            if (hover && mouse.x >= x && mouse.x < x + w && mouse.y >= y && mouse.y < y + row) hit = static_cast<int>(n);
            if (drag_ && drag_->note == n && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
                if (drag_->resize) w = std::max(3.0f, w + mouse.x - drag_->x);
                else { x += mouse.x - drag_->x; y += mouse.y - drag_->y; }
            }
            if (pitch >= bottomPitch_ && pitch < bottomPitch_ + count) {
                draw->AddRectFilled({x + 1, y + 1}, {std::min(origin.x + width, x + w), y + row - 1}, kNote, 2);
                if (static_cast<int>(n) == note_)
                    draw->AddRect({x + 1, y + 1}, {std::min(origin.x + width, x + w), y + row - 1}, kHead, 2);
            }
        }
        if (hover && ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (hit >= 0) {
                note_ = hit;
                const auto& picked = notes.at(hit);
                const auto onset = picked.at(0).get<double>();
                const auto duration = picked.at(1).get<double>();
                drag_ = Drag{static_cast<std::size_t>(hit), onset, picked.at(2).get<int>(), mouse.x, mouse.y,
                             (onset + duration - pointerBeat) * zoom_ < 7};
            } else if (pointerBeat >= 0 && pointerBeat < length) {
                const auto beat = quantize(pointerBeat, snap_);
                record();
                notes.push_back(Json::array({beat, std::min(snap_, length - beat), pointerPitch, .75}));
                note_ = static_cast<int>(notes.size()) - 1;
                audition(pointerPitch, trackInstrument());
            } else if (pointerBeat < 0) audition(pointerPitch, trackInstrument());
        }
        if (hover && hit >= 0 && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            record(); notes.erase(notes.begin() + hit); note_ = -1; drag_.reset();
        }
        if (drag_ && ImGui::IsMouseReleased(ImGuiMouseButton_Left)) {
            const float dx = mouse.x - drag_->x;
            const float dy = mouse.y - drag_->y;
            if (std::abs(dx) > 3 || (!drag_->resize && std::abs(dy) > 3)) {
                auto& modified = notes.at(drag_->note);
                record();
                if (drag_->resize) {
                    const auto end = modified.at(1).get<double>() + dx / zoom_;
                    modified.at(1) = std::clamp(std::round(end / snap_) * snap_, snap_, std::max<double>(snap_, loopBeats()));
                } else {
                    const double beat = std::round((drag_->beat + dx / zoom_) / snap_) * snap_;
                    modified.at(0) = std::clamp(beat, 0.0, std::max<double>(0, length - snap_));
                    modified.at(2) = std::clamp(drag_->pitch - static_cast<int>(std::round(dy / row)), 0, 127);
                }
            }
            drag_.reset();
        }
        if (playback_.playing() && clip_ >= 0) {
            const auto start = project_.at("tracks").at(track_).at("clips").at(clip_).at("beat").get<double>();
            const auto playBeat = playback_.beat() - start;
            if (playBeat >= 0 && playBeat < length) {
                const float x = origin.x + static_cast<float>(playBeat) * zoom_;
                draw->AddLine({x, origin.y}, {x, origin.y + row * count}, kHead, 2);
            }
        }
    }
    ImGui::EndChild();
    automation(pattern);
}

void Editor::automation(Json& pattern) {
    ImGui::SetNextItemWidth(190);
    if (ImGui::BeginCombo("##add-automation", "+ Automation lane")) {
        for (const auto& target : automationTargets()) {
            const auto existing = pattern.value("automation", Json::array());
            const bool used = std::ranges::any_of(existing, [&](const Json& lane) { return lane.at("target") == target.id; });
            if (ImGui::Selectable(target.label, false, used ? ImGuiSelectableFlags_Disabled : 0)) {
                record();
                if (!pattern.contains("automation")) pattern["automation"] = Json::array();
                pattern["automation"].push_back({{"target", target.id}, {"points", Json::array()}});
            }
        }
        ImGui::EndCombo();
    }
    if (!pattern.contains("automation")) return;
    auto& lanes = pattern.at("automation");
    int remove = -1;
    for (int i = 0; i < static_cast<int>(lanes.size()); ++i) {
        ImGui::PushID(i);
        auto& lane = lanes.at(i);
        const auto* target = findAutomationTarget(lane.at("target").get<std::string>());
        if (!target) { ImGui::PopID(); continue; }
        ImGui::TextUnformatted(target->label);
        ImGui::SameLine();
        bool linear = lane.value("linear", true);
        if (ImGui::Checkbox("Linear", &linear)) {
            record(); lane["linear"] = linear;
            for (auto& point : lane.at("points")) point.at(2) = linear;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("Remove Lane")) remove = i;
        const auto& tracks = project_.at("tracks");
        const auto instrument = tracks.empty() ? activeInstrument_
                                               : tracks.at(track_).at("instrument").get<std::string>();
        if (const auto* reason = inactiveReason(*target, project_.at("instruments").at(instrument))) {
            ImGui::SameLine();
            ImGui::TextDisabled("%s", reason);
        }
        if (ImGui::BeginChild("Lane scroll", {0, 80}, ImGuiChildFlags_Borders, ImGuiWindowFlags_HorizontalScrollbar)) {
            auto& points = lane.at("points");
            const auto length = pattern.at("length").get<double>();
            const float height = 60;
            const auto cursor = ImGui::GetCursorScreenPos();
            const ImVec2 origin{cursor.x + kKeyWidth, cursor.y}; // Line beats up with the piano roll.
            auto* draw = ImGui::GetWindowDrawList();
            ImGui::InvisibleButton("curve", {kKeyWidth + static_cast<float>(length) * zoom_, height},
                                   ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
            grid(draw, origin, height, zoom_, length, snap_, barBeats(project_));
            const float min = target->minimum;
            const float max = target->maximum;
            const auto yFor = [&](float value) { return origin.y + height * (max - value) / (max - min); };
            if (target->parameter) {
                const float y = yFor(thengine::audio::musicParameterRange(*target->parameter).neutral);
                draw->AddLine({origin.x, y}, {origin.x + static_cast<float>(length) * zoom_, y}, kGrid, 1.5f);
            }
            ImVec2 previous{};
            bool havePrevious = false;
            bool interpolate = false;
            for (const auto& point : points) {
                const ImVec2 current{origin.x + point.at(0).get<float>() * zoom_,
                                     yFor(point.at(1).get<float>())};
                if (havePrevious) {
                    if (interpolate) draw->AddLine(previous, current, kCurve, 2);
                    else {
                        draw->AddLine(previous, {current.x, previous.y}, kCurve, 2);
                        draw->AddLine({current.x, previous.y}, current, kCurve, 2);
                    }
                }
                draw->AddCircleFilled(current, 4, kCurve);
                previous = current;
                havePrevious = true;
                interpolate = point.at(2).get<bool>();
            }
            if (havePrevious) // The last point holds until the clip ends.
                draw->AddLine(previous, {origin.x + static_cast<float>(length) * zoom_, previous.y}, kCurve, 2);
            const auto mouse = ImGui::GetMousePos();
            const float value = std::lerp(max, min, std::clamp((mouse.y - origin.y) / height, 0.0f, 1.0f));
            if (ImGui::IsItemHovered()) ImGui::SetTooltip(target->format, static_cast<double>(value));
            if (ImGui::IsItemHovered() && (ImGui::IsMouseClicked(ImGuiMouseButton_Left) ||
                                          ImGui::IsMouseClicked(ImGuiMouseButton_Right))) {
                const auto beat = quantize((mouse.x - origin.x) / zoom_, snap_);
                const auto nearby = std::ranges::min_element(points, {}, [&](const Json& point) {
                    return std::abs(point.at(0).get<double>() - beat);
                });
                const bool close = nearby != points.end() && std::abs(nearby->at(0).get<double>() - beat) < snap_ * .5;
                if (close) {
                    record();
                    if (ImGui::IsMouseClicked(ImGuiMouseButton_Right)) points.erase(nearby);
                    else *nearby = Json::array({beat, value, linear});
                } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left) && beat >= 0 && beat < length) {
                    record();
                    points.push_back(Json::array({beat, value, linear}));
                    std::ranges::sort(points.get_ref<Json::array_t&>(), {}, [](const Json& point) { return point.at(0).get<double>(); });
                }
            }
        }
        ImGui::EndChild();
        ImGui::PopID();
    }
    if (remove >= 0) { record(); lanes.erase(lanes.begin() + remove); }
}

Json Editor::session() const {
    Json result = {{"formatVersion", 1}, {"mixer", mixerOpen_}, {"presets", bank_.open}, {"instruments", Json::array()},
                   {"trackHeight", trackHeight_}, {"midiController", controller_},
                   {"project", path_.empty() ? path_ : std::filesystem::absolute(path_).lexically_normal().string()}};
    for (const auto& entry : windows_) result["instruments"].push_back(entry.first);
    return result;
}

void Editor::restoreSession(const std::filesystem::path& file) {
    sessionFile_ = file;
    std::error_code error;
    if (!std::filesystem::exists(file, error)) return;
    // Window state is a convenience, so a damaged file only means the default windows.
    try {
        const auto previous = readDocument(file);
        if (previous.at("formatVersion") != 1) {
            sessionFile_.clear(); // Keep a newer version's file.
            return;
        }
        mixerOpen_ = previous.at("mixer").get<bool>();
        bank_.open = previous.value("presets", false);
        controller_ = previous.value("midiController", "");
        trackHeight_ = std::clamp(previous.value("trackHeight", trackHeight_), kMinTrackHeight, 4000.0f);
        if (previous.at("project") == session().at("project"))
            for (const auto& id : previous.at("instruments"))
                if (project_.at("instruments").contains(id.get<std::string>()))
                    windows_[id.get<std::string>()].focus = false;
    } catch (const std::exception&) {
    }
    session_ = session();
}

void Editor::saveSession() {
    if (sessionFile_.empty() || resizing_) return; // Write once the splitter is released.
    auto current = session();
    if (current == session_) return;
    session_ = std::move(current);
    try { writeDocument(sessionFile_, session_); }
    catch (const std::exception&) { sessionFile_.clear(); }
}

bool Editor::requestClose() {
    exitRequested_ = project_.dump() != saved_;
    return !exitRequested_;
}

void Editor::exitConfirmation() {
    constexpr const char* title = "Exit MiniDAW";
    if (exitRequested_ && !ImGui::IsPopupOpen(title)) ImGui::OpenPopup(title);
    const auto* view = ImGui::GetMainViewport();
    ImGui::SetNextWindowViewport(view->ID);
    ImGui::SetNextWindowPos(view->GetCenter(), ImGuiCond_Appearing, {.5f, .5f});
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize)) return;
    ImGui::TextUnformatted("Unsaved changes, are you sure you want to exit?");
    if (ImGui::Button("Exit")) exitConfirmed_ = true;
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        exitRequested_ = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

bool Editor::frame() {
    playback_.update();
    if (auto warning = playback_.takeError(); !warning.empty()) status_ = warning;
    const auto* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {16, 12});
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 4);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, {0.071f, 0.086f, 0.12f, 1});
    ImGui::Begin("MiniDAW", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    runAction([&] { updateRecording(); });
    runAction([&] { pollMidi(); });
    releaseNotes();
    keys();
    runAction([&] { toolbar(); });
    ImGui::Separator();
    runAction([&] {
        // Keep room below the panels for the messages.
        const float line = ImGui::GetTextLineHeightWithSpacing();
        const float footer = (status_.empty() ? 0 : line) + (playback_.problem().empty() ? 0 : line);
        arrangement(footer);
        if (ImGui::BeginChild("Pattern list", {kPatternListWidth, -footer}, ImGuiChildFlags_Borders)) patternList();
        ImGui::EndChild();
        ImGui::SameLine();
        if (ImGui::BeginChild("Pattern view", {0, -footer})) pianoRoll();
        ImGui::EndChild();
    });
    runAction([&] { listRequests(); });
    if (!status_.empty()) ImGui::TextWrapped("%s", status_.c_str());
    if (!playback_.problem().empty())
        ImGui::TextWrapped("Playing the last version that works. %s", playback_.problem().c_str());
    ImGui::End();
    runAction([&] { mixer(); });
    runAction([&] { presetBank(); });
    runAction([&] { inspector(); });
    if (playback_.live()) runAction([&] { playback_.sync(project_); });
    runAction([&] { syncNotes(); });
    saveSession();
    // The two modal windows would close each other.
    if (!exitRequested_)
        if (auto message = export_.frame(project_); !message.empty()) status_ = message;
    exitConfirmation();
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(2);
    return !exitConfirmed_;
}

} // namespace minidaw
