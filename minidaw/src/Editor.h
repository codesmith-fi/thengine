#pragma once

#include "ExportDialog.h"
#include "Playback.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <map>
#include <string>
#include <vector>

namespace minidaw {

class Editor {
public:
    Editor();
    void open(const std::filesystem::path& path);
    bool frame();
    /// True when it is safe to close now. Otherwise the next frames ask the user.
    bool requestClose();
    void initializeAudio();
    void openInstrument();
    /// Reopen the windows that were open when the previous run ended, and keep the
    /// file up to date. Instrument windows return only with the same project.
    void restoreSession(const std::filesystem::path& file);

private:
    void toolbar();
    void arrangement();
    void pianoRoll();
    void instrumentBar();
    void inspector();
    void mixer();
    void setVolume(int volume);
    void automation(Json& pattern);
    void keys();
    void record();
    void undo();
    void redo();
    void runAction(const std::function<void()>& action);
    /// Sound a note until the key stays up, or the mouse button when no key is given.
    void audition(int pitch, const std::string& instrument, int key = 0);
    void releaseNotes();
    /// Apply instrument edits to the held preview notes.
    void syncNotes();
    void exitConfirmation();
    [[nodiscard]] Json session() const;
    void saveSession();
    void selectClip(std::size_t track, int clip);
    void selectPattern(const std::string& id);
    [[nodiscard]] double loopBeats() const;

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
    };
    std::map<std::string, InstrumentWindow> windows_;
    float previewVelocity_ = .8f;
    std::string previewInstrument_;
    struct HeldNote { std::uint32_t id; int key; std::string instrument; Json patch; };
    std::vector<HeldNote> held_;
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
    std::size_t track_ = 0;
    int clip_ = 0;
    int note_ = -1;
    int bottomPitch_ = 45;
    float zoom_ = 60.0f;
    float arrangementScale_ = 24.0f;
    double snap_ = .25;
    bool loop_ = true;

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
