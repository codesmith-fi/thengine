#pragma once

#include "ExportDialog.h"
#include "MidiInput.h"
#include "Playback.h"
#include "PresetBank.h"
#include "Recorder.h"

#include "imgui.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace minidaw {

class Editor {
public:
    Editor();
    void open(const std::filesystem::path& path);
    bool frame();
    /// Handle a message from a MIDI controller. Call between frames.
    void midi(const MidiMessage& message);
    /// True when it is safe to close now. Otherwise the next frames ask the user.
    bool requestClose();
    void initializeAudio();
    /// Start reading MIDI controllers.
    void initializeMidi() { midiInput_ = std::make_unique<MidiInput>(); }
    void openInstrument();
    /// Keep the preset bank in this file. Without it the bank lasts only for the run.
    void openPresetBank(const std::filesystem::path& file);
    /// Reopen the windows that were open when the previous run ended, and keep the
    /// file up to date. Instrument windows return only with the same project.
    void restoreSession(const std::filesystem::path& file);

private:
    void toolbar();
    /// The track panel and its splitter. `footer` is the height of the messages below the editor.
    void arrangement(float footer);
    void splitter(float visible, float largest);
    void patternList();
    void pianoRoll();
    void instrumentBar();
    void inspector();
    /// Rename an instrument and everything in the editor that refers to it.
    void renameSelected(const std::string& from, const std::string& to);
    /// Store the edits as a new instrument and move the editor window to it.
    void saveAsNew(const std::string& from, const std::string& to);
    void mixer();
    void presetBank();
    void bankDialogs();
    /// Change the bank and store it. Throws, and keeps the old bank, when that fails.
    void changeBank(const std::function<void(Json&)>& edit);
    void useSelectedPreset();
    void setVolume(int volume);
    void automation(Json& pattern);
    void keys();
    void record();
    void undo();
    void redo();
    void runAction(const std::function<void()>& action);
    /// Sound a note until the key stays up, or the mouse button when no key is given.
    void audition(int pitch, const std::string& instrument, int key = 0, std::optional<float> velocity = {},
                  std::optional<std::size_t> track = {}, const std::string& device = {});
    /// Negative held keys are MIDI notes, which end with a message of their own.
    void release(std::uint32_t id);
    /// The instrument that the computer keyboard or the selected controller plays.
    [[nodiscard]] std::string playedInstrument(const std::string& fallback) const;
    /// The take on this track, if any.
    [[nodiscard]] Recorder* take(std::size_t track);
    /// The take on this track, started now if a player with a track of their own joins.
    Recorder& joinTake(std::size_t track);
    /// The track that has this controller as its own input.
    [[nodiscard]] std::optional<std::size_t> inputTrack(const std::string& device) const;
    [[nodiscard]] bool selectedController(const std::string& device) const;
    void pollMidi();
    void midiControls();
    void releaseNotes();
    /// Start a take on the selected track, with a count-in when the song is stopped.
    void startRecording();
    void beginTake();
    /// Advance the count-in or the take. Call before the notes of the frame.
    void updateRecording();
    void stopRecording();
    /// Apply an edit of the take, and make the whole take one undo step.
    void editTake(const std::function<void(Json&)>& edit);
    [[nodiscard]] double takeTime(Recorder& take);
    void recordingControls();
    /// Apply instrument edits to the held preview notes.
    void syncNotes();
    void exitConfirmation();
    /// What a right-click menu of a list has asked for. Handled after the panels are
    /// drawn, with a window for the questions.
    struct Request {
        enum class Kind { None, DuplicateTrack, RenameTrack, DeleteTrack, DuplicatePattern, RenamePattern,
                          DeletePattern };
        Kind kind = Kind::None;
        std::size_t track = 0;
        std::string name{};    ///< Text of the name field.
        std::string problem{}; ///< Why the name was refused.
        bool opening = true;
        std::string pattern{};
    };
    void listRequests();
    void deleteTrack(std::size_t track);
    void deletePattern(const std::string& id);
    [[nodiscard]] Json session() const;
    void saveSession();
    void selectClip(std::size_t track, int clip);
    void selectPattern(const std::string& id);
    [[nodiscard]] double loopBeats() const;
    /// What the piano roll plays. The toolbar can show another instrument.
    [[nodiscard]] std::string trackInstrument() const;
    /// Show a pattern, on a clip that plays it when there is one.
    void showPattern(const std::string& id);
    /// Keep the selection valid after the project is replaced.
    void reselect();

    /// The preset bank and the state of its window.
    struct BankView {
        enum class Ask { None, NewGroup, RenameGroup, RenamePreset, DeleteGroup, DeletePreset, LoadBank };
        Json data = newPresetBank();
        std::filesystem::path file;
        std::string problem; ///< Why the file could not be read. The bank is then not edited.
        bool open = false;
        bool focus = false;
        std::optional<std::size_t> group; ///< Empty shows all presets.
        std::optional<std::pair<std::size_t, std::size_t>> preset; ///< Group and preset.
        Ask ask = Ask::None;
        std::string name, search, bankPath, presetPath, source, message;
        Json loaded; ///< A bank that waits for confirmation.
    };
    BankView bank_;
    Json project_;
    std::vector<Json> undo_;
    std::vector<Json> redo_;
    Playback playback_;
    ExportDialog export_;
    std::string path_;
    struct InstrumentWindow {
        std::string presetPath;
        bool focus = true;
        int envelopeTarget = 0;
        Json emptyFilter = Json::object();
        Json partial = {{"ratio", 1}, {"gain", 1}, {"waveform", "sine"}};
        std::string title;
        std::string name; ///< Text of the name field.
        bool naming = false;
        std::optional<ImVec4> place{}; ///< Position and size to keep over a rename.
        /// The sound when the editor opened or the project was last saved. Save as New restores it.
        Json original{};
        std::string copyName{}; ///< Text of the Save as New dialog.
    };
    std::map<std::string, InstrumentWindow> windows_;
    float previewVelocity_ = .8f;
    std::string previewInstrument_;
    struct HeldNote {
        std::uint32_t id; int key; std::string instrument; Json patch; int pitch; double since;
        float velocity; bool ended = false;
        std::optional<std::size_t> track{}; ///< The track whose take records the note.
        std::string device{};
    };
    std::vector<HeldNote> held_;
    /// The selected track's take first, then one for each joined controller track.
    std::vector<Recorder> takes_;
    std::unique_ptr<MidiInput> midiInput_;
    std::vector<MidiMessage> midiMessages_;
    std::string controller_; ///< Selected device, "off", or empty for the first one.
    std::optional<std::size_t> countingTrack_;
    Json takeStart_; ///< The project before the take changed it.
    bool takeChanged_ = false;
    bool overwrite_ = false;
    bool metronome_ = true;
    int inputGrid_ = 0;      ///< Index in the input quantize list.
    std::string controlLane_; ///< Automation target that MIDI controllers write, or none.
    std::set<std::string> pedals_; ///< Devices whose sustain pedal is down.
    std::string activePattern_;
    std::string activeInstrument_;
    std::string status_;
    std::string saved_;
    std::filesystem::path sessionFile_;
    Json session_;
    std::string placeSource_;
    std::optional<Json> patternClipboard_;
    std::optional<Json> trackClipboard_;
    float placementBeat_ = 0.0f;
    Request request_;
    std::size_t track_ = 0;
    int clip_ = 0;
    int note_ = -1;
    int bottomPitch_ = 45;
    float zoom_ = 60.0f;
    float arrangementScale_ = 24.0f;
    float trackHeight_ = 252.0f; ///< Set with the splitter and saved with the windows.
    float resizeStart_ = 0.0f;
    bool resizing_ = false;
    std::size_t shownTrack_ = 0;
    std::string listedPattern_;
    double snap_ = .25;

    bool openFilePanel_ = false;
    bool mixerOpen_ = false;
    bool fileConfirmation_ = false;
    bool exitRequested_ = false;
    bool exitConfirmed_ = false;
    int fileAction_ = 0;
    unsigned lastEditItem_ = 0;
    int lastEditFrame_ = -2;
    struct Drag { std::size_t note; double beat; int pitch; float x; float y; bool resize; };
    std::optional<Drag> drag_;
};

} // namespace minidaw
