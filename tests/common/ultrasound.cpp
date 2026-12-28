// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Gravis UltraSound (src/emulation/pc/ultrasound.cpp), as a DOS
// program reaches it: its registers through the select and data ports,
// samples poked into its memory or sent by DMA, its voices' output, and
// its interrupts taken by x86 code on a processor attached to the board,
// at a fixed pace so each run is the same.
//
//   reluva-tests common.unit.ultrasound

#include "emulation/pc/board.h"
#include "emulation/pc/ultrasound.h"
#include "emulation/x86/cpu.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <vector>

using namespace reluva;

namespace {

using Cpu = x86::Cpu;
using pc::Board;
using pc::kClockRate;
using pc::UltraSound;

constexpr uint32_t kCode = 0x2000;
constexpr uint32_t kHandler = 0x3000;
constexpr uint32_t kData = 0x5000; // the IRQs counted; at +4, the last IRQ source read
constexpr uint64_t kInstructionsPerSecond = 10000000;

// sti; hlt; jmp to the hlt
const std::vector<uint8_t> kIdle = {0xfb, 0xf4, 0xeb, 0xfd};

// IRQ 11's handler: the IRQ source register read once (taking it), kept
// at kData+4, both controllers' EOIs, and a count at kData.
const std::vector<uint8_t> kHandlerCode = {
    0x50, 0x52,                         // push eax; push edx
    0x66, 0xba, 0x43, 0x03,             // mov dx, 343h
    0xb0, 0x8f, 0xee,                   // mov al, 8Fh; out dx, al
    0x66, 0xba, 0x45, 0x03,             // mov dx, 345h
    0xec,                               // in al, dx
    0xa2, 0x04, 0x50, 0x00, 0x00,       // mov [kData+4], al
    0xb0, 0x20, 0xe6, 0xa0, 0xe6, 0x20, // mov al, 20h; out A0h, al; out 20h, al
    0xff, 0x05, 0x00, 0x50, 0x00, 0x00, // inc dword [kData]
    0x5a, 0x58, 0xcf,                   // pop edx; pop eax; iretd
};

// A processor on a board with a card at 240h, IRQ 11, DMA 3, idling.
struct Machine {
    Cpu cpu{16u << 20};
    Board board;
    UltraSound card;

    explicit Machine(uint32_t memoryKiB = 1024)
        : board(Board::Settings{kInstructionsPerSecond, {1996, 3, 4, 13, 45, 58}, 16 * 1024}),
          card(board.scheduler, board.dma, settings(memoryKiB)) {
        cpu.setStack(0x100000);
        board.attach(cpu, Cpu::Dos{});
        card.map(board.bus);
        card.onIrq = [this](int irq, bool high) { board.pics.setIrq(irq, high); };
        std::copy(kHandlerCode.begin(), kHandlerCode.end(), cpu.memory().begin() + kHandler);
        cpu.noteWrite(kHandler, uint32_t(kHandlerCode.size()));
        cpu.setGate(0x73, {0x1b, kHandler, true, false}); // IRQ 11 on the second controller at 70h
        out(0x21, uint8_t((in(0x21) & ~0x04) | 0x01));    // the cascade on, the timer off
        out(0xa1, uint8_t(in(0xa1) & ~0x08));
        std::copy(kIdle.begin(), kIdle.end(), cpu.memory().begin() + kCode);
        cpu.noteWrite(kCode, uint32_t(kIdle.size()));
        cpu.eip = kCode;
    }
    static UltraSound::Settings settings(uint32_t memoryKiB) {
        UltraSound::Settings s;
        s.memoryKiB = memoryKiB;
        return s;
    }
    bool run(uint64_t cycles) {
        Cpu::RunEnd end = Cpu::RunEnd::kSlice;
        const Error e = board.run(cycles, end);
        if (e)
            std::fprintf(stderr, "ultrasound: %s\n", e.message.c_str());
        return !e;
    }
    uint32_t irqs() {
        uint32_t v = 0;
        std::memcpy(&v, cpu.memory().data() + kData, 4);
        return v;
    }
    uint8_t lastSource() { return cpu.memory()[kData + 4]; }
    uint8_t in(uint16_t port) { return uint8_t(board.bus.in(port, 1)); }
    void out(uint16_t port, uint8_t value) { board.bus.out(port, value, 1); }
    void voice(int v) { out(0x342, uint8_t(v)); }
    void reg8(uint8_t index, uint8_t value) {
        out(0x343, index);
        out(0x345, value);
    }
    void reg16(uint8_t index, uint16_t value) {
        out(0x343, index);
        out(0x344, uint8_t(value));
        out(0x345, uint8_t(value >> 8));
    }
    uint8_t read8(uint8_t index) {
        out(0x343, index);
        return in(0x345);
    }
    uint16_t read16(uint8_t index) {
        out(0x343, index);
        const uint8_t low = in(0x344);
        return uint16_t(low | in(0x345) << 8);
    }
    void poke(uint32_t at, uint8_t value) {
        reg16(0x43, uint16_t(at));
        reg8(0x44, uint8_t(at >> 16));
        out(0x347, value);
    }
    uint8_t peek(uint32_t at) {
        reg16(0x43, uint16_t(at));
        reg8(0x44, uint8_t(at >> 16));
        return in(0x347);
    }
    // Out of reset, the DAC and the GF1's IRQs on, `voices` active.
    void start(int voices = 14) {
        reg8(0x4c, 0);
        reg8(0x4c, 1);
        reg8(0x0e, uint8_t(0xc0 | (voices - 1)));
        reg8(0x4c, 7);
    }
    // A voice's three addresses, as samples (no fraction).
    void addresses(uint32_t begin, uint32_t loopStart, uint32_t end) {
        const auto set = [&](uint8_t high, uint32_t address) {
            reg16(high, uint16_t(address >> 7));
            reg16(uint8_t(high + 1), uint16_t(address << 9));
        };
        set(0x02, loopStart);
        set(0x04, end);
        set(0x0a, begin);
    }
    uint32_t position() {
        const uint32_t high = read16(0x8a) & 0x1fff;
        return (high << 7) | (read16(0x8b) >> 9);
    }
    std::vector<int16_t> sound() {
        std::vector<int16_t> s;
        card.produce(s);
        return s;
    }
};

// Upward crossings of zero on one side, a second's worth over `seconds`.
int crossings(const std::vector<int16_t> &s, int side, double seconds) {
    int n = 0;
    for (size_t i = 2 + size_t(side); i < s.size(); i += 2)
        if (s[i - 2] < 0 && s[i] >= 0)
            ++n;
    return int(n / seconds);
}

int16_t loudest(const std::vector<int16_t> &s, int side) {
    int16_t m = 0;
    for (size_t i = size_t(side); i < s.size(); i += 2)
        m = std::max<int16_t>(m, int16_t(s[i] < 0 ? -s[i] : s[i]));
    return m;
}

// A square wave of `period` 8-bit samples, at `at`.
void square(Machine &m, uint32_t at, uint32_t period, int8_t level) {
    for (uint32_t i = 0; i < period; ++i)
        m.poke(at + i, uint8_t(i < period / 2 ? level : -level));
}

void testFound() {
    Machine m(512);
    CHECK(m.card.ultrasnd() == "240,3,3,11,7");
    std::vector<std::string> env = {"PATH=C:\\", "ultrasnd=220,1,1,5,5"};
    m.card.addEnvironment(env, "U:\\");
    CHECK(env.size() == 3 && env[2] == "ULTRADIR=U:\\"); // one there already, in any case, is kept
    // Quake's probe: 2X8 given back at 2XA.
    m.out(0x248, 0x55);
    CHECK(m.in(0x24a) == 0x55);
    m.out(0x248, 0xaa);
    CHECK(m.in(0x24a) == 0xaa);
    // Its memory poked and peeked, and none past what's fitted.
    m.start();
    m.poke(0, 0xa5);
    m.poke(0x7ffff, 0x5a);
    CHECK(m.peek(0) == 0xa5 && m.peek(0x7ffff) == 0x5a);
    m.poke(0x80000, 0x77);
    CHECK(m.peek(0x80000) == 0);
    CHECK(m.card.memory().size() == 512 * 1024);
    // The active voices, 14 at least; the reset register; the page.
    m.reg8(0x0e, 0xc0 | 4);
    CHECK(m.read8(0x8e) == (0xc0 | 13));
    m.reg8(0x0e, 0xdf);
    CHECK(m.read8(0x8e) == 0xdf);
    CHECK(m.read8(0x4c) == 7);
    m.voice(9);
    CHECK(m.in(0x342) == 9);
    CHECK(m.read8(0x8f) == 0xe0); // no voice's IRQ
}

// One sample a turn: at 14 voices 44100 a second, at 32 19293 *(published)*.
void testVoice() {
    for (const int voices : {14, 32}) {
        Machine m;
        m.start(voices);
        square(m, 0x100, 64, 64);
        m.voice(0);
        m.addresses(0x100, 0x100, 0x100 + 64); // a loop is end less start long
        m.reg16(0x01, 0x0400);                 // 1.0
        m.reg16(0x09, 0xfff0);
        m.reg8(0x0c, 0);    // full left
        m.reg8(0x00, 0x08); // looping, running
        (void)m.sound();
        CHECK(m.run(kClockRate / 2));
        const std::vector<int16_t> s = m.sound();
        const int expected = (voices == 14 ? 44100 : 19293) / 64;
        const int got = crossings(s, 0, 0.5);
        CHECK(got >= expected - 2 && got <= expected + 2);
        CHECK(loudest(s, 0) > 16000 && loudest(s, 1) == 0);
        CHECK((m.read8(0x80) & 1) == 0);
    }
}

// 16-bit samples count in their bank, and between two the GF1 interpolates.
void testSixteenBit() {
    Machine m;
    m.start();
    // Sample 0 of bank 1 is byte 40000h; samples 0 and 1 are 1000 and 3000.
    m.poke(0x40000, uint8_t(1000));
    m.poke(0x40001, uint8_t(1000 >> 8));
    m.poke(0x40002, uint8_t(3000));
    m.poke(0x40003, uint8_t(3000 >> 8));
    m.voice(0);
    m.addresses(0x40000, 0x40000, 0x40001);
    m.reg16(0x0b, uint16_t(0x40000 << 9 | 0x100)); // half way between them
    m.reg16(0x01, 0);
    m.reg16(0x09, 0xfff0);
    m.reg8(0x0c, 15);
    m.reg8(0x00, 0x04); // 16-bit, running, standing still
    (void)m.sound();
    CHECK(m.run(kClockRate / 100));
    const std::vector<int16_t> s = m.sound();
    CHECK(!s.empty() && s[0] == 0);
    const int16_t right = s[s.size() - 1];
    CHECK(right >= 1990 && right <= 2000); // 2000 at a gain of 65408/65536
}

// At its end a voice without a loop stops, its IRQ taken through 8Fh.
void testEnd() {
    Machine m;
    m.start();
    square(m, 0, 64, 32);
    m.voice(3);
    m.addresses(0, 0, 999);
    m.reg16(0x01, 0x0400);
    m.reg16(0x09, 0x8000);
    m.reg8(0x00, 0x20);             // its IRQ, no loop
    CHECK(m.run(kClockRate / 100)); // 1000 samples: 23 ms
    CHECK(m.irqs() == 0 && (m.read8(0x80) & 1) == 0);
    CHECK(m.run(kClockRate / 50));
    CHECK(m.irqs() == 1 && m.lastSource() == (0x40 | 0x20 | 3)); // the wave's IRQ, voice 3
    CHECK((m.read8(0x80) & 0x81) == 0x01 && m.position() == 999);
    CHECK(m.read8(0x8f) == 0xe0);
    CHECK(m.run(kClockRate / 50) && m.irqs() == 1);
}

// Rollover: an IRQ at the end, and the voice goes on past it; a loop and a
// bidirectional loop turn at their ends, an IRQ each time.
void testLoops() {
    {
        Machine m;
        m.start();
        m.voice(0);
        m.addresses(0, 0, 441);
        m.reg16(0x01, 0x0400);
        m.reg8(0x0d, 0x04 | 0x03); // rollover, the ramp stopped
        m.reg8(0x00, 0x20);
        CHECK(m.run(kClockRate / 50)); // 882 samples
        CHECK(m.irqs() == 1 && (m.read8(0x80) & 1) == 0 && m.position() > 800);
    }
    {
        Machine m;
        m.start();
        m.voice(0);
        m.addresses(0, 0, 440);
        m.reg16(0x01, 0x0400);
        m.reg8(0x00, 0x20 | 0x08);
        CHECK(m.run(kClockRate / 10)); // 4410 samples: ten loops
        CHECK(m.irqs() >= 9 && m.irqs() <= 11 && (m.read8(0x80) & 1) == 0 && m.position() <= 440);
    }
    {
        Machine m;
        m.start();
        m.voice(0);
        m.addresses(0, 0, 4410);
        m.reg16(0x01, 0x0400);
        m.reg8(0x00, 0x18);           // bidirectional
        CHECK(m.run(kClockRate / 8)); // 5512 samples: back down at 3308
        CHECK((m.read8(0x80) & 0x40) && m.position() > 3200 && m.position() < 3400);
    }
}

// The volume ramps to its end at the rate's step, stops, and asks its IRQ
// *(published)*.
void testRamp() {
    Machine m;
    m.start();
    m.voice(5);
    m.reg16(0x09, 0x1000);
    m.reg8(0x07, 0x10);
    m.reg8(0x08, 0xf0);
    m.reg8(0x06, 63); // every turn, 63
    m.reg8(0x0d, 0x20);
    CHECK(m.run(kClockRate / 1000)); // 44 turns: 2772 of 3584 to go
    const uint16_t part = m.read16(0x89);
    CHECK(part > 0x1000 && part < 0xf000 && m.irqs() == 0);
    CHECK(m.run(kClockRate / 1000 + kClockRate / 2000)); // its IRQ at the next millisecond's look
    CHECK(m.read16(0x89) == 0xf000 && (m.read8(0x8d) & 1));
    CHECK(m.irqs() == 1 && m.lastSource() == (0x80 | 0x20 | 5));
    // Down again, slower: rate 1 is every 8th turn.
    m.reg8(0x06, 0x40 | 63);
    m.reg8(0x0d, 0x40);
    CHECK(m.run(kClockRate / 500));
    const uint16_t down = m.read16(0x89);
    CHECK(down < 0xf000 && down > 0x1000);
}

// The timers: from their counts to FFh at 80 and 320 microseconds a step.
void testTimers() {
    Machine m;
    m.start();
    m.reg8(0x46, 6);    // 250 steps: 20 ms
    m.reg8(0x45, 0x04); // timer 1's IRQ
    m.out(0x248, 4);
    m.out(0x249, 0x01);
    CHECK(m.run(kClockRate / 100) && m.irqs() == 0);
    CHECK(m.run(kClockRate / 50) && m.irqs() == 1);
    CHECK((m.in(0x248) & 0xc0) == 0xc0 && (m.in(0x246) & 0x04));
    // The IRQ taken by 45h, the expiry by 2X9's bit 7.
    m.reg8(0x45, 0);
    m.reg8(0x45, 0x04);
    CHECK((m.in(0x246) & 0x04) == 0);
    m.out(0x249, 0x80);
    CHECK(m.in(0x248) == 0);
    CHECK(m.run(kClockRate / 50) && m.irqs() == 2);
    // Masked, it doesn't expire.
    m.out(0x249, 0x40 | 0x01);
    m.out(0x249, 0x80);
    CHECK(m.run(kClockRate / 10) && m.irqs() == 2 && m.in(0x248) == 0);
}

// The PC's channel 3 into the card's memory: the sign bits flipped, the
// terminal count's IRQ; auto-initialising, it goes on copying.
void testDma() {
    Machine m;
    m.start();
    for (uint32_t i = 0; i < 256; ++i)
        m.cpu.memory()[0x12000 + i] = uint8_t(i);
    const auto channel3 = [&](uint8_t mode) {
        m.out(0x0a, 0x07);
        m.out(0x0c, 0);
        m.out(0x0b, mode);
        m.out(0x06, 0x00);
        m.out(0x06, 0x20);
        m.out(0x82, 0x01);
        m.out(0x07, 0xff);
        m.out(0x07, 0x00);
        m.out(0x0a, 0x03);
    };
    channel3(0x4b);        // single, read
    m.reg16(0x42, 0x0010); // 100h
    m.reg8(0x41, 0x80 | 0x20 | 0x01);
    CHECK(m.run(kClockRate / 10000) && m.irqs() == 0);
    CHECK(m.run(kClockRate / 1000));
    CHECK(m.irqs() == 1 && (m.in(0x246) & 0x80)); // its handler read 8Fh, not 41h
    CHECK(m.peek(0x100) == 0x80 && m.peek(0x17f) == 0xff && m.peek(0x1ff) == 0x7f && m.peek(0x200) == 0);
    CHECK((m.read8(0x41) & 0x41) == 0x40 && (m.read8(0x41) & 0x40) == 0 && (m.in(0x246) & 0x80) == 0);
    // 16-bit data: the high byte's bit flipped, not the low's.
    channel3(0x4b);
    m.reg8(0x41, 0x80 | 0x40 | 0x01);
    CHECK(m.run(kClockRate / 500));
    CHECK(m.peek(0x100) == 0x00 && m.peek(0x101) == 0x81);
    // Auto-initialising, as Quake has it: new data in the PC's buffer
    // reaches the card's memory without another start.
    channel3(0x5b);
    m.reg8(0x41, 0x01);
    CHECK(m.run(kClockRate / 500));
    CHECK(m.peek(0x105) == 0x05);
    m.cpu.memory()[0x12005] = 0xee;
    CHECK(m.run(kClockRate / 500));
    CHECK(m.peek(0x105) == 0xee && (m.read8(0x41) & 1));
}

// A reset stops every voice.
void testReset() {
    Machine m;
    m.start();
    m.voice(1);
    m.addresses(0, 0, 100000);
    m.reg16(0x01, 0x0400);
    m.reg8(0x00, 0);
    CHECK(m.run(kClockRate / 100) && m.position() > 400);
    m.reg8(0x4c, 0);
    m.reg8(0x4c, 7);
    m.voice(1);
    CHECK((m.read8(0x80) & 3) == 3 && m.read8(0x8e) == (0xc0 | 13));
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.ultrasound",
                                        {
                                            {"found", [](const std::filesystem::path &) { testFound(); }},
                                            {"voice", [](const std::filesystem::path &) { testVoice(); }},
                                            {"16-bit", [](const std::filesystem::path &) { testSixteenBit(); }},
                                            {"end", [](const std::filesystem::path &) { testEnd(); }},
                                            {"loops", [](const std::filesystem::path &) { testLoops(); }},
                                            {"ramp", [](const std::filesystem::path &) { testRamp(); }},
                                            {"timers", [](const std::filesystem::path &) { testTimers(); }},
                                            {"dma", [](const std::filesystem::path &) { testDma(); }},
                                            {"reset", [](const std::filesystem::path &) { testReset(); }},
                                        });
