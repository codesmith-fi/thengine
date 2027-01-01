#include "MidiInput.h"

#include "RtMidi.h"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>

#define CHECK(condition) do { if (!(condition)) { std::cerr << "Failed line " << __LINE__ << ": " #condition << '\n'; std::exit(1); } } while (0)

using namespace minidaw;
using namespace std::chrono_literals;

// Plays a virtual controller into MiniDAW's input. Exits with 77, which skips the
// test, on a system without a MIDI sequencer.
int main() {
    std::unique_ptr<RtMidiOut> controller;
    try {
        controller = std::make_unique<RtMidiOut>(RtMidi::UNSPECIFIED, "Test Keys");
        controller->openVirtualPort("Port");
    } catch (const RtMidiError&) {
        return 77;
    }
    MidiInput input;
    std::string name;
    for (const auto& device : input.devices())
        if (device.starts_with("Test Keys")) name = device;
    CHECK(!name.empty() && name.find("Port") != std::string::npos && input.problem().empty());

    std::vector<MidiMessage> messages;
    const auto receive = [&](std::size_t count) {
        messages.clear();
        for (int i = 0; i < 300 && messages.size() < count; ++i) {
            std::this_thread::sleep_for(10ms);
            input.poll(messages);
            std::erase_if(messages, [&](const MidiMessage& message) { return message.device != name; });
        }
        return messages.size() >= count;
    };
    const auto send = [&](std::vector<unsigned char> bytes) { controller->sendMessage(&bytes); };
    send({0x91, 60, 100});
    send({0x91, 60, 0});
    send({0xb0, 1, 64});
    send({0x90, 62, 90});
    CHECK(receive(4));
    CHECK(messages[0].type == MidiMessage::Type::NoteOn && messages[0].channel == 1 &&
          messages[0].number == 60 && messages[0].value == 100);
    CHECK(messages[1].type == MidiMessage::Type::NoteOff);
    CHECK(messages[2].type == MidiMessage::Type::Controller && messages[2].number == 1 && messages[2].value == 64);

    const auto wait = [&] { // The input looks for changes while it is polled.
        for (int i = 0; i < 60; ++i) {
            std::this_thread::sleep_for(10ms);
            input.poll(messages);
        }
    };
    // A device's first port is the default, whatever the ports are called. A
    // Launchkey's keys are on "MIDI", which sorts after its "InControl" port.
    {
        controller.reset();
        wait();
        RtMidiOut keys(RtMidi::UNSPECIFIED, "Aaa Keys");
        keys.openVirtualPort("MIDI");
        RtMidiOut surface(RtMidi::UNSPECIFIED, "Aaa Keys");
        surface.openVirtualPort("InControl");
        MidiInput fresh;
        std::vector<std::string> ours;
        for (const auto& device : fresh.devices())
            if (device.starts_with("Aaa Keys")) ours.push_back(device);
        CHECK(ours.size() == 2 && ours[0] == "Aaa Keys:MIDI" && ours[1] == "Aaa Keys:InControl");
    }
    controller = std::make_unique<RtMidiOut>(RtMidi::UNSPECIFIED, "Test Keys");
    controller->openVirtualPort("Port");
    wait(); // Plugged in again, the same name works.
    send({0x90, 62, 90});
    CHECK(receive(1));

    // Unplugging releases what still sounds, and the device leaves the list.
    controller.reset();
    CHECK(receive(2));
    CHECK(messages[0].type == MidiMessage::Type::NoteOff && messages[0].number == 62);
    const auto left = input.devices();
    CHECK(std::ranges::find(left, name) == left.end());
}
