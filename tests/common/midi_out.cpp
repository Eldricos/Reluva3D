// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// WINMM's MIDI output, called as a program calls it: messages sent one at a
// time, and streams of timed events with their callbacks.
//
//   reluva-tests common.unit.midi_out

#include "audio/midi_port.h"
#include "audio/mixer.h"
#include "emulation/x86/media_libraries.h"
#include "tests/common/com_program.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

constexpr int kRate = 44000; // 44 frames a millisecond
constexpr uint32_t kFunctionCallback = 0x30000;
constexpr uint32_t kMomOpen = 0x3c7;
constexpr uint32_t kMomClose = 0x3c8;
constexpr uint32_t kMomDone = 0x3c9;
constexpr uint32_t kMomPosition = 0x3ca;

// A program on a clock of its own: a millisecond passes, and is heard, each
// time all its threads wait.
struct Program : test::ComProgram {
    audio::Mixer mixer{kRate};
    std::shared_ptr<const audio::MidiInstruments> instruments; // the default's, when null
    x86::MediaLibraries media{(process.useHostThreads(), process), [this] {
                                  x86::MediaLibraries::Machine machine;
                                  machine.midiMixer = &mixer;
                                  machine.midiInstruments = instruments;
                                  return machine;
                              }()};
    uint32_t clock = 1000;
    std::vector<int> loudness; // of each millisecond
    struct Message {
        uint32_t message;
        uint32_t header;
        uint32_t clock;
        uint32_t offset; // the header's, as the callback saw it
    };
    std::vector<Message> messages;
    uint32_t callback = 0;

    explicit Program(std::shared_ptr<const audio::MidiInstruments> chosen = nullptr) : instruments(std::move(chosen)) {
        process.milliseconds = [this] { return clock; };
        process.idleTick = [this] {
            ++clock;
            int16_t heard[88];
            mixer.mix(heard, 44);
            loudness.push_back(std::abs(*std::max_element(
                heard, heard + 88, [](int16_t a, int16_t b) { return std::abs(int(a)) < std::abs(int(b)); })));
        };
        process.provideStdcall("TEST.dll", "Callback", 5, [this](x86::Cpu &c) {
            CHECK(c.arg(2) == 77);
            messages.push_back({c.arg(1), c.arg(3), clock, c.arg(3) ? c.read32(c.arg(3) + 28) : 0});
            return 0u;
        });
        callback = process.provided("TEST.dll", "Callback");
    }
    uint32_t winmm(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0xffffffff;
        CHECK(!cpu.call(process.provided("WINMM.dll", name), args, r));
        return r;
    }
    void sleep(uint32_t ms) {
        process.wait([] { return false; }, ms);
    }
    void run(std::function<void()> body) {
        process.provideStdcall("TEST.dll", "Main", 0, [body = std::move(body)](x86::Cpu &) {
            body();
            return 0u;
        });
        x86::Win32Process::Module exe;
        exe.entry = process.provided("TEST.dll", "Main");
        uint32_t code = 0;
        CHECK(!process.run(exe, code));
    }
    // A prepared header over a buffer of these numbers.
    uint32_t header(uint32_t device, const std::vector<uint32_t> &data) {
        const uint32_t h = memory(64);
        const uint32_t bytes = memory(uint32_t(4 * data.size()));
        for (size_t i = 0; i < data.size(); ++i)
            cpu.write32(bytes + uint32_t(4 * i), data[i]);
        cpu.write32(h, bytes);
        cpu.write32(h + 4, uint32_t(4 * data.size()));
        cpu.write32(h + 8, uint32_t(4 * data.size()));
        CHECK(winmm("midiOutPrepareHeader", {device, h, 64}) == 0 && cpu.read32(h + 16) == 2);
        return h;
    }
    // The loudest of the milliseconds from one time to another.
    int loudest(uint32_t from, uint32_t to) const {
        return *std::max_element(loudness.begin() + (from - 1000), loudness.begin() + (to - 1000));
    }
};

// A PC with no MIDI device says so.
void testNoDevice() {
    test::ComProgram p;
    x86::MediaLibraries media(p.process, {});
    const uint32_t out = p.memory(256);
    const auto call = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!p.cpu.call(p.process.provided("WINMM.dll", name), args, r));
        return r;
    };
    CHECK(call("midiOutGetNumDevs", {}) == 0 && call("midiInGetNumDevs", {}) == 0);
    CHECK(call("midiOutOpen", {out, 0, 0, 0, 0}) == 2 && call("midiOutShortMsg", {0, 0}) == 5);
    CHECK(call("midiOutGetErrorTextA", {5, out, 256}) == 0 && p.cpu.string(out) == "The device handle isn't valid.");
}

void testMessages() {
    Program p;
    p.run([&p] {
        const uint32_t out = p.memory(64);
        CHECK(p.winmm("midiOutGetNumDevs", {}) == 1);
        CHECK(p.winmm("midiOutGetDevCapsA", {0, out, 52}) == 0);
        CHECK(p.cpu.string(out + 8) == "Reluva MIDI synthesizer" && p.cpu.read16(out + 46) == 0xffff);
        CHECK(p.winmm("midiOutGetDevCapsA", {1, out, 52}) == 2);
        CHECK(p.winmm("midiOutOpen", {out, 1, 0, 0, 0}) == 2);
        CHECK(p.winmm("midiOutOpen", {out, 0xffffffff, p.callback, 77, kFunctionCallback}) == 0);
        const uint32_t device = p.cpu.read32(out);
        CHECK(p.winmm("midiOutShortMsg", {device, 0x10c0}) == 0); // an organ
        p.sleep(20);
        CHECK(p.messages.size() == 1 && p.messages[0].message == kMomOpen);
        CHECK(p.winmm("midiOutShortMsg", {device, 0x643c90}) == 0);
        const uint32_t from = p.clock;
        p.sleep(50);
        const int full = p.loudest(from + 20, from + 50);
        CHECK(full > 500 && p.loudest(1000, from) == 0);
        // Half as loud, by the device's number.
        CHECK(p.winmm("midiOutSetVolume", {0, 0x80008000}) == 0);
        CHECK(p.winmm("midiOutGetVolume", {device, out}) == 0 && p.cpu.read32(out) == 0x80008000);
        const uint32_t half = p.clock;
        p.sleep(50);
        CHECK(std::abs(p.loudest(half + 10, half + 50) - full / 2) < full / 10);
        // Running status: the note off without its first byte.
        CHECK(p.winmm("midiOutShortMsg", {device, 0x003c}) == 0);
        p.sleep(100);
        CHECK(p.loudness.back() == 0);
        // A long message: done, and said to be, at once. It resets the
        // synthesizer, so the note after it is a piano's.
        const uint32_t h = p.header(device, {0x097f7ef0, 0xf701});
        CHECK(p.winmm("midiOutLongMsg", {device, h, 64}) == 0 && p.cpu.read32(h + 16) == 3);
        CHECK(p.winmm("midiOutUnprepareHeader", {device, h, 64}) == 0);
        CHECK(p.winmm("midiOutLongMsg", {device, h, 64}) == 64);
        CHECK(p.winmm("midiOutShortMsg", {device, 0x643c90}) == 0);
        p.sleep(20);
        CHECK(p.loudness.back() > 100);
        CHECK(p.winmm("midiOutReset", {device}) == 0);
        p.sleep(300);
        CHECK(p.loudness.back() == 0);
        CHECK(p.winmm("midiOutClose", {device}) == 0 && p.winmm("midiOutClose", {device}) == 5);
        p.sleep(5);
        CHECK(p.messages.size() == 3 && p.messages[1].message == kMomDone && p.messages[1].header == h &&
              p.messages[2].message == kMomClose);
    });
}

// Two buffers one after the other, a tick a millisecond: each note, and
// each callback, at its time; then a pause, and a stop.
void testStream() {
    Program p;
    p.run([&p] {
        const uint32_t out = p.memory(16);
        const uint32_t id = p.memory(4);
        CHECK(p.winmm("midiStreamOpen", {out, id, 1, p.callback, 77, kFunctionCallback}) == 0);
        const uint32_t stream = p.cpu.read32(out);
        p.cpu.write32(out, 8);
        p.cpu.write32(out + 4, 100);
        CHECK(p.winmm("midiStreamProperty", {stream, out, 0x80000001}) == 0); // ticks a quarter note
        const uint32_t first = p.header(stream, {
                                                    0,
                                                    0,
                                                    0x010186a0, // a tenth of a second a quarter note
                                                    0,
                                                    0,
                                                    0x000010c0, // an organ
                                                    0,
                                                    0,
                                                    0x82000003,
                                                    0x00434241, // a comment
                                                    50,
                                                    0,
                                                    0x40643c90, // a note, and a callback
                                                    30,
                                                    0,
                                                    0x00003c90,
                                                });
        const uint32_t second = p.header(stream, {120, 0, 0x00644890, 30, 0, 0x00004890});
        CHECK(p.winmm("midiStreamOut", {stream, first, 64}) == 0 &&
              p.winmm("midiStreamOut", {stream, second, 64}) == 0);
        CHECK(p.winmm("midiStreamOut", {stream, second, 64}) == 65);
        CHECK(p.winmm("midiOutUnprepareHeader", {stream, second, 64}) == 65);
        p.sleep(30); // opened paused
        CHECK(p.messages.size() == 1);
        const uint32_t start = p.clock;
        CHECK(p.winmm("midiStreamRestart", {stream}) == 0);
        p.sleep(100);
        p.cpu.write32(out, 0x20); // TIME_TICKS
        CHECK(p.winmm("midiStreamPosition", {stream, out, 12}) == 0);
        CHECK(p.cpu.read32(out + 4) >= 99 && p.cpu.read32(out + 4) <= 102);
        CHECK(p.messages.size() == 3);
        CHECK(p.messages[1].message == kMomPosition && p.messages[1].offset == 40);
        CHECK(p.messages[1].clock >= start + 50 && p.messages[1].clock <= start + 52);
        CHECK(p.messages[2].message == kMomDone && p.messages[2].header == first);
        CHECK(p.messages[2].clock >= start + 80 && p.messages[2].clock <= start + 82);
        CHECK(p.cpu.read32(first + 16) == (1 | 2 | 8));
        // Held for 200 ms, half way to the second note.
        CHECK(p.winmm("midiStreamPause", {stream}) == 0);
        p.sleep(200);
        CHECK(p.winmm("midiStreamRestart", {stream}) == 0);
        p.sleep(150);
        const auto firstLoud = [&](uint32_t from) {
            uint32_t at = from;
            while (at < p.clock && p.loudness[at - 1000] < 50)
                ++at;
            return at;
        };
        const uint32_t one = firstLoud(start);
        CHECK(one >= start + 50 && one <= start + 54);
        const uint32_t two = firstLoud(start + 290);
        CHECK(two >= start + 400 && two <= start + 404);
        CHECK(p.messages.size() == 4 && p.messages[3].header == second);
        // Stopped with a note on: quiet, its buffer back, the time at nothing.
        const uint32_t third = p.header(stream, {0, 0, 0x00644890, 60000, 0, 0x00004890});
        CHECK(p.winmm("midiStreamOut", {stream, third, 64}) == 0);
        p.sleep(50);
        CHECK(p.loudness.back() > 500);
        CHECK(p.winmm("midiStreamStop", {stream}) == 0 && (p.cpu.read32(third + 16) & 5) == 1);
        p.sleep(200);
        CHECK(p.loudness.back() == 0);
        p.cpu.write32(out, 1); // TIME_MS
        CHECK(p.winmm("midiStreamPosition", {stream, out, 12}) == 0 && p.cpu.read32(out + 4) == 0);
        CHECK(p.winmm("midiStreamClose", {stream}) == 0);
        p.sleep(5);
        CHECK(p.messages.back().message == kMomClose);
    });
}

test::Case plain(const char *name, void (*function)()) {
    return {name, [function](const std::filesystem::path &) { function(); }};
}

// A port of the player's computer chosen: the program's messages reach
// it in order, as they're due, the running status filled in, and the
// exclusive whole; nothing's heard from Reluva's own synthesizer.
struct FakePort : audio::MidiPort {
    std::vector<uint32_t> sent;
    std::vector<std::vector<uint8_t>> exclusives;
    void send(uint32_t message) override { sent.push_back(message); }
    void sendExclusive(const std::vector<uint8_t> &message) override { exclusives.push_back(message); }
    std::string name() const override { return "Fake"; }
};

void testPort() {
    auto port = std::make_shared<FakePort>();
    Program p(audio::portInstruments(port));
    p.run([&p, &port] {
        const uint32_t out = p.memory(64);
        CHECK(p.winmm("midiOutOpen", {out, 0, 0, 0, 0}) == 0);
        const uint32_t device = p.cpu.read32(out);
        CHECK(p.winmm("midiOutShortMsg", {device, 0x10c0}) == 0);
        CHECK(p.winmm("midiOutShortMsg", {device, 0x643c90}) == 0);
        CHECK(p.winmm("midiOutShortMsg", {device, 0x003c}) == 0); // running status
        p.sleep(50);
        CHECK(port->sent.size() >= 3);
        if (port->sent.size() >= 3) {
            CHECK(port->sent[0] == 0x10c0 && port->sent[1] == 0x643c90);
            CHECK((port->sent[2] & 0xffff) == 0x3c90 && (port->sent[2] >> 16) == 0); // its note off
        }
        CHECK(p.loudest(1000, p.clock) == 0);
        const uint32_t h = p.header(device, {0x097f7ef0, 0xf701});
        CHECK(p.winmm("midiOutLongMsg", {device, h, 64}) == 0);
        p.sleep(20);
        CHECK(port->exclusives.size() == 1 &&
              port->exclusives[0] == std::vector<uint8_t>({0xf0, 0x7e, 0x7f, 0x09, 0x01, 0xf7}));
        CHECK(p.winmm("midiOutUnprepareHeader", {device, h, 64}) == 0);
        CHECK(p.winmm("midiOutClose", {device}) == 0);
    });
}

const test::Suite kSuite("common.unit.midi_out", {plain("no device", testNoDevice), plain("messages", testMessages),
                                                  plain("port", testPort), plain("stream", testStream)});

} // namespace
