// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// MIDI to an output of the player's computer: the synthesizer every
// hosted API plays on sending there at each message's time, the notes
// stopped at a reset and at the end, the choice and its rows, and the
// host's own outputs as this machine has them.
//
//   reluva-tests common.unit.midi_port

#include "audio/midi.h"
#include "audio/midi_choice.h"
#include "audio/midi_port.h"
#include "common/settings.h"
#include "gui/launcher_parts.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

using namespace reluva;
namespace choice = audio::midi_choice;

namespace {

struct FakePort : audio::MidiPort {
    std::vector<uint32_t> sent;
    std::vector<std::vector<uint8_t>> exclusives;
    void send(uint32_t message) override { sent.push_back(message); }
    void sendExclusive(const std::vector<uint8_t> &message) override { exclusives.push_back(message); }
    std::string name() const override { return "Fake"; }
};

// Each message sent as the clock reaches its time, none before; nothing
// heard; the exclusive as it came.
void testTiming() {
    auto port = std::make_shared<FakePort>();
    double now = 0;
    {
        audio::GeneralMidiSynth synth(audio::portInstruments(port), [&now] { return now; });
        synth.send(0x10c0, 0);
        synth.send(0x643c90, 100);
        synth.sendExclusive({0xf0, 0x41, 0x10, 0x16, 0x12, 0xf7}, 150);
        std::vector<int16_t> out(2 * 441, 1);
        now = 50;
        synth.read(out.data(), 441, 44100);
        CHECK(port->sent == std::vector<uint32_t>({0x10c0}));
        CHECK(std::all_of(out.begin(), out.end(), [](int16_t s) { return s == 0; }));
        now = 120;
        synth.read(out.data(), 441, 44100);
        CHECK(port->sent.size() == 2 && port->sent.back() == 0x643c90 && port->exclusives.empty());
        now = 200;
        synth.read(out.data(), 441, 44100);
        CHECK(port->exclusives.size() == 1 && port->exclusives[0].size() == 6);
        // A reset stops every channel's sound at once.
        port->sent.clear();
        synth.reset();
        CHECK(port->sent.size() == 48);
        CHECK(std::count(port->sent.begin(), port->sent.end(), 0x7bb9u) == 1); // the drums' notes off
        port->sent.clear();
    }
    // And so does the synthesizer's end: a device holds its notes.
    CHECK(port->sent.size() == 48 && port->sent[0] == 0x78b0);
}

// Without a clock, at the next read.
void testNoClock() {
    auto port = std::make_shared<FakePort>();
    audio::GeneralMidiSynth synth(audio::portInstruments(port));
    synth.send(0x403c91);
    CHECK(port->sent.empty());
    std::vector<int16_t> out(2 * 64);
    synth.read(out.data(), 64, 44100);
    CHECK(port->sent.size() == 1 && port->sent[0] == 0x403c91);
}

void testLengths() {
    CHECK(audio::midiMessageLength(0x90) == 3 && audio::midiMessageLength(0xc5) == 2);
    CHECK(audio::midiMessageLength(0xd0) == 2 && audio::midiMessageLength(0xe1) == 3);
    CHECK(audio::midiMessageLength(0xf2) == 3 && audio::midiMessageLength(0xf3) == 2);
    CHECK(audio::midiMessageLength(0xf8) == 1 && audio::midiMessageLength(0xf6) == 1);
    CHECK(audio::midiMessageLength(0x3c) == 0 && audio::midiMessageLength(0xf0) == 0);
    CHECK(audio::midiMessageLength(0xf7) == 0);
}

// The choice: a port by its name, or the first; one that isn't there
// gives the engine's own instruments and says why. What this machine has
// decides which: a build machine may have none.
void testChoice() {
    const std::vector<std::string> outputs = audio::host_midi::outputs();
    std::shared_ptr<const audio::MidiInstruments> chosen;
    const Error none = choice::instruments(
        {{settings::kMidiSynth, choice::kPort}, {settings::kMidiPort, "No Such Output 7"}}, choice::kFm, chosen);
    CHECK(none && !none.message.empty());
    CHECK(chosen && !chosen->port() && chosen->frequencyModulation());
    const Error first = choice::instruments({{settings::kMidiSynth, choice::kPort}}, choice::kGeneral, chosen);
    // An output can be listed and still not open: Windows lists its own
    // synthesizer on a machine with no sound device to play it on.
    if (first) {
        std::fprintf(stderr, "the first output didn't open: %s\n", first.message.c_str());
        CHECK(!first.message.empty() && chosen && !chosen->port());
    } else {
        CHECK(!outputs.empty() && chosen && chosen->port() && chosen->port()->name() == outputs[0]);
    }
    std::shared_ptr<audio::MidiPort> port;
    CHECK(audio::host_midi::open("No Such Output 7", port) && !port);
}

// Music written for an MT-32: each melodic part's program change sent as
// the General MIDI program the map gives, the rhythm part's and its notes
// as they came, and the map there only when chosen.
void testMt32Map() {
    auto port = std::make_shared<FakePort>();
    audio::GeneralMidiSynth synth(audio::fromMt32(audio::portInstruments(port)));
    synth.send(0x30c1); // Str Sect 1 (program 49) on part 1's channel 2
    synth.send(0x7fc2); // Jungle Tune (128)
    synth.send(0x05c9); // the rhythm part
    synth.send(0x7f2499);
    std::vector<int16_t> out(2 * 64);
    synth.read(out.data(), 64, 44100);
    CHECK(port->sent == std::vector<uint32_t>({0x30c1, 0x60c2, 0x05c9, 0x7f2499}));
    CHECK(audio::mt32Programs()[0] == 0 && audio::mt32Programs()[122] == 55); // Acou Piano 1, Orche Hit

    std::shared_ptr<const audio::MidiInstruments> chosen;
    CHECK(!audio::midi_choice::instruments({{settings::kMidiMap, choice::kMt32}}, choice::kGeneral, chosen));
    CHECK(chosen && chosen->programMap() == &audio::mt32Programs() && !chosen->frequencyModulation());
    CHECK(!audio::midi_choice::instruments({{settings::kMidiSynth, choice::kFm}, {settings::kMidiMap, choice::kMt32}},
                                           choice::kGeneral, chosen));
    CHECK(chosen && chosen->programMap() && chosen->frequencyModulation());
    CHECK(!audio::midi_choice::instruments({{settings::kMidiMap, choice::kGeneral}}, choice::kGeneral, chosen));
    CHECK(chosen && !chosen->programMap());
}

// The rows: the port offered only where there are outputs, and its row
// needed only by its choice.
void testRows() {
    CHECK(launcher_parts::midiSettings(choice::kGeneral, false).size() == 3);
    const std::vector<GameOption> rows = launcher_parts::midiSettings(choice::kGeneral, false, {"Synth A", "Synth B"});
    CHECK(rows.size() == 4);
    if (rows.size() != 4)
        return;
    CHECK(rows[3].key == std::string(settings::kMidiMap) && rows[3].choices.size() == 2);
    CHECK(rows[0].choices.back().first == choice::kPort);
    CHECK(rows[2].key == std::string(settings::kMidiPort) && rows[2].choices.size() == 3);
    CHECK(rows[2].choices[0].first.empty() && rows[2].choices[2].first == "Synth B");
    CHECK(rows[2].requirement);
    if (rows[2].requirement) {
        const std::string port = choice::kPort;
        const std::string general = choice::kGeneral;
        CHECK(!launcher_parts::requirementOff(*rows[2].requirement, &port));
        CHECK(launcher_parts::requirementOff(*rows[2].requirement, &general));
        CHECK(launcher_parts::requirementOff(*rows[2].requirement, nullptr));
    }
    const std::string port = choice::kPort;
    CHECK(rows[1].requirement && launcher_parts::requirementOff(*rows[1].requirement, &port));
}

const test::Suite kSuite("common.unit.midi_port",
                         {
                             {"timing", [](const std::filesystem::path &) { testTiming(); }},
                             {"no clock", [](const std::filesystem::path &) { testNoClock(); }},
                             {"lengths", [](const std::filesystem::path &) { testLengths(); }},
                             {"choice", [](const std::filesystem::path &) { testChoice(); }},
                             {"mt32 map", [](const std::filesystem::path &) { testMt32Map(); }},
                             {"rows", [](const std::filesystem::path &) { testRows(); }},
                         });

} // namespace
