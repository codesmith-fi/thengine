#include "MidiInput.h"

#include "RtMidi.h"

#include <algorithm>
#include <bitset>
#include <map>

namespace minidaw {
namespace {

constexpr const char* kClient = "thengine MiniDAW";

// RtMidi ends a name with numbers that change when a device is plugged in again.
std::string stableName(std::string name) {
    const auto space = name.find_last_of(' ');
    if (space != std::string::npos && space + 1 < name.size() &&
        name.find_first_not_of("0123456789:", space + 1) == std::string::npos)
        name.erase(space);
    return name;
}

// Open ports by their stable name. Devices of the same model get a running number.
std::map<std::string, unsigned> listed(RtMidiIn& input) {
    std::map<std::string, unsigned> result;
    std::map<std::string, int> uses;
    for (unsigned port = 0; port < input.getPortCount(); ++port) {
        auto name = stableName(input.getPortName(port));
        if (name.empty() || name.starts_with(kClient)) continue;
        if (const int use = ++uses[name]; use > 1) name += " #" + std::to_string(use);
        result[name] = port;
    }
    return result;
}

} // namespace

struct MidiInput::Port {
    std::string name;
    std::string address; ///< The system's name, which also tells a reconnection apart.
    unsigned number = 0; ///< Position in the system's list.
    std::unique_ptr<RtMidiIn> input;
    std::bitset<16 * 128> sounding;
};

MidiInput::MidiInput() { scan(); }
MidiInput::~MidiInput() = default;

void MidiInput::scan() {
    scanned_ = std::chrono::steady_clock::now();
    try {
        if (!probe_) probe_ = std::make_unique<RtMidiIn>(RtMidi::UNSPECIFIED, kClient);
        auto& probe = *probe_;
        const auto found = listed(probe);
        std::erase_if(ports_, [&](const std::unique_ptr<Port>& port) {
            const auto same = found.find(port->name);
            if (same != found.end() && probe.getPortName(same->second) == port->address) return false;
            for (int key = 0; key < 16 * 128; ++key)
                if (port->sounding[static_cast<std::size_t>(key)])
                    unplugged_.push_back({MidiMessage::Type::NoteOff, key / 128, key % 128, 0, port->name});
            unplugged_.push_back({MidiMessage::Type::Controller, 0, 64, 0, port->name});
            return true;
        });
        for (const auto& [name, number] : found) {
            if (std::ranges::any_of(ports_, [&](const auto& port) { return port->name == name; })) continue;
            auto port = std::make_unique<Port>();
            port->name = name;
            port->address = probe.getPortName(number);
            port->input = std::make_unique<RtMidiIn>(RtMidi::UNSPECIFIED, kClient, 1024);
            port->input->openPort(number, "input");
            if (port->input->isPortOpen()) ports_.push_back(std::move(port));
        }
        // Keep the system's order, where a device's first port comes first.
        for (const auto& port : ports_) port->number = found.at(port->name);
        std::ranges::sort(ports_, {}, [](const auto& port) { return port->number; });
        problem_.clear();
    } catch (const RtMidiError& error) {
        problem_ = error.getMessage();
    }
}

void MidiInput::poll(std::vector<MidiMessage>& messages) {
    if (std::chrono::steady_clock::now() - scanned_ >= std::chrono::milliseconds(250)) scan();
    messages.insert(messages.end(), unplugged_.begin(), unplugged_.end());
    unplugged_.clear();
    std::vector<unsigned char> bytes;
    for (const auto& port : ports_) {
        for (;;) {
            port->input->getMessage(&bytes);
            if (bytes.empty()) break;
            const int status = bytes[0] & 0xf0;
            if (bytes.size() != 3 || (status != 0x80 && status != 0x90 && status != 0xb0)) continue;
            const int channel = bytes[0] & 0x0f;
            const int number = bytes[1] & 0x7f;
            const int value = bytes[2] & 0x7f;
            const auto type = status == 0xb0 ? MidiMessage::Type::Controller
                : status == 0x90 && value ? MidiMessage::Type::NoteOn : MidiMessage::Type::NoteOff;
            if (type != MidiMessage::Type::Controller)
                port->sounding[static_cast<std::size_t>(channel * 128 + number)] = type == MidiMessage::Type::NoteOn;
            messages.push_back({type, channel, number, value, port->name});
        }
    }
}

std::vector<std::string> MidiInput::devices() const {
    std::vector<std::string> names;
    for (const auto& port : ports_) names.push_back(port->name);
    return names;
}

std::string MidiInput::preferred() const {
    // A controller's first port carries its keys. "Midi Through" is not a controller.
    for (const auto& name : devices())
        if (!name.starts_with("Midi Through")) return name;
    return {};
}

} // namespace minidaw
