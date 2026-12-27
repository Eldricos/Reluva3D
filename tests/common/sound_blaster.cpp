// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The 8237 DMA controllers and the Sound Blaster (src/emulation/pc/), as a
// DOS program and a card reach them: the controllers' registers written
// and read on the port bus, the DSP's commands at its ports, its
// interrupts taken by x86 code on a processor attached to the board, its
// samples taken from memory by DMA, at a fixed pace so each run is the
// same.
//
//   reluva-tests common.unit.sound_blaster

#include "emulation/pc/board.h"
#include "emulation/pc/sound_blaster.h"
#include "emulation/x86/cpu.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <tuple>
#include <vector>

using namespace reluva;

namespace {

using Cpu = x86::Cpu;
using pc::Board;
using pc::kClockRate;
using pc::SoundBlaster;

constexpr uint32_t kCode = 0x2000;
constexpr uint32_t kHandler = 0x3000;
constexpr uint32_t kData = 0x5000;
constexpr uint32_t kBuffer = 0x12000; // page 1, offset 2000h: a word channel's address 9000h
constexpr uint64_t kInstructionsPerSecond = 10000000;

// sti; hlt; jmp to the hlt
const std::vector<uint8_t> kIdle = {0xfb, 0xf4, 0xeb, 0xfd};

// IRQ 5's handler: the card's interrupt acknowledged at `port` (22Eh for
// 8-bit samples, 22Fh for 16-bit), the controller's, and a count at kData.
std::vector<uint8_t> irqHandler(uint16_t port) {
    return {
        0x50, 0x52,                                    // push eax; push edx
        0x66, 0xba, uint8_t(port), uint8_t(port >> 8), // mov dx, port
        0xec,                                          // in al, dx
        0xb0, 0x20, 0xe6,          0x20,               // mov al, 20h; out 20h, al
        0xff, 0x05, 0x00,          0x50,
        0x00, 0x00,       // inc dword [kData]
        0x5a, 0x58, 0xcf, // pop edx; pop eax; iretd
    };
}

// A processor on a board with a card, its program at kCode.
struct Machine {
    Cpu cpu{16u << 20};
    Board board;
    SoundBlaster card;

    explicit Machine(SoundBlaster::Model model = SoundBlaster::Model::kSb16)
        : board(Board::Settings{kInstructionsPerSecond, {1996, 3, 4, 13, 45, 58}, 16 * 1024}),
          card(board.scheduler, board.dma, SoundBlaster::Settings{.model = model}) {
        cpu.setStack(0x100000);
        board.attach(cpu, Cpu::Dos{});
        card.map(board.bus);
        card.onIrq = [this](int irq, bool high) { board.pics.setIrq(irq, high); };
    }
    void place(uint32_t at, const std::vector<uint8_t> &code) {
        std::copy(code.begin(), code.end(), cpu.memory().begin() + at);
        cpu.noteWrite(at, uint32_t(code.size()));
    }
    // The program idles, IRQ 5 unmasked, its handler counting; the timer masked.
    void idle(uint16_t ackPort) {
        place(kHandler, irqHandler(ackPort));
        cpu.setGate(0x0d, {0x1b, kHandler, true, false});
        out(0x21, uint8_t((in(0x21) & ~0x20) | 0x01));
        place(kCode, kIdle);
        cpu.eip = kCode;
    }
    bool run(uint64_t cycles) {
        Cpu::RunEnd end = Cpu::RunEnd::kSlice;
        const Error e = board.run(cycles, end);
        if (e)
            std::fprintf(stderr, "sound blaster: %s\n", e.message.c_str());
        return !e;
    }
    uint32_t irqs() {
        uint32_t v = 0;
        std::memcpy(&v, cpu.memory().data() + kData, 4);
        return v;
    }
    uint8_t in(uint16_t port) { return uint8_t(board.bus.in(port, 1)); }
    void out(uint16_t port, uint8_t value) { board.bus.out(port, value, 1); }
    void dsp(std::initializer_list<uint8_t> bytes) {
        for (const uint8_t b : bytes)
            out(0x22c, b);
    }
    uint8_t reply() { return in(0x22a); }
    void resetDsp() {
        out(0x226, 1);
        out(0x226, 0);
    }
    // Channel 1, as a program sets it for 8-bit samples: masked, the
    // flip-flop cleared, its mode, address and count, its page, unmasked.
    void channel1(uint8_t mode, uint32_t address, uint16_t count) {
        out(0x0a, 0x05);
        out(0x0c, 0);
        out(0x0b, mode);
        out(0x02, uint8_t(address));
        out(0x02, uint8_t(address >> 8));
        out(0x83, uint8_t(address >> 16));
        out(0x03, uint8_t(count));
        out(0x03, uint8_t(count >> 8));
        out(0x0a, 0x01);
    }
};

void testDma() {
    Board board(Board::Settings{kInstructionsPerSecond, {}, 16 * 1024});
    Cpu cpu{1u << 20};
    board.attach(cpu, Cpu::Dos{});
    pc::PortBus &bus = board.bus;
    const auto out = [&](uint16_t port, uint8_t v) { bus.out(port, v, 1); };
    const auto in = [&](uint16_t port) { return uint8_t(bus.in(port, 1)); };
    for (int i = 0; i < 16; ++i)
        cpu.memory()[0x12340 + size_t(i)] = uint8_t(0xa0 + i);

    // Channel 1: read, single, address 12340h, 4 bytes (a count of 3).
    out(0x0c, 0);
    out(0x0b, 0x49);
    out(0x02, 0x40);
    out(0x02, 0x23);
    out(0x83, 0x01);
    out(0x03, 3);
    out(0x03, 0);
    CHECK(board.dma.masked(1)); // masked as at power on
    uint8_t got[8] = {};
    CHECK(board.dma.read(1, got, 2) == 0);
    out(0x0a, 0x01);
    CHECK(board.dma.read(1, got, 2) == 2 && got[0] == 0xa0 && got[1] == 0xa1);
    // Where it has got to, as a program polls it: address 2342h, count 1.
    out(0x0c, 0);
    CHECK(in(0x02) == 0x42 && in(0x02) == 0x23);
    CHECK(in(0x03) == 0x01 && in(0x03) == 0x00);
    CHECK(board.dma.remaining(1) == 2);
    // A write transfer from a channel set to read moves nothing.
    CHECK(board.dma.write(1, got, 2) == 0);
    // Past the terminal count it stops, masks itself, and the status says so.
    CHECK(board.dma.read(1, got, 8) == 2 && got[1] == 0xa3);
    CHECK(board.dma.masked(1) && board.dma.remaining(1) == 0);
    CHECK(in(0x08) == 0x02 && in(0x08) == 0x00); // cleared by reading it

    // Auto-initialising: it starts again from its base.
    out(0x0c, 0);
    out(0x02, 0x40);
    out(0x02, 0x23);
    out(0x03, 3);
    out(0x03, 0);
    out(0x0b, 0x59);
    out(0x0a, 0x01);
    CHECK(board.dma.read(1, got, 6) == 6 && got[3] == 0xa3 && got[4] == 0xa0 && got[5] == 0xa1);
    CHECK(!board.dma.masked(1));

    // Channel 5, words: the address in words, the page's bit 0 not used.
    for (int i = 0; i < 8; ++i)
        cpu.memory()[0x12000 + size_t(i)] = uint8_t(0x10 + i);
    out(0xd8, 0);
    out(0xd6, 0x49); // channel 5 (1 of the second), read, single
    out(0xc4, 0x00);
    out(0xc4, 0x90); // word 9000h: byte 12000h with page 1
    out(0x8b, 0x01);
    out(0xc6, 1);
    out(0xc6, 0); // 2 words
    out(0xd4, 0x01);
    CHECK(board.dma.read(5, got, 3) == 2 && got[0] == 0x10 && got[1] == 0x11); // whole words only
    CHECK(board.dma.read(5, got, 8) == 2 && got[0] == 0x12 && got[1] == 0x13);
    CHECK(board.dma.masked(5));
    // Master clear masks every channel.
    out(0x0a, 0x01);
    out(0x0d, 0);
    CHECK(board.dma.masked(1));
}

void testDsp() {
    Machine m;
    // Reset: AAh, there to read once 22Eh says so.
    m.resetDsp();
    CHECK((m.in(0x22e) & 0x80) != 0 && m.reply() == 0xaa);
    CHECK((m.in(0x22e) & 0x80) == 0 && (m.in(0x22c) & 0x80) == 0);
    m.dsp({0xe1});
    CHECK(m.reply() == 4 && m.reply() == 5);
    m.dsp({0xe0, 0x5a});
    CHECK(m.reply() == 0xa5);
    m.dsp({0xe4, 0x77, 0xe8});
    CHECK(m.reply() == 0x77);
    m.dsp({0xd8});
    CHECK(m.reply() == 0x00);
    m.dsp({0xd1, 0xd8});
    CHECK(m.reply() == 0xff);
    // Its IRQ and DMA channels in the mixer: IRQ 5, channels 1 and 5.
    m.out(0x224, 0x80);
    CHECK(m.in(0x225) == 0x02);
    m.out(0x224, 0x81);
    CHECK(m.in(0x225) == 0x22);
    // A command it doesn't do is named once, its parameters taken.
    std::vector<uint8_t> unsupported;
    m.card.onUnsupported = [&](uint8_t c) { unsupported.push_back(c); };
    m.dsp({0x74, 1, 2, 0x74, 3, 4, 0xe1});
    CHECK(unsupported == std::vector<uint8_t>{0x74});
    CHECK(m.reply() == 4 && m.reply() == 5);
    // F2h: the 8-bit interrupt, acknowledged by reading 22Eh.
    m.idle(0x22e);
    m.dsp({0xf2});
    CHECK(m.run(kClockRate / 1000) && m.irqs() == 1);
    CHECK(m.run(kClockRate / 1000) && m.irqs() == 1);

    // The other models' versions.
    for (const auto &[model, major, minor] :
         {std::tuple{SoundBlaster::Model::kSb20, 2, 1}, std::tuple{SoundBlaster::Model::kSbPro, 3, 0},
          std::tuple{SoundBlaster::Model::kSbPro2, 3, 2}}) {
        Machine o(model);
        o.resetDsp();
        CHECK(o.reply() == 0xaa);
        o.dsp({0xe1});
        CHECK(o.reply() == major && o.reply() == minor);
    }
}

void testBlaster() {
    Board board(Board::Settings{});
    const auto with = [&](SoundBlaster::Settings s) { return SoundBlaster(board.scheduler, board.dma, s).blaster(); };
    CHECK(with({}) == "A220 I5 D1 H5 T6");
    CHECK(with({.model = SoundBlaster::Model::kSbPro2, .base = 0x240, .irq = 7, .dma = 3}) == "A240 I7 D3 T4");
    CHECK(with({.model = SoundBlaster::Model::kSb20}) == "A220 I5 D1 T3");
}

// 8-bit mono by auto-initialising DMA, as most games play: a 1024-byte
// block on a 2048-byte buffer, at 10989 Hz by the time constant.
void testEightBit() {
    Machine m;
    x86::Memory &mem = m.cpu.memory();
    for (size_t i = 0; i < 2048; ++i)
        mem[kBuffer + i] = uint8_t(i < 1024 ? 0xc0 : 0x40);
    m.idle(0x22e);
    m.resetDsp();
    m.reply();
    m.channel1(0x59, kBuffer, 2047);
    m.dsp({0xd1, 0x40, 0xa5, 0x48, 0xff, 0x03, 0x1c}); // speaker on; 1000000 / 91 Hz; 1024 bytes; play
    CHECK(m.run(kClockRate));
    // 10989 samples a second, an interrupt each 1024.
    CHECK(m.irqs() == 10);
    std::vector<int16_t> out;
    m.card.produce(out);
    CHECK(out.size() / 2 >= size_t(SoundBlaster::kOutputRate) - 1 &&
          out.size() / 2 <= size_t(SoundBlaster::kOutputRate) + 1);
    // C0h is +40h, 40h -40h: at the card's full volume, 4000h and -4000h.
    size_t high = 0;
    size_t low = 0;
    for (size_t i = 0; i < out.size(); i += 2) {
        CHECK(out[i] == out[i + 1]);
        high += out[i] == 0x4000;
        low += out[i] == -0x4000;
    }
    CHECK(high > 18000 && low > 18000);
    // The half the DMA is in, as a game reads its count to know.
    m.out(0x0c, 0);
    const uint16_t count = uint16_t(m.in(0x03) | (m.in(0x03) << 8));
    CHECK(count < 2048);

    // DAh: this block is the last.
    m.dsp({0xda});
    CHECK(m.run(kClockRate / 2));
    const uint32_t after = m.irqs();
    CHECK(after == 11);
    CHECK(m.run(kClockRate / 2) && m.irqs() == after);
    out.clear();
    m.card.produce(out);
    CHECK(std::count(out.end() - 1000, out.end(), int16_t(0)) == 1000);
}

// The 16's 16-bit stereo: B6h, signed, on channel 5, at 22050 Hz by 41h;
// paused and continued; its interrupt at 22Fh.
void testSixteenBit() {
    Machine m;
    x86::Memory &mem = m.cpu.memory();
    for (size_t i = 0; i < 4096; i += 4) {
        const int16_t left = 1000;
        const int16_t right = -2000;
        std::memcpy(&mem[kBuffer + i], &left, 2);
        std::memcpy(&mem[kBuffer + i + 2], &right, 2);
    }
    m.idle(0x22f);
    m.resetDsp();
    m.reply();
    m.out(0x0c, 0);
    m.out(0xd4, 0x05);
    m.out(0xd8, 0);
    m.out(0xd6, 0x59); // channel 5: read, auto-initialising
    m.out(0xc4, 0x00);
    m.out(0xc4, 0x90);
    m.out(0x8b, 0x01);
    m.out(0xc6, 0xff);
    m.out(0xc6, 0x07); // 2048 words
    m.out(0xd4, 0x01);
    // 22050 Hz; 16-bit, auto-init, FIFO; signed stereo; 2048 samples (1024 frames) a block.
    m.dsp({0x41, 0x56, 0x22, 0xb6, 0x30, 0xff, 0x07});
    CHECK(m.run(kClockRate));
    CHECK(m.irqs() == 21); // 22050 / 1024
    std::vector<int16_t> out;
    m.card.produce(out);
    // The 16's master and voice up at the start: the samples as they are.
    CHECK(out.size() > 1000 && out[out.size() - 2] == 1000 && out.back() == -2000);
    // D5h pauses: no samples taken, no interrupts.
    m.dsp({0xd5});
    const uint32_t paused = m.irqs();
    m.out(0xd8, 0);
    const uint8_t at = m.in(0xc6);
    CHECK(m.run(kClockRate / 4) && m.irqs() == paused);
    m.out(0xd8, 0);
    CHECK(m.in(0xc6) == at);
    m.dsp({0xd6});
    CHECK(m.run(kClockRate / 4) && m.irqs() > paused);
    // The mixer's reset: -14 dB on the master and voice both, -28 dB in all.
    m.out(0x224, 0x00);
    m.out(0x225, 0x00);
    out.clear();
    CHECK(m.run(kClockRate / 10));
    m.card.produce(out);
    CHECK(out.back() == -79 || out.back() == -80);
    // The Pro's master register, kept as the 16's own.
    m.out(0x224, 0x22);
    m.out(0x225, 0xf3);
    m.out(0x224, 0x30);
    CHECK(m.in(0x225) == 0xf8);
    m.out(0x224, 0x31);
    CHECK(m.in(0x225) == 0x38);
    m.out(0x224, 0x22);
    CHECK(m.in(0x225) == 0xf3);
    // D9h: it ends at the block's end.
    m.dsp({0xd9});
    CHECK(m.run(kClockRate / 10));
    const uint32_t last = m.irqs();
    CHECK(m.run(kClockRate / 10) && m.irqs() == last);
}

// The Pro's stereo: the mixer's 0Eh bit 1, then the time constant for both
// channels' samples together, left first.
void testProStereo() {
    Machine m(SoundBlaster::Model::kSbPro2);
    x86::Memory &mem = m.cpu.memory();
    for (size_t i = 0; i < 1024; i += 2) {
        mem[kBuffer + i] = 0xa0;
        mem[kBuffer + i + 1] = 0x60;
    }
    m.idle(0x22e);
    m.resetDsp();
    m.reply();
    m.out(0x224, 0x0e);
    m.out(0x225, 0x02);
    m.channel1(0x49, kBuffer, 1023);
    m.dsp({0xd1, 0x40, 0xd3, 0x14, 0xff, 0x03}); // 22.2 kHz for both: 11.1 kHz frames; 1024 bytes
    CHECK(m.run(kClockRate / 20));
    std::vector<int16_t> out;
    m.card.produce(out);
    // Mid-block, 23 ms in; the block ends at 46 ms.
    CHECK(out.size() > 4000 && out[2000] == 0x2000 && out[2001] == -0x2000);
    CHECK(out.back() == 0);
    CHECK(m.run(kClockRate / 20) && m.irqs() == 1); // 512 frames at 11.1 kHz: 46 ms
    // The FM chip's level in the mixer: 26h's nibbles.
    m.out(0x224, 0x26);
    m.out(0x225, 0xf0);
    const auto [left, right] = m.card.fmGain();
    CHECK(left == 4096 && right < 10);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.sound_blaster",
                                        {
                                            {"dma", [](const std::filesystem::path &) { testDma(); }},
                                            {"dsp", [](const std::filesystem::path &) { testDsp(); }},
                                            {"blaster", [](const std::filesystem::path &) { testBlaster(); }},
                                            {"8-bit", [](const std::filesystem::path &) { testEightBit(); }},
                                            {"16-bit", [](const std::filesystem::path &) { testSixteenBit(); }},
                                            {"pro stereo", [](const std::filesystem::path &) { testProStereo(); }},
                                        });
