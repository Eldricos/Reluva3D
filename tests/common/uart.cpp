// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The serial port's UART (src/emulation/pc/uart.cpp) as a DOS program
// reaches it on the port bus: the divisor latch, loopback, the FIFOs and
// their trigger, the interrupts in their order through OUT2, the modem
// status's deltas as the cable comes and goes, and bytes to and from the
// far end at the divisor's rate.
//
//   reluva-tests common.unit.uart

#include "emulation/pc/board.h"
#include "emulation/pc/uart.h"
#include "tests/support/test.h"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <vector>

using namespace reluva;

namespace {

using pc::Board;
using pc::Uart;

constexpr uint16_t kBase = 0x3f8;

struct Port {
    Board board{Board::Settings{10000000, {1996, 3, 4, 13, 45, 58}, 16 * 1024}};
    Uart uart{board.scheduler, {}};
    bool cable = false;
    std::deque<uint8_t> incoming;
    std::vector<uint8_t> sent;
    bool irq = false;
    int irqLine = 0;

    Port() {
        uart.map(board.bus);
        uart.carrier = [this] { return cable; };
        uart.receive = [this](uint8_t *data, size_t size) {
            size_t n = 0;
            while (n < size && !incoming.empty()) {
                data[n++] = incoming.front();
                incoming.pop_front();
            }
            return n;
        };
        uart.send = [this](uint8_t b) { sent.push_back(b); };
        uart.onIrq = [this](int line, bool high) {
            irqLine = line;
            irq = high;
        };
    }
    uint8_t in(uint16_t offset) { return uint8_t(board.bus.in(uint16_t(kBase + offset), 1)); }
    void out(uint16_t offset, uint8_t v) { board.bus.out(uint16_t(kBase + offset), v, 1); }
    // `n` character times at the rate set.
    void characters(int n) {
        board.scheduler.advanceTo(board.scheduler.now() + uint64_t(n) * pc::kClockRate * 10 / uart.baud() + 1);
    }
};

void testRegisters() {
    Port p;
    CHECK(p.uart.baud() == 9600);
    p.out(3, 0x83); // DLAB, 8N1
    p.out(0, 0x01);
    p.out(1, 0x00);
    CHECK(p.in(0) == 0x01 && p.in(1) == 0x00 && p.uart.baud() == 115200);
    p.out(3, 0x03);
    CHECK(p.in(3) == 0x03 && p.in(1) == 0x00);
    p.out(7, 0x5a);
    CHECK(p.in(7) == 0x5a);
    // Nothing pending, no FIFOs; the transmitter empty.
    CHECK(p.in(2) == 0x01 && (p.in(5) & 0x61) == 0x60);
}

// Loopback: what's sent comes back a character time later, and the modem's
// outputs are its inputs.
void testLoopback() {
    Port p;
    p.out(4, 0x10 | 0x0b); // loop, OUT2, RTS, DTR
    p.out(0, 0x41);
    CHECK((p.in(5) & 0x01) == 0);
    p.characters(1);
    CHECK((p.in(5) & 0x61) == 0x61 && p.in(0) == 0x41 && p.sent.empty());
    CHECK((p.in(6) & 0xf0) == 0xb0); // CTS, DSR and the carrier from RTS, DTR and OUT2
}

// The FIFOs: received bytes wait to the trigger for their interrupt, and
// the timeout gives one for fewer; the transmitter's empty interrupt, read
// from IIR, clears.
void testInterrupts() {
    Port p;
    p.cable = true;
    p.out(2, 0x87); // FIFOs on and cleared, trigger 8
    p.out(4, 0x08); // OUT2
    p.out(1, 0x01); // data received
    CHECK((p.in(2) & 0xc0) == 0xc0 && !p.irq);
    for (uint8_t i = 0; i < 9; ++i)
        p.incoming.push_back(uint8_t('a' + i));
    p.characters(7);
    CHECK(!p.irq && (p.in(2) & 0x0f) == 0x01);
    p.characters(1);
    CHECK(p.irq && p.irqLine == 4 && (p.in(2) & 0x0f) == 0x04);
    for (int i = 0; i < 8; ++i)
        CHECK(p.in(0) == uint8_t('a' + i));
    CHECK(!p.irq);
    p.characters(1); // the ninth, below the trigger: the timeout after 4 character times
    CHECK(!p.irq);
    p.characters(4);
    CHECK(p.irq && (p.in(2) & 0x0f) == 0x0c && p.in(0) == 'i' && !p.irq);
    // The transmitter: enabling its interrupt with it empty gives one, which reading IIR clears.
    p.out(1, 0x02);
    CHECK(p.irq && (p.in(2) & 0x0f) == 0x02 && !p.irq && (p.in(2) & 0x0f) == 0x01);
    p.out(0, 'x');
    p.out(0, 'y');
    p.characters(2);
    CHECK(p.irq && p.sent == std::vector<uint8_t>({'x', 'y'}));
    p.out(0, 'z'); // writing THR clears it too
    CHECK(!p.irq);
    // OUT2 off: no IRQ, whatever is pending.
    p.characters(1);
    CHECK(p.irq);
    p.out(4, 0x00);
    CHECK(!p.irq);
}

// The cable: its far end coming and going sets the modem status's
// deltas, read once, with its interrupt.
void testModemStatus() {
    Port p;
    p.out(4, 0x08);
    p.out(1, 0x08);
    CHECK((p.in(6) & 0xf0) == 0x00);
    p.cable = true;
    p.characters(1);
    CHECK(p.irq && (p.in(2) & 0x0f) == 0x00);
    CHECK(p.in(6) == 0xbb && !p.irq);
    CHECK(p.in(6) == 0xb0);
    p.cable = false;
    p.characters(1);
    CHECK(p.in(6) == 0x0b);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.uart",
                                        {
                                            {"registers", [](const std::filesystem::path &) { testRegisters(); }},
                                            {"loopback", [](const std::filesystem::path &) { testLoopback(); }},
                                            {"interrupts", [](const std::filesystem::path &) { testInterrupts(); }},
                                            {"modem status", [](const std::filesystem::path &) { testModemStatus(); }},
                                        });
