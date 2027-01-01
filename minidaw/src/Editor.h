#pragma once

#include "Playback.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace minidaw {

class Editor {
public:
    Editor();
    void open(const std::filesystem::path& path);
    bool frame();
    void initializeAudio();

private:
    void toolbar();
    void arrangement();
    void pianoRoll();
    void inspector();
    void mixer();
    void automation(Json& pattern);
    void keys();
    void record();
    void undo();
    void redo();
    void runAction(const std::function<void()>& action);
    void audition(int pitch);
    void selectClip(std::size_t track, int clip);
    void selectPattern(const std::string& id);
    [[nodiscard]] double loopBeats() const;

    Json project_;
    std::vector<Json> undo_;
    std::vector<Json> redo_;
    Playback playback_;
    std::string path_;
    std::string presetPath_;
    std::string activePattern_;
    std::string activeInstrument_;
    std::string status_;
    std::string saved_;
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
    bool keyboardPreview_ = false;
    bool openFilePanel_ = false;
    bool fileConfirmation_ = false;
    int fileAction_ = 0;
    unsigned lastEditItem_ = 0;
    int lastEditFrame_ = -2;
    struct Drag { std::size_t note; double beat; int pitch; float x; float y; bool resize; };
    std::optional<Drag> drag_;
};

} // namespace minidaw
