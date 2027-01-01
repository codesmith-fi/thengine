#pragma once

#include "MidiMessage.h"

#include <chrono>
#include <memory>
#include <string>
#include <vector>

class RtMidiIn;

namespace minidaw {

/** Reads every connected MIDI controller. RtMidi receives on threads of its own,
 * and poll() collects what arrived, so nothing here touches the audio thread.
 */
class MidiInput {
public:
    MidiInput();
    ~MidiInput();
    MidiInput(const MidiInput&) = delete;
    MidiInput& operator=(const MidiInput&) = delete;

    /** Append the messages that arrived. Looks for plugged and unplugged devices
     * four times a second. Unplugging sends note-offs for the sounding notes and lifts
     * the pedal.
     */
    void poll(std::vector<MidiMessage>& messages);
    /// Names of the connected devices in the system's order. A name stays the same
    /// when its device is plugged in again.
    [[nodiscard]] std::vector<std::string> devices() const;
    /// The device to use until the user selects one, or empty when there is none.
    [[nodiscard]] std::string preferred() const;
    /// Why MIDI is unavailable, or empty.
    [[nodiscard]] const std::string& problem() const { return problem_; }

private:
    struct Port;
    void scan();
    std::unique_ptr<RtMidiIn> probe_; ///< Lists the devices without opening one.
    std::vector<std::unique_ptr<Port>> ports_;
    std::vector<MidiMessage> unplugged_;
    std::chrono::steady_clock::time_point scanned_{};
    std::string problem_;
};

} // namespace minidaw
