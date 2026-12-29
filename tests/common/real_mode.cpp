// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The 16-bit processor in real mode (docs/common/x86/cpu16.md#real-mode),
// running hand-encoded programs as DOS starts them: segments as
// paragraphs and A20, the vector table with handlers of the program's and
// native ones it chains to, exceptions taken as interrupts, the external
// interrupt with STI's hold and HLT, INS and OUTS, and what tells a 386.
//
//   reluva-tests common.unit.real_mode

#include "emulation/x86/cpu16.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace {

using namespace reluva;
using x86::Cpu16;
using x86::farPointer;
using RunEnd = Cpu16::RunEnd;

constexpr uint16_t kCode = 0x1000;
constexpr uint16_t kData = 0x2000;

// 1 MB and its high memory; the program at 1000:0100, its data at 2000:0000.
struct Machine {
    Cpu16 cpu{0x110000};

    Machine() {
        cpu.setRealMode(0xf800);
        CHECK(cpu.setSegment(Cpu16::SS, 0x9000));
        cpu.set16(Cpu16::SP, 0xfffe);
    }
    void put(uint16_t segment, uint16_t offset, const std::vector<uint8_t> &bytes) {
        std::copy(bytes.begin(), bytes.end(), cpu.memory().begin() + (uint32_t(segment) << 4) + offset);
    }
    void vector(uint8_t n, uint16_t segment, uint16_t offset) {
        cpu.memory()[n * 4u] = uint8_t(offset);
        cpu.memory()[n * 4u + 1] = uint8_t(offset >> 8);
        cpu.memory()[n * 4u + 2] = uint8_t(segment);
        cpu.memory()[n * 4u + 3] = uint8_t(segment >> 8);
    }
    // Runs the program from 1000:0100 till it halts.
    void start(const std::vector<uint8_t> &program) {
        put(kCode, 0x100, program);
        CHECK(cpu.setSegment(Cpu16::CS, kCode));
        cpu.ip = 0x100;
    }
    RunEnd run(uint64_t instructions = 1000) {
        RunEnd end = RunEnd::kSlice;
        const Error e = cpu.run(instructions, end);
        CHECK(!e);
        if (e)
            std::fprintf(stderr, "  %s\n", e.message.c_str());
        return end;
    }
    uint16_t data(uint16_t offset) const { return cpu.read16(farPointer(kData, offset)); }
};

// mov ax, 2000h; mov ds, ax
const std::vector<uint8_t> kDataSegment = {0xb8, 0x00, 0x20, 0x8e, 0xd8};

std::vector<uint8_t> operator+(std::vector<uint8_t> a, const std::vector<uint8_t> &b) {
    a.insert(a.end(), b.begin(), b.end());
    return a;
}

// A segment register's value is its base over 16; with A20 off, FFFF:0010
// is 0:0, as on an 8086, and with it on the first byte past 1 MB.
void testSegments() {
    for (const bool a20 : {false, true}) {
        Machine m;
        m.cpu.setA20(a20);
        CHECK(m.cpu.a20() == a20);
        m.cpu.memory()[0] = 0x78;
        m.cpu.memory()[1] = 0x56;
        m.cpu.memory()[0x100000] = 0xbc;
        m.cpu.memory()[0x100001] = 0x9a;
        m.start(kDataSegment + std::vector<uint8_t>{0xc7, 0x06, 0x10, 0x00, 0x34, 0x12, // mov word [10h], 1234h
                                                    0xb8, 0xff, 0xff, 0x8e, 0xc0,       // mov ax, 0FFFFh; mov es, ax
                                                    0x26, 0xa1, 0x10, 0x00,             // mov ax, es:[10h]
                                                    0xa3, 0x20, 0x00,                   // mov [20h], ax
                                                    0xf4});
        CHECK(m.run() == RunEnd::kHalted);
        CHECK(m.cpu.memory()[0x20010] == 0x34 && m.data(0x10) == 0x1234);
        CHECK(m.data(0x20) == (a20 ? 0x9abc : 0x5678));
    }
    // A far procedure called from C++, as a host calls a program's handler.
    Machine m;
    m.put(kCode, 0x200, {0xb8, 0x07, 0x00, 0xcb}); // mov ax, 7; retf
    uint32_t result = 0;
    CHECK(!m.cpu.call(farPointer(kCode, 0x200), {}, result) && (result & 0xffff) == 7);
}

// INT through the vector table to the program's own handler, IF cleared
// in it and back after IRET; one the host answers first; and a handler of
// the program's that chains to a native one, keeping its carry.
void testInterrupts() {
    Machine m;
    m.vector(0x60, kCode, 0x300);
    m.put(kCode, 0x300, {0x9c, 0x58, 0xa3, 0x30, 0x00, 0xcf}); // pushf; pop ax; mov [30h], ax; iret
    m.cpu.interrupt = [](Cpu16 &c, uint8_t n) {
        if (n != 0x21)
            return false;
        c.set16(Cpu16::AX, 0x4242);
        return true;
    };
    const x86::FarPointer bios = m.cpu.addInterruptNative("video", [](Cpu16 &c) {
        c.set16(Cpu16::AX, 0x1111);
        c.flags |= Cpu16::CF;
        return uint16_t(0);
    });
    CHECK(m.cpu.read8(bios) == 0xcf && m.cpu.nativeName(bios) && *m.cpu.nativeName(bios) == "video");
    m.vector(0x10, kCode, 0x400);
    // pushf; call far cs:[500h]; inc ax; retf 2
    m.put(kCode, 0x400, {0x9c, 0x2e, 0xff, 0x1e, 0x00, 0x05, 0x40, 0xca, 0x02, 0x00});
    m.put(kCode, 0x500, {uint8_t(bios), uint8_t(bios >> 8), uint8_t(bios >> 16), uint8_t(bios >> 24)});
    m.start(kDataSegment + std::vector<uint8_t>{0xfb, 0xcd, 0x60,             // sti; int 60h
                                                0x9c, 0x58, 0xa3, 0x32, 0x00, // pushf; pop ax; mov [32h], ax
                                                0xcd, 0x21, 0xa3, 0x34, 0x00, // int 21h; mov [34h], ax
                                                0xf8, 0xcd, 0x10,             // clc; int 10h
                                                0xa3, 0x40, 0x00,             // mov [40h], ax
                                                0x9c, 0x58, 0xa3, 0x42, 0x00, // pushf; pop ax; mov [42h], ax
                                                0xfa, 0xf4});
    CHECK(m.run() == RunEnd::kHalted);
    CHECK(!(m.data(0x30) & Cpu16::IF) && (m.data(0x32) & Cpu16::IF));
    CHECK(m.data(0x34) == 0x4242);
    CHECK(m.data(0x40) == 0x1112 && (m.data(0x42) & Cpu16::CF));
    CHECK(m.cpu.get16(Cpu16::SP) == 0xfffe);
}

// A division by zero, an invalid opcode and BOUND's failure go to
// interrupts 0, 6 and 5, their frames at the instruction itself.
void testExceptions() {
    Machine m;
    // push bp; mov bp, sp; add word [bp+2], N; inc word [M]; pop bp; iret
    const auto handler = [](uint8_t skip, uint8_t counter) {
        return std::vector<uint8_t>{0x55, 0x8b, 0xec, 0x83, 0x46, 0x02, skip, 0xff, 0x06, counter, 0x00, 0x5d, 0xcf};
    };
    m.put(kCode, 0x600, handler(2, 0x50));
    m.put(kCode, 0x700, handler(4, 0x52));
    m.put(kCode, 0x800, handler(2, 0x54));
    m.vector(0, kCode, 0x600);
    m.vector(5, kCode, 0x700);
    m.vector(6, kCode, 0x800);
    m.start(kDataSegment + std::vector<uint8_t>{0xb3, 0x00, 0xf6, 0xf3,                   // mov bl, 0; div bl
                                                0x0f, 0x0b,                               // ud2
                                                0xc7, 0x06, 0x60, 0x00, 0x0a, 0x00,       // mov word [60h], 10
                                                0xc7, 0x06, 0x62, 0x00, 0x14, 0x00,       // mov word [62h], 20
                                                0xb8, 0x05, 0x00, 0x62, 0x06, 0x60, 0x00, // mov ax, 5; bound ax, [60h]
                                                0xb8, 0x0f, 0x00, 0x62, 0x06, 0x60, 0x00, // mov ax, 15; bound ax, [60h]
                                                0xf4});
    CHECK(m.run() == RunEnd::kHalted);
    CHECK(m.data(0x50) == 1 && m.data(0x52) == 1 && m.data(0x54) == 1);
    // LAR is protected mode's alone.
    Machine l;
    l.put(kCode, 0x800, handler(3, 0x56));
    l.vector(6, kCode, 0x800);
    l.start(kDataSegment + std::vector<uint8_t>{0x0f, 0x02, 0xc3, 0xf4}); // lar ax, bx
    CHECK(l.run() == RunEnd::kHalted && l.data(0x56) == 1);
    // In protected mode they're faults that end the run, as before.
    Cpu16 p(0x20000);
    const uint16_t code = p.allocateSelectors();
    p.setDescriptor(code, {.base = 0x10000, .limit = 0xffff, .present = true, .code = true, .writable = false});
    const uint16_t stack = p.allocateSelectors();
    p.setDescriptor(stack, {.base = 0x18000, .limit = 0x7fff, .present = true, .code = false, .writable = true});
    CHECK(p.setSegment(Cpu16::SS, stack));
    p.set16(Cpu16::SP, 0x7000);
    std::copy_n(std::vector<uint8_t>{0x0f, 0x0b}.begin(), 2, p.memory().begin() + 0x10000);
    uint32_t result = 0;
    CHECK(p.call(farPointer(code, 0), {}, result).message.find("isn't known") != std::string::npos);
}

// The external interrupt: held while IF is clear, and for one instruction
// after STI; it wakes HLT, which otherwise ends the run; acknowledged for
// its vector, and told to `interrupt` as the external one.
void testExternal() {
    Machine m;
    int acknowledged = 0;
    bool external = false;
    m.cpu.acknowledge = [&](Cpu16 &c) {
        ++acknowledged;
        c.setInterruptLine(false);
        return uint8_t(8);
    };
    m.cpu.interrupt = [&](Cpu16 &c, uint8_t n) {
        if (n == 8)
            external = c.takingExternal();
        return false;
    };
    m.vector(8, kCode, 0x900);
    // inc word [70h]; mov ax, [72h]; mov [74h], ax; iret
    m.put(kCode, 0x900, {0xff, 0x06, 0x70, 0x00, 0xa1, 0x72, 0x00, 0xa3, 0x74, 0x00, 0xcf});
    m.start(kDataSegment + std::vector<uint8_t>{0xfa, 0xfb,                         // cli; sti
                                                0xc7, 0x06, 0x72, 0x00, 0x01, 0x00, // mov word [72h], 1
                                                0xfb, 0xf4,                         // sti; hlt
                                                0xc7, 0x06, 0x76, 0x00, 0xef, 0xbe, // mov word [76h], 0BEEFh
                                                0xfa, 0xf4});
    m.cpu.setInterruptLine(true);
    CHECK(m.run() == RunEnd::kHalted && m.cpu.halted());
    CHECK(acknowledged == 1 && external && !m.cpu.takingExternal());
    CHECK(m.data(0x70) == 1 && m.data(0x74) == 1 && m.data(0x76) == 0);
    CHECK(m.run() == RunEnd::kHalted && m.data(0x70) == 1); // nothing to wake it
    m.cpu.setInterruptLine(true);
    CHECK(m.run() == RunEnd::kHalted);
    CHECK(acknowledged == 2 && m.data(0x70) == 2 && m.data(0x76) == 0xbeef);
    // With IF clear, HLT stays halted though the line is up.
    m.cpu.setInterruptLine(true);
    CHECK(m.run() == RunEnd::kHalted && acknowledged == 2);
    // A run of so many instructions ends after them.
    Machine n;
    n.start({0xeb, 0xfe}); // jmp $
    CHECK(n.run(50) == RunEnd::kSlice && n.cpu.executed() == 50);
    // run() with nothing to wake HLT ends with an error.
    Machine h;
    h.start({0xf4});
    CHECK(h.cpu.run().message.find("HLT") != std::string::npos);
}

// INS and OUTS, repeated, between ports and memory.
void testPorts() {
    Machine m;
    uint8_t next = 0;
    std::vector<uint32_t> written;
    m.cpu.portIn = [&](Cpu16 &, uint16_t port, int size) {
        CHECK(port == 0x3c9 && size == 1);
        return uint32_t(next++);
    };
    m.cpu.portOut = [&](Cpu16 &, uint16_t port, uint32_t value, int size) {
        CHECK(port == 0x3c9 && size == 1);
        written.push_back(value);
    };
    m.start(kDataSegment +
            std::vector<uint8_t>{0x8e, 0xc0, 0xfc,                               // mov es, ax; cld
                                 0xba, 0xc9, 0x03,                               // mov dx, 3C9h
                                 0xbf, 0x80, 0x00, 0xb9, 0x04, 0x00, 0xf3, 0x6c, // mov di, 80h; mov cx, 4; rep insb
                                 0xbe, 0x81, 0x00, 0xb9, 0x02, 0x00, 0xf3, 0x6e, // mov si, 81h; mov cx, 2; rep outsb
                                 0xf4});
    CHECK(m.run() == RunEnd::kHalted);
    CHECK(m.data(0x80) == 0x0100 && m.data(0x82) == 0x0302 && m.cpu.get16(Cpu16::DI) == 0x84);
    CHECK(written == std::vector<uint32_t>({1, 2}));
}

// What a program asks to tell a 386 in real mode: IOPL's bits may be set
// (a 286's stay clear), and SMSW without PE.
void testIdentity() {
    Machine m;
    m.start(kDataSegment + std::vector<uint8_t>{0x9c, 0x58, 0x0d, 0x00, 0x30, 0x50,
                                                0x9d, // pushf; pop ax; or ax, 3000h; push ax; popf
                                                0x9c, 0x58, 0xa3, 0x90, 0x00,       // pushf; pop ax; mov [90h], ax
                                                0x0f, 0x01, 0xe0, 0xa3, 0x92, 0x00, // smsw ax; mov [92h], ax
                                                0xf4});
    CHECK(m.run() == RunEnd::kHalted);
    CHECK((m.data(0x90) & 0x3000) == 0x3000 && m.data(0x92) == 0x32);
}

// A native ends run(instructions) when it yields.
void testYield() {
    Machine m;
    const x86::FarPointer wait = m.cpu.addNative("wait", [](Cpu16 &c) {
        c.yield();
        return uint16_t(0);
    });
    m.start({0x9a, uint8_t(wait), uint8_t(wait >> 8), uint8_t(wait >> 16), uint8_t(wait >> 24), 0xf4});
    CHECK(m.run() == RunEnd::kYield && m.cpu.ip == 0x105 && m.cpu.segment(Cpu16::CS) == kCode);
    CHECK(m.run() == RunEnd::kHalted);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.real_mode",
                                        {
                                            {"segments", [](const std::filesystem::path &) { testSegments(); }},
                                            {"interrupts", [](const std::filesystem::path &) { testInterrupts(); }},
                                            {"exceptions", [](const std::filesystem::path &) { testExceptions(); }},
                                            {"external", [](const std::filesystem::path &) { testExternal(); }},
                                            {"ports", [](const std::filesystem::path &) { testPorts(); }},
                                            {"identity", [](const std::filesystem::path &) { testIdentity(); }},
                                            {"yield", [](const std::filesystem::path &) { testYield(); }},
                                        });
