// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The PC's devices (src/emulation/pc/), as a DOS program reaches them: x86
// code on a processor attached to the board, its IN and OUT on the port
// bus and its interrupts through the 8259As, at a fixed pace so each run
// is the same; and the clock's queue and pace themselves.
//
//   reluva-tests common.unit.pc_devices

#include "audio/opl_chip.h"
#include "emulation/pc/board.h"
#include "emulation/pc/game_port.h"
#include "emulation/pc/clock.h"
#include "emulation/x86/cpu.h"
#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Cpu = x86::Cpu;
using pc::Board;
using pc::kClockRate;

constexpr uint32_t kCode = 0x2000;
constexpr uint32_t kData = 0x5000;
constexpr uint64_t kInstructionsPerSecond = 10000000; // a 10 MIPS processor

enum class Path { kStepped, kLooped, kJitted };
const Path kPaths[] = {Path::kStepped, Path::kLooped, Path::kJitted};

// A processor on a board, the board's DOS program at kCode.
struct Machine {
    Cpu cpu{16u << 20};
    Board board;

    explicit Machine(Path path = Path::kLooped, uint64_t rate = kInstructionsPerSecond, uint64_t limit = 0)
        : board(Board::Settings{rate, {1996, 3, 4, 13, 45, 58}, 16 * 1024, limit}) {
        cpu.cacheOn = path != Path::kStepped;
        cpu.jitOn = path == Path::kJitted;
        cpu.setStack(0x100000);
        board.attach(cpu, Cpu::Dos{});
    }
    void place(uint32_t at, const std::vector<uint8_t> &code) {
        std::copy(code.begin(), code.end(), cpu.memory().begin() + at);
        cpu.noteWrite(at, uint32_t(code.size()));
    }
    // A handler at `at` for `vector`, through an interrupt gate.
    void handler(uint8_t vector, uint32_t at, const std::vector<uint8_t> &code) {
        place(at, code);
        cpu.setGate(vector, {0x1b, at, true, false});
    }
    void start(const std::vector<uint8_t> &code, bool interrupts) {
        place(kCode, code);
        cpu.eip = kCode;
        if (interrupts)
            cpu.eflags |= Cpu::IF;
        else
            cpu.eflags &= ~Cpu::IF;
    }
    bool run(uint64_t cycles) {
        Cpu::RunEnd end = Cpu::RunEnd::kSlice;
        const Error e = board.run(cycles, end);
        if (e)
            std::fprintf(stderr, "pc: %s\n", e.message.c_str());
        return !e;
    }
    uint32_t data(uint32_t offset, int size = 4) {
        uint32_t v = 0;
        std::memcpy(&v, cpu.memory().data() + kData + offset, size_t(size));
        return v;
    }
    uint8_t in(uint16_t port) { return uint8_t(board.bus.in(port, 1)); }
    void out(uint16_t port, uint8_t value) { board.bus.out(port, value, 1); }
};

// (handler:) inc dword [kData + offset]; mov al, 20h; out 20h, al; iretd
std::vector<uint8_t> countingHandler(uint8_t offset) {
    return {0xff, 0x05, offset, 0x50, 0, 0, 0xb0, 0x20, 0xe6, 0x20, 0xcf};
}

// sti; hlt; jmp to the hlt
const std::vector<uint8_t> kIdle = {0xfb, 0xf4, 0xeb, 0xfd};
// mov al, 20h; out 20h, al; iretd
const std::vector<uint8_t> kEoi = {0xb0, 0x20, 0xe6, 0x20, 0xcf};

void testClock() {
    pc::Scheduler s;
    std::string order;
    s.schedule(100, [&](uint64_t at) {
        order += 'a';
        CHECK(at == 100 && s.now() == 100);
        s.schedule(100, [&](uint64_t) { order += 'd'; }); // the same cycle: in this advance, after the rest
    });
    s.schedule(50, [&](uint64_t) { order += 'b'; });
    s.schedule(100, [&](uint64_t) { order += 'c'; });
    const pc::Scheduler::Id gone = s.schedule(70, [&](uint64_t) { order += 'x'; });
    s.cancel(gone);
    s.cancel(gone);
    CHECK(s.next() == 50);
    s.advanceTo(99);
    CHECK(order == "b" && s.now() == 99);
    s.advanceTo(10); // never back
    CHECK(s.now() == 99);
    s.advanceTo(200);
    CHECK(order == "bacd" && s.now() == 200 && s.next() == ~uint64_t(0));
    // One that's already due runs at the next advance, at the time then.
    s.schedule(150, [&](uint64_t at) { CHECK(at == 200); });
    s.advanceTo(200);

    // A fixed pace loses nothing between slices: a second's instructions in
    // uneven slices are a second's cycles.
    pc::Pace p = pc::Pace::fixed(3000000);
    uint64_t executed = 0;
    uint64_t cycles = 0;
    for (uint64_t step = 1; executed < 3000000; step = step * 7 % 1013 + 1) {
        executed = std::min<uint64_t>(executed + step, 3000000);
        cycles += p.elapsed(executed);
    }
    CHECK(cycles == kClockRate);
    // instructionsFor: the fewest instructions that reach the cycles.
    for (const uint64_t want : std::vector<uint64_t>{1, 5, 1000, 123457, kClockRate * 3 + 11}) {
        pc::Pace q = pc::Pace::fixed(3000000, 0);
        q.elapsed(17); // a remainder to count with
        const uint64_t n = q.instructionsFor(want);
        pc::Pace enough = q;
        pc::Pace fewer = q;
        CHECK(enough.elapsed(17 + n) >= want);
        CHECK(n <= 1 || fewer.elapsed(17 + n - 1) < want);
    }
}

// BIOS's 18.2 Hz timer, then a program's 1000 Hz one, through IRQ 0 and
// its handler's EOI: the same on every path.
void testTimerInterrupts() {
    std::vector<uint32_t> counts[3];
    for (int i = 0; i < 3; ++i) {
        Machine m(kPaths[i]);
        m.handler(8, 0x3000, countingHandler(0));
        m.start(kIdle, true);
        CHECK(m.run(kClockRate));
        // Every 65536 of its clocks, 1193182 a second: the BIOS's setting
        // making no edge of its own, the output high already.
        CHECK(m.data(0) == 18);
        counts[i].push_back(m.data(0));

        Machine fast(kPaths[i]);
        fast.handler(8, 0x3000, countingHandler(0));
        // cli; counter 0: mode 2, a count of 1193 (04A9h); sti; hlt; jmp
        fast.start(
            {0xfa, 0xb0, 0x34, 0xe6, 0x43, 0xb0, 0xa9, 0xe6, 0x40, 0xb0, 0x04, 0xe6, 0x40, 0xfb, 0xf4, 0xeb, 0xfd},
            false);
        CHECK(fast.run(kClockRate));
        // 1000 in the second: 1193182 / 1193.
        CHECK(fast.data(0) == 1000);
        counts[i].push_back(fast.data(0));
        // Masked: no more.
        fast.out(0x21, 0xf9);
        const uint32_t before = fast.data(0);
        CHECK(fast.run(kClockRate / 10) && fast.data(0) == before);
        fast.out(0x21, 0xf8);
        CHECK(fast.run(kClockRate / 10) && fast.data(0) > before + 90);
    }
    CHECK(counts[0] == counts[1] && counts[1] == counts[2]);
}

// A program reading the timer: counter 0 latched and read twice; its
// status read back; counter 2 as a one-shot through port 61h, as a
// delay loop uses it; and the refresh bit toggling.
void testTimerReads() {
    Machine m;
    // Latch counter 0 and read it into kData + `at` (edx, zeroed first).
    const auto latchTo = [](uint8_t at) {
        return std::vector<uint8_t>{0xb0, 0x00, 0xe6, 0x43, 0x31, 0xd2, 0xe4, 0x40, 0x88, 0xc2,
                                    0xe4, 0x40, 0x88, 0xc6, 0x89, 0x15, at,   0x50, 0,    0};
    };
    std::vector<uint8_t> code = latchTo(0x00);
    for (const uint8_t b : {0xb9, 0xe8, 0x03, 0, 0, 0xe2, 0xfe}) // mov ecx, 1000; loop $
        code.push_back(b);
    for (const uint8_t b : latchTo(0x04))
        code.push_back(b);
    const std::vector<uint8_t> rest = {
        0xb0, 0xe2, 0xe6, 0x43, 0xe4, 0x40, 0xa2, 0x08, 0x50, 0, 0, // read back counter 0's status to +8
        0xb0, 0x00, 0xe6, 0x61,                                     // counter 2's gate low
        0xb0, 0xb0, 0xe6, 0x43,                                     // counter 2: mode 0, low then high
        0xb0, 0x64, 0xe6, 0x42, 0xb0, 0x00, 0xe6, 0x42,             // a count of 100
        0xb0, 0x01, 0xe6, 0x61,                                     // the gate high: counting
        0xe4, 0x61, 0xa2, 0x0c, 0x50, 0, 0,                         // port 61h to +12
        0xb9, 0xd0, 0x07, 0, 0, 0xe2, 0xfe,                         // mov ecx, 2000; loop $
        0xe4, 0x61, 0xa2, 0x0d, 0x50, 0, 0,                         // port 61h to +13
        // The refresh bit's changes in 200 reads, to +16:
        // xor ebx, ebx; mov ecx, 200; in al, 61h; and al, 10h; mov ah, al
        0x31, 0xdb, 0xb9, 0xc8, 0, 0, 0, 0xe4, 0x61, 0x24, 0x10, 0x88, 0xc4,
        // l: in al, 61h; and al, 10h; cmp al, ah; je +3; inc ebx; mov ah, al; loop l
        0xe4, 0x61, 0x24, 0x10, 0x38, 0xe0, 0x74, 0x03, 0x43, 0x88, 0xc4, 0xe2, 0xf3, 0x89, 0x1d, 0x10, 0x50, 0,
        0,          // mov [kData + 16], ebx
        0xfa, 0xf4, // cli; hlt
    };
    code.insert(code.end(), rest.begin(), rest.end());
    m.start(code, false);
    CHECK(m.run(kClockRate / 100));
    // Mode 3 counts down two a clock: about 1012 instructions, 120 of its clocks.
    const uint32_t first = m.data(0);
    const uint32_t second = m.data(4);
    const uint32_t down = (first - second) & 0xffff;
    CHECK(down >= 230 && down <= 250);
    const uint32_t status = m.data(8, 1);
    CHECK((status & 0x3f) == 0x36 && !(status & 0x40)); // the BIOS's control word, a count loaded
    CHECK((m.data(12, 1) & 0x21) == 0x01);              // the gate high, OUT still low
    CHECK((m.data(13, 1) & 0x21) == 0x21);              // and high once the count's done
    const uint32_t toggles = m.data(16);
    CHECK(toggles >= 6 && toggles <= 10); // every 18 clocks, in about 156
    CHECK(m.board.pit.output(2));
}

// A write bringing an event nearer than the run's slice ends the slice:
// counter 0 set to a one-shot of 10 clocks interrupts a busy loop at once.
void testNearerEvent() {
    std::vector<uint32_t> counts;
    for (const Path path : kPaths) {
        Machine m(path);
        m.handler(8, 0x3000, {0x89, 0x0d, 0x40, 0x50, 0, 0, 0xfa, 0xf4}); // mov [kData + 40h], ecx; cli; hlt
        // cli; counter 0 in mode 0, a count of 10; xor ecx, ecx; sti; l: inc ecx; jmp l
        m.start({0xfa, 0xb0, 0x30, 0xe6, 0x43, 0xb0, 0x0a, 0xe6, 0x40, 0xb0, 0x00, 0xe6, 0x40, 0x31, 0xc9, 0xfb, 0x41,
                 0xeb, 0xfd},
                false);
        m.place(kData + 0x40, {0xff, 0xff, 0xff, 0xff});
        CHECK(m.run(kClockRate / 100));
        // 11 clocks, 132 cycles: about 92 instructions, two a time round.
        const uint32_t at = m.data(0x40);
        CHECK(at >= 35 && at <= 55);
        counts.push_back(at);
    }
    CHECK(counts[0] == counts[1] && counts[1] == counts[2]);
}

// The 8259As by their ports: initialization, masks, priority and nesting,
// EOIs, rotation, polling, reading IRR and ISR, automatic EOI, level mode,
// the spurious IR7, and the slave through the master's IR2.
void testControllers() {
    pc::PortBus bus;
    pc::PicPair pics;
    pics.map(bus);
    const auto out = [&](uint16_t p, uint8_t v) { bus.out(p, v, 1); };
    const auto in = [&](uint16_t p) { return uint8_t(bus.in(p, 1)); };
    for (const auto &w : std::vector<std::pair<uint16_t, uint8_t>>{{0x20, 0x11},
                                                                   {0x21, 0x08},
                                                                   {0x21, 0x04},
                                                                   {0x21, 0x01},
                                                                   {0xa0, 0x11},
                                                                   {0xa1, 0x70},
                                                                   {0xa1, 0x02},
                                                                   {0xa1, 0x01}})
        out(w.first, w.second);
    CHECK(in(0x21) == 0 && in(0xa1) == 0 && !pics.output());
    // IRQs 3 and 1: 1 first; 3 waits behind it until its EOI.
    pics.setIrq(3, true);
    pics.setIrq(1, true);
    CHECK(pics.output() && pics.acknowledge() == 0x09);
    CHECK(!pics.output()); // 3 is below 1, in service
    out(0x20, 0x0a);       // OCW3: read IRR
    CHECK(in(0x20) == 0x08);
    out(0x20, 0x0b); // read ISR
    CHECK(in(0x20) == 0x02);
    // IRQ 0 is above 1: it nests.
    pics.setIrq(0, true);
    CHECK(pics.output() && pics.acknowledge() == 0x08 && in(0x20) == 0x03);
    out(0x20, 0x20); // non-specific EOI: 0, the highest in service
    CHECK(in(0x20) == 0x02 && !pics.output());
    out(0x20, 0x61); // specific EOI for 1
    CHECK(in(0x20) == 0 && pics.output() && pics.acknowledge() == 0x0b);
    out(0x20, 0x20);
    // Masked, a request waits; unmasked, it's given.
    pics.setIrq(0, false);
    pics.setIrq(0, true);
    out(0x21, 0x01);
    CHECK(!pics.output() && in(0x21) == 0x01);
    out(0x21, 0x00);
    CHECK(pics.output() && pics.acknowledge() == 0x08);
    out(0x20, 0x20);
    // Edge triggered: a line held high asks once.
    CHECK(!pics.output());
    // A request dropped before INTA: the spurious IR7, nothing in service.
    pics.setIrq(5, false);
    pics.setIrq(5, true);
    pics.setIrq(5, false);
    CHECK(pics.acknowledge() == 0x0f);
    out(0x20, 0x0b);
    CHECK(in(0x20) == 0);
    // The slave: IRQ 10 comes through IR2 as vector 72h, both in service.
    pics.setIrq(10, true);
    CHECK(pics.output() && pics.acknowledge() == 0x72);
    out(0xa0, 0x0b);
    CHECK(in(0xa0) == 0x04 && in(0x20) == 0x04);
    out(0xa0, 0x20);
    out(0x20, 0x20);
    CHECK(in(0xa0) == 0 && in(0x20) == 0);
    // Set priority: 4 the lowest, so 5 is the highest; 5 before 3.
    out(0x20, 0xc4);
    pics.setIrq(3, false);
    pics.setIrq(3, true);
    pics.setIrq(5, true);
    CHECK(pics.acknowledge() == 0x0d);
    out(0x20, 0xa0); // rotate on non-specific EOI: 5 the lowest now
    CHECK(pics.acknowledge() == 0x0b);
    out(0x20, 0x20);
    // Poll: the read is the acknowledge.
    out(0x20, 0xc7); // 7 the lowest again
    pics.setIrq(6, false);
    pics.setIrq(6, true);
    out(0x20, 0x0c);
    CHECK(in(0x20) == 0x86);
    out(0x20, 0x0b);
    CHECK(in(0x20) == 0x40);
    out(0x20, 0x20);
    out(0x20, 0x0c);
    CHECK(in(0x20) == 0);
    // Automatic EOI: nothing kept in service.
    for (const uint8_t v : {0x11, 0x08, 0x04, 0x03})
        out(v == 0x11 ? 0x20 : 0x21, v);
    pics.setIrq(4, false);
    pics.setIrq(4, true);
    CHECK(pics.acknowledge() == 0x0c);
    out(0x20, 0x0b);
    CHECK(in(0x20) == 0);
    // Level mode: asking while the line is high, again after the EOI.
    for (int irq = 0; irq < 8; ++irq)
        pics.setIrq(irq, false);
    for (const uint8_t v : {0x19, 0x08, 0x04, 0x01})
        out(v == 0x19 ? 0x20 : 0x21, v);
    pics.setIrq(4, false);
    pics.setIrq(4, true);
    CHECK(pics.acknowledge() == 0x0c && !pics.output());
    out(0x20, 0x20);
    CHECK(pics.output() && pics.acknowledge() == 0x0c);
    out(0x20, 0x20);
    pics.setIrq(4, false);
    CHECK(!pics.output());
}

// The keyboard's bytes to a program's IRQ 1 handler, a byte's time apart;
// the controller's commands and the keyboard's.
void testKeyboard() {
    Machine m;
    m.handler(8, 0x3000, kEoi);
    // (handler:) in al, 60h; mov [ebx], al; inc ebx; mov al, 20h; out 20h, al; iretd
    m.handler(9, 0x3100, {0xe4, 0x60, 0x88, 0x03, 0x43, 0xb0, 0x20, 0xe6, 0x20, 0xcf});
    m.start(kIdle, true);
    m.cpu.reg[Cpu::EBX] = kData;
    const std::vector<uint8_t> keys = {0x1e, 0x9e, 0xe0, 0x48, 0xe0, 0xc8}; // A, then the up arrow
    m.board.keyboard.fromKeyboard(keys);
    CHECK(m.run(kClockRate / 1000 * 3)); // three bytes' time
    CHECK(m.cpu.reg[Cpu::EBX] == kData + 3);
    CHECK(m.run(kClockRate / 100));
    CHECK(m.cpu.reg[Cpu::EBX] == kData + 6);
    for (size_t i = 0; i < keys.size(); ++i)
        CHECK(m.data(uint32_t(i), 1) == keys[i]);

    // IRQ 1 off in the command byte, the rest read here by polling.
    m.out(0x64, 0x60);
    m.out(0x60, 0x44);
    m.out(0x64, 0x20);
    CHECK((m.in(0x64) & 0x09) == 0x09 && m.in(0x60) == 0x44 && !(m.in(0x64) & 0x01));
    const auto next = [&m]() -> int {
        CHECK(m.run(pc::KeyboardController::kByteCycles * 2));
        if (!(m.in(0x64) & 0x01))
            return -1;
        return m.in(0x60);
    };
    const auto answers = [&](uint8_t command) {
        m.out(0x60, command);
        std::vector<int> got;
        for (int b = next(); b >= 0; b = next())
            got.push_back(b);
        return got;
    };
    m.out(0x64, 0xaa);
    CHECK(m.in(0x60) == 0x55);
    m.out(0x64, 0xab);
    CHECK(m.in(0x60) == 0x00);
    CHECK(answers(0xf2) == (std::vector<int>{0xfa, 0xab, 0x41}));
    CHECK(answers(0xee) == (std::vector<int>{0xee}));
    CHECK(answers(0xff) == (std::vector<int>{0xfa, 0xaa}));
    CHECK(answers(0x12) == (std::vector<int>{0xfe}));
    CHECK(answers(0xf0) == (std::vector<int>{0xfa}) && answers(0x00) == (std::vector<int>{0xfa, 0x41}));
    CHECK(answers(0xed) == (std::vector<int>{0xfa}) && answers(0x07) == (std::vector<int>{0xfa}));
    // Scanning off: keys go nowhere; on again, they come.
    CHECK(answers(0xf5) == (std::vector<int>{0xfa}));
    m.board.keyboard.fromKeyboard(keys);
    CHECK(next() == -1);
    CHECK(answers(0xf4) == (std::vector<int>{0xfa}));
    m.board.keyboard.fromKeyboard(std::vector<uint8_t>{0x1e});
    CHECK(next() == 0x1e);
    // The interface off (ADh): a key waits for AEh.
    m.out(0x64, 0xad);
    m.board.keyboard.fromKeyboard(std::vector<uint8_t>{0x9e});
    CHECK(next() == -1);
    m.out(0x64, 0xae);
    CHECK(next() == 0x9e);
    // D2h: a byte as if the keyboard sent it.
    m.out(0x64, 0xd2);
    m.out(0x60, 0x2c);
    CHECK(next() == 0x2c);
    // A20 and the reset, by the output port.
    std::vector<bool> a20;
    int resets = 0;
    m.board.keyboard.onA20 = [&](bool on) { a20.push_back(on); };
    m.board.keyboard.onReset = [&] { ++resets; };
    CHECK(m.board.keyboard.a20());
    m.out(0x64, 0xd1);
    m.out(0x60, 0x01);
    CHECK(!m.board.keyboard.a20() && a20 == std::vector<bool>{false});
    m.out(0x64, 0xd0);
    CHECK((m.in(0x60) & 0x03) == 0x01);
    m.out(0x64, 0xd1);
    m.out(0x60, 0x03);
    CHECK(m.board.keyboard.a20() && a20.size() == 2 && resets == 0);
    m.out(0x64, 0xfe);
    CHECK(resets == 1);
    m.out(0x64, 0xd1);
    m.out(0x60, 0x02);
    CHECK(resets == 2 && m.board.keyboard.a20());
}

// The CMOS clock: the date and time, in BCD and binary and 12 hours; time
// going on with the machine's; SET; UIP; the periodic interrupt to a
// program's IRQ 8 handler; the alarm; and the BIOS's memory sizes.
void testCmos() {
    Machine m;
    m.handler(8, 0x3000, kEoi);
    // (handler, IRQ 8:) inc dword [kData + 20h]; register C read; EOI to both; iretd
    m.handler(
        0x70, 0x3200,
        {0xff, 0x05, 0x20, 0x50, 0, 0, 0xb0, 0x0c, 0xe6, 0x70, 0xe4, 0x71, 0xb0, 0x20, 0xe6, 0xa0, 0xe6, 0x20, 0xcf});
    m.start(kIdle, true);
    const auto reg = [&m](uint8_t index) {
        m.out(0x70, index);
        return m.in(0x71);
    };
    const auto setReg = [&m](uint8_t index, uint8_t v) {
        m.out(0x70, index);
        m.out(0x71, v);
    };
    CHECK(reg(0x00) == 0x58 && reg(0x02) == 0x45 && reg(0x04) == 0x13);
    CHECK(reg(0x07) == 0x04 && reg(0x08) == 0x03 && reg(0x09) == 0x96 && reg(0x32) == 0x19);
    CHECK(reg(0x06) == 2); // 4 March 1996, a Monday
    CHECK(m.run(kClockRate * 3));
    CHECK(reg(0x00) == 0x01 && reg(0x02) == 0x46); // 13:46:01
    setReg(0x0b, 0x06);                            // binary, 24 hours
    CHECK(reg(0x00) == 1 && reg(0x04) == 13 && reg(0x09) == 96);
    setReg(0x0b, 0x00); // BCD, 12 hours: 1 PM
    CHECK(reg(0x04) == 0x81);
    setReg(0x04, 0x12); // 12 AM: midnight
    CHECK(m.board.cmos.now().hour == 0);
    // SET holds the time while it's set; written, it goes on from there.
    setReg(0x0b, 0x82);
    setReg(0x00, 0x30);
    setReg(0x02, 0x15);
    setReg(0x04, 0x10);
    setReg(0x09, 0x99);
    setReg(0x08, 0x12);
    setReg(0x07, 0x31);
    CHECK(m.run(kClockRate * 2));
    CHECK(reg(0x00) == 0x30 && !(reg(0x0a) & 0x80));
    setReg(0x0b, 0x02);
    CHECK(m.run(kClockRate * 3 / 2));
    const pc::Cmos::DateTime t = m.board.cmos.now();
    CHECK(t.year == 1999 && t.month == 12 && t.day == 31 && t.hour == 10 && t.minute == 15 && t.second == 31);
    CHECK(reg(0x06) == 6); // a Friday
    // Over the century: 23:59:59 on 31 December 1999, then 1 January 2000.
    setReg(0x0b, 0x82);
    setReg(0x00, 0x59);
    setReg(0x02, 0x59);
    setReg(0x04, 0x23);
    setReg(0x0b, 0x02);
    CHECK(m.run(kClockRate * 3 / 2));
    CHECK(reg(0x09) == 0x00 && reg(0x32) == 0x20 && reg(0x07) == 0x01 && reg(0x08) == 0x01 && reg(0x06) == 7);
    // UIP: high a little each second, low the rest.
    int high = 0;
    int low = 0;
    for (int i = 0; i < 2200; ++i) {
        CHECK(m.run(kClockRate / 2000));
        (reg(0x0a) & 0x80 ? high : low)++;
    }
    CHECK(high >= 2 && high <= 10 && low > 2000);
    // The periodic interrupt at 1024 Hz, IRQ 8 unmasked on the slave.
    m.out(0xa1, 0xfe);
    reg(0x0c);
    setReg(0x0b, 0x42);
    CHECK(m.run(kClockRate / 2));
    const uint32_t ticks = m.data(0x20);
    CHECK(ticks >= 510 && ticks <= 514);
    setReg(0x0b, 0x02);
    CHECK(m.run(kClockRate / 10) && m.data(0x20) <= ticks + 1);
    // PF is set by each period whether or not it interrupts.
    CHECK((reg(0x0c) & 0x40) != 0);
    // The alarm, 2 seconds on, with only its interrupt enabled.
    m.out(0xa1, 0xff);
    const pc::Cmos::DateTime now = m.board.cmos.now();
    const auto bcd = [](int v) { return uint8_t((v / 10) << 4 | v % 10); };
    setReg(0x01, bcd((now.second + 2) % 60));
    setReg(0x03, 0xc0); // any minute
    setReg(0x05, 0xff); // any hour
    setReg(0x0b, 0x22);
    reg(0x0c);
    CHECK(m.run(kClockRate / 2));
    CHECK(!(reg(0x0c) & 0x20));
    CHECK(m.run(kClockRate * 3));
    const uint8_t c = reg(0x0c);
    CHECK((c & 0xa0) == 0xa0);
    // The BIOS's memory: 640 KiB base, 15 MiB extended, the checksum.
    CHECK(reg(0x15) == 0x80 && reg(0x16) == 0x02 && reg(0x17) == 0x00 && reg(0x18) == 0x3c);
    CHECK(reg(0x30) == 0x00 && reg(0x31) == 0x3c);
    unsigned sum = 0;
    for (uint8_t i = 0x10; i <= 0x2d; ++i)
        sum += reg(i);
    CHECK(reg(0x2e) == uint8_t(sum >> 8) && reg(0x2f) == uint8_t(sum));
    CHECK(reg(0x0d) == 0x80);
    setReg(0x40, 0x5a); // the rest is memory
    CHECK(reg(0x40) == 0x5a);
    m.out(0x70, 0x8f);
    CHECK(m.board.cmos.nmiMasked());
}

// An AdLib's test, as programs make it: both timers reset, the status
// clear; timer 1 started at 80 µs; past it, the status says so.
void testOpl() {
    Machine m;
    audio::OPLChip chip(audio::OPLChip::kOPL2);
    m.board.placeOpl(chip, 0x388);
    m.start(
        {
            0xba, 0x88, 0x03, 0,    0,                // mov edx, 388h
            0xb0, 0x04, 0xee, 0x42, 0xb0, 0x60,       // register 4: 60h, both timers reset
            0xee, 0x4a, 0xb0, 0x04, 0xee, 0x42,       //
            0xb0, 0x80, 0xee, 0x4a,                   // and 80h, the IRQ reset
            0xec, 0xa2, 0x30, 0x50, 0,    0,          // the status to +30h
            0xb0, 0x02, 0xee, 0x42, 0xb0, 0xff,       // register 2: FFh
            0xee, 0x4a, 0xb0, 0x04, 0xee, 0x42,       //
            0xb0, 0x21, 0xee, 0x4a,                   // register 4: 21h, timer 1 started
            0xb9, 0xe8, 0x03, 0,    0,    0xe2, 0xfe, // mov ecx, 1000; loop $ (100 µs)
            0xec, 0xa2, 0x31, 0x50, 0,    0,          // the status to +31h
            0xfa, 0xf4,                               // cli; hlt
        },
        false);
    CHECK(m.run(kClockRate / 1000));
    CHECK((m.data(0x30, 1) & 0xe0) == 0x00);
    CHECK((m.data(0x31, 1) & 0xe0) == 0xc0);
    CHECK(chip.cycles() > 0 && m.in(0x38a) == 0xff); // an OPL2 has two ports
}

// At the wall clock: the machine's time is the host's, a halted processor
// waiting for it.
void testWallClock() {
    Machine m(Path::kLooped, 0);
    m.start({0xfa, 0xf4}, false);
    const uint64_t before = m.board.now();
    const auto host = std::chrono::steady_clock::now();
    CHECK(m.run(kClockRate / 20));
    const auto took = std::chrono::steady_clock::now() - host;
    CHECK(m.board.now() >= before + kClockRate / 20);
    CHECK(took >= std::chrono::milliseconds(40));
}

// The game port, as a game reads a stick: 201h written, then a count of
// the loops while an axis's bit stays set, the count longer the further
// right the stick; B's axes, with no stick, never falling; the buttons
// 0 while held.
void testGamePort() {
    for (const Path path : kPaths) {
        Machine m(path);
        pc::GamePort port(m.board.scheduler);
        port.map(m.board.bus);
        CHECK(m.board.bus.deviceAt(0x201) == &port && !m.board.bus.deviceAt(0x200));
        port.connect(true, false);
        CHECK(m.in(0x201) == 0xf0); // nothing started: the axes at 0, no button held
        // mov dx, 201h; out dx, al; xor ecx, ecx;
        // l: in al, dx; inc ecx; test al, 1; jnz l; mov [kData], ecx; jmp $
        const std::vector<uint8_t> count = {0x66, 0xba, 0x01, 0x02, 0xee, 0x31, 0xc9, 0xec, 0x41, 0xa8, 0x01,
                                            0x75, 0xfa, 0x89, 0x0d, 0x00, 0x50, 0x00, 0x00, 0xeb, 0xfe};
        const auto measure = [&](double place) {
            port.setAxis(0, place);
            m.start(count, false);
            CHECK(m.run(kClockRate / 100));
            return m.data(0);
        };
        const uint32_t left = measure(-1);
        const uint32_t middle = measure(0);
        const uint32_t right = measure(1);
        CHECK(left > 0 && left < middle && middle < right);
        // 24.2 us at the left, 1124.2 at the right: 4 instructions a loop at 10 million a second.
        CHECK(left >= 55 && left <= 65 && right >= 2800 && right <= 2830);
        CHECK(port.axisCycles(0) == uint64_t(1124.2 * double(kClockRate) / 1e6));
        CHECK((m.in(0x201) & 0x0f) == 0x0c); // A's fallen, B's held up
        port.setButtons(0x05);
        CHECK((m.in(0x201) & 0xf0) == 0xa0);
        CHECK(port.biosReading(0) == 255 && port.biosReading(2) == 0);
    }
}

// At the wall clock with a limit: a busy processor runs no more than its
// instructions a second, and waits out the rest of the time.
void testSpeedLimit() {
    for (const Path path : kPaths) {
        Machine m(path, 0, 1000000);
        m.start({0xeb, 0xfe}, false); // jmp $
        const uint64_t executed = m.cpu.executed();
        const auto host = std::chrono::steady_clock::now();
        CHECK(m.run(kClockRate / 10));
        const auto took = std::chrono::steady_clock::now() - host;
        CHECK(m.board.now() >= kClockRate / 10);
        // No more than the limit's for the time it took, and the last
        // slice's few more: a sleep past the end leaves instructions owed,
        // which the run pays before it ends. Half the tenth of a second's
        // at least: owed time is a twentieth of a second's at most.
        const uint64_t ran = m.cpu.executed() - executed;
        const auto ms = uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(took).count());
        if (ran > (ms + 1) * 1000 + 1000 || ran < 50000)
            std::fprintf(stderr, "speed limit: %llu instructions in %llu ms\n", static_cast<unsigned long long>(ran),
                         static_cast<unsigned long long>(ms));
        CHECK(ran <= (ms + 1) * 1000 + 1000 && ran >= 50000);
        CHECK(took >= std::chrono::milliseconds(80));
    }
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.pc_devices",
           {
               {"clock", [](const std::filesystem::path &) { testClock(); }},
               {"timer interrupts", [](const std::filesystem::path &) { testTimerInterrupts(); }},
               {"timer reads", [](const std::filesystem::path &) { testTimerReads(); }},
               {"nearer event", [](const std::filesystem::path &) { testNearerEvent(); }},
               {"controllers", [](const std::filesystem::path &) { testControllers(); }},
               {"keyboard", [](const std::filesystem::path &) { testKeyboard(); }},
               {"cmos", [](const std::filesystem::path &) { testCmos(); }},
               {"opl", [](const std::filesystem::path &) { testOpl(); }},
               {"wall clock", [](const std::filesystem::path &) { testWallClock(); }},
               {"speed limit", [](const std::filesystem::path &) { testSpeedLimit(); }},
               {"game port", [](const std::filesystem::path &) { testGamePort(); }},
           });
