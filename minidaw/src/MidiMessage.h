#pragma once

#include <string>

namespace minidaw {

/// One message from a MIDI controller.
struct MidiMessage {
    enum class Type { NoteOn, NoteOff, Controller };
    Type type;
    int channel; ///< 0–15.
    int number;  ///< Note or controller number, 0–127.
    int value;   ///< Velocity or controller value, 0–127. A note-on with zero is a note-off.
    std::string device{}; ///< Name from MidiInput::devices(). Empty stands for the selected controller.
};

} // namespace minidaw
