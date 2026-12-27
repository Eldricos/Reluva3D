// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The MPU-401 (src/emulation/pc/mpu401.cpp) as a DOS program reaches it:
// its commands and acknowledgements on the port bus, and the MIDI bytes
// written in UART mode taken apart into messages, each at its cycle.
//
//   reluva-tests common.unit.mpu401

#include "emulation/pc/board.h"
#include "emulation/pc/mpu401.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <vector>

using namespace reluva;

namespace {

using pc::Board;
using pc::Mpu401;

constexpr uint16_t kData = 0x330;
constexpr uint16_t kStatus = 0x331;

struct Device {
    Board board{Board::Settings{10000000, {1996, 3, 4, 13, 45, 58}, 16 * 1024}};
    Mpu401 mpu{board.scheduler, {}};
    std::vector<uint32_t> messages;
    std::vector<uint64_t> cycles;
    std::vector<std::vector<uint8_t>> exclusive;
    std::vector<uint8_t> unsupported;

    Device() {
        mpu.map(board.bus);
        mpu.onMessage = [this](uint64_t cycle, uint32_t message) {
            messages.push_back(message);
            cycles.push_back(cycle);
        };
        mpu.onExclusive = [this](uint64_t, std::vector<uint8_t> m) { exclusive.push_back(std::move(m)); };
        mpu.onUnsupported = [this](uint8_t command) { unsupported.push_back(command); };
    }
    uint8_t in(uint16_t port) { return uint8_t(board.bus.in(port, 1)); }
    void out(uint16_t port, uint8_t value) { board.bus.out(port, value, 1); }
    void send(std::initializer_list<uint8_t> bytes) {
        for (const uint8_t b : bytes)
            out(kData, b);
    }
};

// Reset and UART mode, each acknowledged; a reset from UART mode isn't.
void testCommands() {
    Device d;
    CHECK(d.board.bus.deviceAt(kData) == &d.mpu && d.board.bus.deviceAt(kStatus) == &d.mpu);
    CHECK(!d.board.bus.deviceAt(0x332));
    CHECK(d.in(kStatus) == 0xbf); // nothing to read, ready to take a byte
    d.out(kStatus, 0xff);
    CHECK(d.in(kStatus) == 0x3f);
    CHECK(d.in(kData) == 0xfe && d.in(kStatus) == 0xbf);
    // Bytes to the data port before UART mode are no MIDI.
    d.send({0x90, 0x3c, 0x40});
    CHECK(d.messages.empty());
    d.out(kStatus, 0x3f);
    CHECK(d.mpu.uart() && d.in(kData) == 0xfe);
    // In UART mode only reset is a command, and it isn't acknowledged.
    d.out(kStatus, 0xac);
    CHECK(d.in(kStatus) == 0xbf && d.unsupported.empty());
    d.out(kStatus, 0xff);
    CHECK(!d.mpu.uart() && d.in(kStatus) == 0xbf);
    // The intelligent mode's commands: acknowledged, each named once.
    d.out(kStatus, 0xac);
    d.out(kStatus, 0xac);
    CHECK(d.in(kData) == 0xfe && d.in(kData) == 0xfe && d.in(kStatus) == 0xbf);
    CHECK(d.unsupported == std::vector<uint8_t>{0xac});
}

// MIDI's messages: running status, real-time bytes among them, system
// exclusive ended by F7h or by another status, system common ending
// running status.
void testMidi() {
    Device d;
    d.out(kStatus, 0x3f);
    d.send({0x45});             // no status yet: dropped
    d.send({0xc1, 0x13});       // program change, one data byte
    d.send({0x91, 0x3c, 0x64}); // note on
    d.send({0x40, 0xf8, 0x50}); // running status, a clock between its bytes
    d.send({0xb1, 0x07, 0x7f});
    CHECK((d.messages == std::vector<uint32_t>{0x13c1, 0x643c91, 0x504091, 0x7f07b1}));
    d.send({0xf0, 0x7e, 0x7f, 0x09, 0x01, 0xf7}); // GM System On
    d.send({0xf0, 0x43, 0x10, 0x91});             // ended by a status, which starts its own
    d.send({0x3c, 0x00});
    CHECK(d.exclusive.size() == 2);
    CHECK((d.exclusive[0] == std::vector<uint8_t>{0xf0, 0x7e, 0x7f, 0x09, 0x01, 0xf7}));
    CHECK((d.exclusive[1] == std::vector<uint8_t>{0xf0, 0x43, 0x10, 0xf7}));
    CHECK(d.messages.size() == 5 && d.messages[4] == 0x3c91);
    d.send({0xf2, 0x10, 0x20}); // song position: dropped, and running status with it
    d.send({0x3c, 0x00});
    d.send({0xf7});
    CHECK(d.messages.size() == 5);
    // Each at the cycle it was written at.
    d.board.scheduler.advanceTo(1000);
    d.send({0x81, 0x3c, 0x00});
    CHECK(d.cycles.back() == 1000 && d.cycles.front() == 0);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.mpu401",
                                        {
                                            {"commands", [](const std::filesystem::path &) { testCommands(); }},
                                            {"midi", [](const std::filesystem::path &) { testMidi(); }},
                                        });
