// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DPMI and the BIOS for a 32-bit DOS program (src/emulation/dos/): x86
// code on the processor, on the PC's board, calling interrupt 31h, DOS
// and the BIOS, taking the hardware's interrupts and its own exceptions;
// and the processor's far calls, jumps and returns they need.
//
//   reluva-tests common.unit.dpmi

#include "emulation/dos/bios.h"
#include "emulation/dos/dpmi.h"
#include "emulation/dos/files.h"
#include "emulation/dos/interrupt21.h"
#include "emulation/pc/board.h"
#include "emulation/x86/cpu.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;
using Cpu = x86::Cpu;
using dos::Dpmi;
using pc::kClockRate;

constexpr uint32_t kCode = 0x200000;
constexpr uint32_t kHandler = 0x201000;
constexpr uint32_t kSecond = 0x202000;
constexpr uint32_t kData = 0x210000;
constexpr uint32_t kStack = 0x300000;
constexpr uint64_t kInstructionsPerSecond = 10000000;

enum class Path { kStepped, kLooped, kJitted };
const Path kPaths[] = {Path::kStepped, Path::kLooped, Path::kJitted};

// A 32-bit program, assembled here: just what the tests use.
struct Asm {
    std::vector<uint8_t> code;
    Asm &bytes(std::initializer_list<uint8_t> b) {
        code.insert(code.end(), b);
        return *this;
    }
    Asm &imm32(uint32_t v) {
        for (int i = 0; i < 4; ++i)
            code.push_back(uint8_t(v >> (8 * i)));
        return *this;
    }
    Asm &imm16(uint16_t v) { return bytes({uint8_t(v), uint8_t(v >> 8)}); }
    Asm &mov(Cpu::Reg r, uint32_t v) { return bytes({uint8_t(0xb8 + r)}).imm32(v); }
    Asm &intn(uint8_t n) { return bytes({0xcd, n}); }
    Asm &store(uint32_t at) { return bytes({0xa3}).imm32(at); }       // mov [at], eax
    Asm &loadEax(uint32_t at) { return bytes({0xa1}).imm32(at); }     // mov eax, [at]
    Asm &count(uint32_t at) { return bytes({0xff, 0x05}).imm32(at); } // inc dword [at]
    Asm &storeSs(uint32_t at) { return bytes({0x8c, 0x15}).imm32(at); }
    Asm &storeEsp(uint32_t at) { return bytes({0x89, 0x25}).imm32(at); }
    Asm &storeCarry(uint32_t at) { return bytes({0x0f, 0x92, 0xc0, 0xa2}).imm32(at); } // setc al; mov [at], al
    Asm &jmpFar(uint32_t pointer) { return bytes({0xff, 0x2d}).imm32(pointer); }       // jmp fword [pointer]
    Asm &exit(uint8_t code) { return mov(Cpu::EAX, 0x4c00u | code).intn(0x21); }
};

struct Machine {
    Cpu cpu{16u << 20};
    pc::Board board;
    dos::Files files;
    dos::Interrupt21 dos{files};
    dos::Bios bios;
    Dpmi dpmi{dos, bios, Dpmi::Settings{}};
    std::vector<uint8_t> modes;
    std::string text;

    explicit Machine(Path path = Path::kLooped)
        : board(pc::Board::Settings{kInstructionsPerSecond, {1996, 3, 4, 13, 45, 58}, 16 * 1024}),
          bios(dos::Bios::Settings{16 * 1024, {1996, 3, 4, 13, 45, 58}}) {
        cpu.cacheOn = path != Path::kStepped;
        cpu.jitOn = path == Path::kJitted;
        board.attach(cpu, dpmi.hooks({}));
        bios.attach(&board.bus);
        dpmi.start(cpu);
        cpu.onFault = [this](Cpu &c, const Cpu::Fault &f) { return dpmi.exception(c, f); };
        cpu.setStack(kStack);
        bios.onSetMode = [this](uint8_t mode) { modes.push_back(mode); };
        bios.output = [this](std::string_view t) { text += t; };
    }
    void place(uint32_t at, const Asm &a) {
        std::copy(a.code.begin(), a.code.end(), cpu.memory().begin() + at);
        cpu.noteWrite(at, uint32_t(a.code.size()));
    }
    void put(uint32_t at, std::string_view bytes) { std::memcpy(cpu.memory().data() + at, bytes.data(), bytes.size()); }
    uint32_t word(uint32_t at) {
        uint32_t v = 0;
        std::memcpy(&v, cpu.memory().data() + at, 4);
        return v;
    }
    void setWord(uint32_t at, uint32_t v) { std::memcpy(cpu.memory().data() + at, &v, 4); }
    uint16_t half(uint32_t at) { return uint16_t(word(at)); }
    // Runs the program at kCode until it ends, at most `seconds` of the machine's time.
    bool run(const Asm &program, double seconds = 1, bool interrupts = true) {
        place(kCode, program);
        cpu.eip = kCode;
        cpu.eflags = interrupts ? cpu.eflags | Cpu::IF : cpu.eflags & ~Cpu::IF;
        Cpu::RunEnd end = Cpu::RunEnd::kSlice;
        const Error e = board.run(uint64_t(seconds * double(kClockRate)), end);
        if (e)
            std::fprintf(stderr, "dpmi: %s\n", e.message.c_str());
        return !e && dos.exitCode();
    }
    // Interrupt 31h (or another) by its registers, as INT does.
    bool call(uint32_t eax, uint32_t ebx = 0, uint32_t ecx = 0, uint32_t edx = 0, uint8_t vector = 0x31) {
        cpu.reg[Cpu::EAX] = eax;
        cpu.reg[Cpu::EBX] = ebx;
        cpu.reg[Cpu::ECX] = ecx;
        cpu.reg[Cpu::EDX] = edx;
        cpu.eflags &= ~Cpu::CF;
        CHECK(dpmi.interrupt(cpu, vector));
        return !(cpu.eflags & Cpu::CF);
    }
    uint16_t ax() const { return uint16_t(cpu.reg[Cpu::EAX]); }
    uint16_t reg16(int r) const { return uint16_t(cpu.reg[r]); }
};

// Far calls, jumps and returns to the host's own code selector and back.
void testFarTransfers() {
    for (const Path path : kPaths) {
        Machine m(path);
        // At kSecond: inc [kData]; retf 4 (a word of arguments, and one more).
        m.place(kSecond, Asm().count(kData).bytes({0xca, 0x04, 0x00}));
        // At kHandler: inc [kData + 4]; jmp far kCode's label (below)
        const uint32_t back = kCode + 0x40;
        m.place(kHandler, Asm().count(kData + 4).bytes({0xea}).imm32(back).imm16(Dpmi::kCode));
        m.setWord(kData + 0x10, kSecond);
        m.setWord(kData + 0x14, Dpmi::kCode);
        Asm p;
        p.bytes({0x6a, 0x07});                             // push 7
        p.bytes({0x9a}).imm32(kSecond).imm16(Dpmi::kCode); // call far
        p.bytes({0x6a, 0x07});                             // push 7
        p.bytes({0xff, 0x1d}).imm32(kData + 0x10);         // call fword [kData + 10h]
        p.storeEsp(kData + 8);
        p.bytes({0xea}).imm32(kHandler).imm16(Dpmi::kCode); // jmp far
        while (p.code.size() < 0x40)
            p.bytes({0x90});
        p.exit(0);
        CHECK(m.run(p));
        CHECK(m.word(kData) == 2 && m.word(kData + 4) == 1 && m.word(kData + 8) == kStack);
        // A selector that names nothing faults, at the instruction.
        Machine bad(path);
        CHECK(!bad.run(Asm().bytes({0x9a}).imm32(kSecond).imm16(0x0107).exit(0)));
    }
    // Off, they're as they were: not implemented.
    Cpu off(1u << 20);
    std::copy_n(std::initializer_list<uint8_t>{0xcb}.begin(), 1, off.memory().begin() + 0x2000);
    off.eip = 0x2000;
    off.setStack(0x80000);
    Cpu::RunEnd end = Cpu::RunEnd::kSlice;
    const Error e = off.run(10, end);
    CHECK(e && e.message.find("cb not implemented") != std::string::npos);
}

void testDescriptors() {
    Machine m;
    CHECK(m.call(0x0000, 0, 3));
    const uint16_t first = m.ax();
    CHECK(first == 0x87); // index 16, after the 16 kept for 000Dh
    CHECK(m.call(0x0003) && m.ax() == 8);
    CHECK(m.call(0x0007, first, 0x0021, 0x0000)); // base 210000h
    CHECK(m.call(0x0008, first, 0, 0xffff));
    CHECK(m.call(0x0006, first) && m.reg16(Cpu::ECX) == 0x21 && m.reg16(Cpu::EDX) == 0);
    CHECK(!m.call(0x0008, first, 0x10, 0x0000) && m.ax() == 0x8021); // past 1 MB, not in pages
    CHECK(m.call(0x0009, first, 0x40f2));                            // a 32-bit data segment
    CHECK(!m.call(0x0009, first, 0x40d2) && m.ax() == 0x8021);       // DPL 2
    // 000Bh and 000Ch: the descriptor's own bytes, round trip.
    m.cpu.setSegment(Cpu::kEs, Dpmi::kData, 0);
    m.cpu.reg[Cpu::EDI] = kData + 0x100;
    CHECK(m.call(0x000b, first));
    CHECK(m.word(kData + 0x100) == 0x0000ffff && m.word(kData + 0x104) == 0x0040f221);
    m.setWord(kData + 0x104, 0x12c0f234); // base 12340000h, 4 GB in pages
    m.cpu.reg[Cpu::EDI] = kData + 0x100;
    CHECK(m.call(0x000c, first + 8));
    CHECK(m.dpmi.descriptor(first + 8)->base == 0x12340000 && m.dpmi.descriptor(first + 8)->limit == 0xfffffff);
    CHECK(m.call(0x000a, first) && m.dpmi.descriptor(m.ax())->base == 0x210000);
    CHECK(m.call(0x0002, 0xb800));
    const uint16_t text = m.ax();
    CHECK(m.dpmi.descriptor(text)->base == 0xb8000 && m.call(0x0002, 0xb800) && m.ax() == text);
    CHECK(m.call(0x000d, 0x3c) && !m.call(0x000d, 0x3c) && m.ax() == 0x8011);
    CHECK(!m.call(0x000d, Dpmi::kCode)); // the host's own
    CHECK(m.call(0x0001, first + 16) && !m.call(0x0006, first + 16) && m.ax() == 0x8022);
    CHECK(!m.call(0x0001, Dpmi::kData));

    // A program loading one: ES's base is the descriptor's, and moves with 0007h.
    m.setWord(0x210000 + 0x40, 0x11223344);
    m.setWord(0x220000 + 0x40, 0x55667788);
    Asm p;
    p.mov(Cpu::EAX, first).bytes({0x8e, 0xc0});             // mov es, ax
    p.bytes({0x26, 0xa1}).imm32(0x40).store(kData + 0x200); // mov eax, es:[40h]
    p.mov(Cpu::EAX, 0x0007).mov(Cpu::EBX, first).mov(Cpu::ECX, 0x22).mov(Cpu::EDX, 0).intn(0x31);
    p.bytes({0x26, 0xa1}).imm32(0x40).store(kData + 0x204);
    p.exit(0);
    CHECK(m.run(p));
    CHECK(m.word(kData + 0x200) == 0x11223344 && m.word(kData + 0x204) == 0x55667788);
}

void testMemory() {
    Machine m;
    // DOS memory: blocks below 640K, each with its selector.
    CHECK(m.call(0x0100, 0x100));
    const uint16_t segment = m.ax();
    const uint16_t selector = m.reg16(Cpu::EDX);
    CHECK(segment == 0x1000 && m.dpmi.descriptor(selector)->base == 0x10000 &&
          m.dpmi.descriptor(selector)->limit == 0xfff);
    CHECK(m.call(0x0100, 0x10));
    const uint16_t second = m.reg16(Cpu::EDX);
    CHECK(m.ax() == 0x1100);
    CHECK(!m.call(0x0102, 0x200, 0, selector) && m.ax() == 0x0008 && m.reg16(Cpu::EBX) == 0x100);
    CHECK(m.call(0x0102, 0x80, 0, selector) && m.dpmi.descriptor(selector)->limit == 0x7ff);
    CHECK(!m.call(0x0100, 0xffff) && m.ax() == 0x0008 && m.reg16(Cpu::EBX) == 0xa000 - 0x1110);
    CHECK(m.call(0x0101, 0, 0, second) && !m.call(0x0101, 0, 0, second) && m.ax() == 0x0009);

    // Linear memory: page aligned from 1 MB and 64K, moved when it grows past the next.
    CHECK(m.call(0x0501, 0x0001, 0x0000));
    const uint32_t a = uint32_t(m.reg16(Cpu::EBX)) << 16 | m.reg16(Cpu::ECX);
    CHECK(a == 0x110000 && (uint32_t(m.reg16(Cpu::ESI)) << 16 | m.reg16(Cpu::EDI)) == a);
    CHECK(m.call(0x0501, 0, 100));
    const uint32_t b = uint32_t(m.reg16(Cpu::EBX)) << 16 | m.reg16(Cpu::ECX);
    CHECK(b == 0x120000);
    m.setWord(a, 0xfeedf00d);
    m.cpu.reg[Cpu::ESI] = a >> 16;
    m.cpu.reg[Cpu::EDI] = a & 0xffff;
    CHECK(m.call(0x0503, 0x0002, 0x0000));
    const uint32_t moved = uint32_t(m.reg16(Cpu::EBX)) << 16 | m.reg16(Cpu::ECX);
    CHECK(moved == 0x121000 && m.word(moved) == 0xfeedf00d);
    m.cpu.reg[Cpu::ESI] = a >> 16;
    m.cpu.reg[Cpu::EDI] = a & 0xffff;
    CHECK(!m.call(0x0502) && m.ax() == 0x8023);            // its handle went with it
    CHECK(!m.call(0x0501, 0x0100, 0) && m.ax() == 0x8013); // 16 MB: more than there is
    CHECK(!m.call(0x0501, 0, 0) && m.ax() == 0x8021);
    m.cpu.setSegment(Cpu::kEs, Dpmi::kData, 0);
    m.cpu.reg[Cpu::EDI] = kData;
    CHECK(m.call(0x0500));
    const uint32_t total = ((16u << 20) - 0x110000) / 0x1000;
    // In use: the second block's page and the moved one's 32.
    CHECK(m.word(kData + 0x0c) == total && m.word(kData + 0x14) == total - 33 && m.word(kData + 0x10) == 0xffffffffu &&
          m.word(kData) == (16u << 20) - 0x141000);
    CHECK(m.call(0x0600) && m.call(0x0604) && m.reg16(Cpu::ECX) == 0x1000 && m.reg16(Cpu::EBX) == 0);
    CHECK(m.call(0x0800, 0x000a, 0x0000) && m.reg16(Cpu::EBX) == 0x000a && m.reg16(Cpu::ECX) == 0);
    CHECK(!m.call(0x0800, 0xe000, 0x0000));
}

// Interrupt vectors: the program's handler through its gate, set by 0205h
// or DOS's 25h; and chaining to the host's, which DOS's 30h then answers.
void testVectors() {
    for (const Path path : kPaths) {
        Machine m(path);
        CHECK(m.call(0x0204, 0x21) && m.reg16(Cpu::ECX) == Dpmi::kCode);
        const uint32_t old = m.cpu.reg[Cpu::EDX];
        m.setWord(kData + 0x10, old);
        m.setWord(kData + 0x14, Dpmi::kCode);
        // The handler: count, then on to DOS's own.
        m.place(kHandler, Asm().count(kData).jmpFar(kData + 0x10));
        Asm p;
        p.mov(Cpu::EAX, 0x0205).mov(Cpu::EBX, 0x21).mov(Cpu::ECX, Dpmi::kCode).mov(Cpu::EDX, kHandler).intn(0x31);
        p.mov(Cpu::EAX, 0x3000).intn(0x21).store(kData + 4); // DOS's version, through the handler
        p.mov(Cpu::EAX, 0x3d00).mov(Cpu::EDX, kData + 0x40).intn(0x21).storeCarry(kData + 8); // CF back too
        p.mov(Cpu::EAX, 0x3560).intn(0x21).bytes({0x89, 0x1d}).imm32(kData + 12);             // mov [..], ebx
        // DOS's 25h is 0205h: vector 60h to kSecond, which counts and IRETDs.
        m.place(kSecond, Asm().count(kData + 0x20).bytes({0xcf}));
        p.mov(Cpu::EAX, 0x2560).mov(Cpu::EDX, kSecond).intn(0x21).intn(0x60).intn(0x60);
        p.exit(3);
        m.put(kData + 0x40, std::string_view("NONE.DAT\0", 9));
        CHECK(m.run(p));
        CHECK(m.dos.exitCode() == 3);
        CHECK(m.word(kData) == 5); // 30h, 3Dh, 35h, 25h and the end
        CHECK(uint16_t(m.word(kData + 4)) == 0x0005);
        CHECK((m.word(kData + 8) & 0xff) == 1);
        CHECK(m.word(kData + 12) == 0x0f0000 + 0x60 * 8); // 60h's default, the host's
        CHECK(m.word(kData + 0x20) == 2);
        CHECK(m.call(0x0204, 0x60) && m.cpu.reg[Cpu::EDX] == kSecond);
    }
    Machine m;
    CHECK(m.call(0x0201, 0x1c, 0x1234, 0x5678) && m.call(0x0200, 0x1c));
    CHECK(m.reg16(Cpu::ECX) == 0x1234 && m.reg16(Cpu::EDX) == 0x5678);
    CHECK(!m.call(0x0205, 0x30, 0x0107, 0x1000) && m.ax() == 0x8022);
}

// The timer: the BIOS's handler counts the day's ticks; a program's for
// 1Ch (the user's tick) and for IRQ 0 itself run on the host's stack.
void testTimer() {
    for (const Path path : {Path::kLooped, Path::kJitted}) {
        Machine m(path);
        const uint32_t ticks = m.word(0x46c);
        CHECK(ticks == uint32_t((13 * 3600 + 45 * 60 + 58) * uint64_t(0x1800b0) / 86400));
        // An idle loop for a second: sti; hlt; dec dword [kData + 20h]; jnz
        m.setWord(kData + 0x20, 18);
        Asm idle;
        idle.bytes({0xfb, 0xf4, 0xff, 0x0d}).imm32(kData + 0x20).bytes({0x75, 0xf6});
        CHECK(m.run(Asm(idle).exit(0), 2));
        CHECK(m.word(0x46c) == ticks + 18);

        // 1Ch: count, and see the stack.
        Machine u(path);
        u.place(kHandler, Asm().count(kData).storeSs(kData + 4).storeEsp(kData + 8).bytes({0xcf}));
        u.setWord(kData + 0x20, 18);
        Asm p;
        p.mov(Cpu::EAX, 0x0205).mov(Cpu::EBX, 0x1c).mov(Cpu::ECX, Dpmi::kCode).mov(Cpu::EDX, kHandler).intn(0x31);
        p.code.insert(p.code.end(), idle.code.begin(), idle.code.end());
        p.storeEsp(kData + 12);
        p.exit(0);
        CHECK(u.run(p, 2));
        CHECK(u.word(kData) == 18 && u.word(0x46c) == ticks + 18);
        CHECK(uint16_t(u.word(kData + 4)) == Dpmi::kHostStack);
        // Below the host's frame (3 doublewords), the stub's, and the INT's.
        CHECK(u.word(kData + 8) == 0xf0000 - 12 - 12);
        CHECK(u.word(kData + 12) == kStack);

        // IRQ 0 itself, its handler chaining to the BIOS's.
        Machine h(path);
        CHECK(h.call(0x0204, 0x08));
        h.setWord(kData + 0x10, h.cpu.reg[Cpu::EDX]);
        h.setWord(kData + 0x14, Dpmi::kCode);
        h.place(kHandler, Asm().count(kData).jmpFar(kData + 0x10));
        h.setWord(kData + 0x20, 18);
        Asm q;
        q.mov(Cpu::EAX, 0x0205).mov(Cpu::EBX, 0x08).mov(Cpu::ECX, Dpmi::kCode).mov(Cpu::EDX, kHandler).intn(0x31);
        q.code.insert(q.code.end(), idle.code.begin(), idle.code.end());
        q.exit(0);
        CHECK(h.run(q, 2));
        CHECK(h.word(kData) == 18 && h.word(0x46c) == ticks + 18); // the EOI sent: every one came
    }
}

// A handler that pushes on the host's stack, moves to its own and lets
// interrupts in, as a sound library's does: the next interrupt's frame
// goes below what it pushed, not over it.
void testNestedInterrupts() {
    for (const Path path : {Path::kLooped, Path::kJitted}) {
        Machine m(path);
        const uint32_t flag = kData + 0x30;
        const uint32_t nested = kData + 0x34;
        const uint32_t saved = kData + 0x38; // ESP, then SS
        const uint32_t own = kData + 0x40;   // the handler's stack: offset, then selector
        m.setWord(own, kStack - 0x10000);
        m.setWord(own + 4, m.cpu.sreg[Cpu::kSs]);
        Asm h;
        h.bytes({0x80, 0x3d}).imm32(flag).bytes({0x00, 0x75, 0x49}); // cmp byte [flag], 0; jnz inner
        h.bytes({0x68}).imm32(0x12345678);                           // push 12345678h
        h.bytes({0xc6, 0x05}).imm32(flag).bytes({0x01});
        h.storeEsp(saved).storeSs(saved + 4);
        h.bytes({0x0f, 0xb2, 0x25}).imm32(own);                        // lss esp, [own]
        h.bytes({0xb0, 0x20, 0xe6, 0x20, 0xfb});                       // EOI; sti
        h.bytes({0x83, 0x3d}).imm32(nested).bytes({0x00, 0x74, 0xf7}); // until one came in
        h.bytes({0xfa, 0x0f, 0xb2, 0x25}).imm32(saved);                // cli; lss esp, [saved]
        h.bytes({0x58}).store(kData + 0x58);                           // pop eax: the marker
        h.bytes({0xc6, 0x05}).imm32(flag).bytes({0x00});
        h.count(kData).bytes({0xcf});
        CHECK(h.code.size() == 82);
        // inner: push eax; ...; pop eax; iretd
        h.bytes({0x50}).count(nested).storeEsp(kData + 0x50).bytes({0xb0, 0x20, 0xe6, 0x20, 0x58, 0xcf});
        m.place(kHandler, h);
        Asm p;
        p.mov(Cpu::EAX, 0x0205).mov(Cpu::EBX, 0x08).mov(Cpu::ECX, Dpmi::kCode).mov(Cpu::EDX, kHandler).intn(0x31);
        p.bytes({0xfb, 0xf4, 0x83, 0x3d}).imm32(kData).bytes({0x01, 0x72, 0xf5}); // until the first is done
        p.exit(0);
        CHECK(m.run(p, 2));
        CHECK(m.word(kData) == 1 && m.word(nested) == 1);
        CHECK(m.word(kData + 0x58) == 0x12345678);
        // Below the first's frame (3 doublewords) and the room left under it,
        // by its own frame and its push.
        CHECK(m.word(kData + 0x50) == 0xf0000 - 12 - 0x1000 - 12 - 4);
    }
}

// The program's exceptions: to its handler on the host's stack, which
// may move EIP on and RETF; with none, or given back, the program ends.
void testExceptions() {
    for (const Path path : kPaths) {
        Machine m(path);
        // The handler: save the error code and SS, skip the 2-byte DIV, RETF.
        Asm handler;
        handler.bytes({0x8b, 0x44, 0x24, 0x08}).store(kData + 4); // mov eax, [esp+8]
        handler.storeSs(kData + 8);
        handler.bytes({0x8b, 0x44, 0x24, 0x18}).store(kData + 12); // mov eax, [esp+18h]: ESP
        handler.bytes({0x83, 0x44, 0x24, 0x0c, 0x02});             // add dword [esp+0Ch], 2
        handler.bytes({0xcb});
        m.place(kHandler, handler);
        Asm p;
        p.mov(Cpu::EAX, 0x0203).mov(Cpu::EBX, 0).mov(Cpu::ECX, Dpmi::kCode).mov(Cpu::EDX, kHandler).intn(0x31);
        p.mov(Cpu::EAX, 7).bytes({0x31, 0xd2, 0x31, 0xc9, 0xf7, 0xf1}); // xor edx, edx; xor ecx, ecx; div ecx
        p.count(kData).storeEsp(kData + 16);
        p.exit(0);
        CHECK(m.run(p));
        CHECK(m.word(kData) == 1 && (m.word(kData + 4) & 0xffffff) == 0);
        CHECK(uint16_t(m.word(kData + 8)) == Dpmi::kHostStack);
        CHECK(m.word(kData + 12) == kStack && m.word(kData + 16) == kStack);

        // A page that isn't there: 0Eh, its error code saying a write.
        Machine w(path);
        w.place(kHandler, Asm()
                              .bytes({0x8b, 0x44, 0x24, 0x08})
                              .store(kData + 4)
                              .bytes({0x83, 0x44, 0x24, 0x0c, 0x05, 0xcb})); // past the 5-byte store
        Asm q;
        q.mov(Cpu::EAX, 0x0203).mov(Cpu::EBX, 14).mov(Cpu::ECX, Dpmi::kCode).mov(Cpu::EDX, kHandler).intn(0x31);
        q.bytes({0xa3}).imm32(0x7f000000); // mov [7F000000h], eax
        q.count(kData).exit(0);
        CHECK(w.run(q));
        CHECK(w.word(kData) == 1);
        CHECK((w.word(kData + 4) & 0xffffff) == 6);

        // None set: the run ends, the fault its error.
        Machine n(path);
        CHECK(!n.run(Asm().mov(Cpu::EAX, 1).bytes({0x31, 0xd2, 0x31, 0xc9, 0xf7, 0xf1}).exit(0)));
        // Given back to the host's default: the program ends with it.
        Machine g(path);
        CHECK(g.call(0x0202, 6));
        g.setWord(kData + 0x10, g.cpu.reg[Cpu::EDX]);
        g.setWord(kData + 0x14, g.reg16(Cpu::ECX));
        g.place(kHandler, Asm().count(kData).jmpFar(kData + 0x10));
        Asm r;
        r.mov(Cpu::EAX, 0x0203).mov(Cpu::EBX, 6).mov(Cpu::ECX, Dpmi::kCode).mov(Cpu::EDX, kHandler).intn(0x31);
        r.bytes({0x0f, 0x0b}); // UD2
        r.exit(0);
        CHECK(!g.run(r) && g.dpmi.terminatedBy() == 6 && g.word(kData) == 1);
    }
}

// 0300h: DOS and the BIOS called as in real mode, through DOS memory.
void testRealModeInterrupts() {
    const stdfs::path root = stdfs::temp_directory_path() / "reluva-dpmi";
    stdfs::create_directories(root);
    std::ofstream(root / "GAME.DAT", std::ios::binary) << "real mode's data";
    Machine m;
    m.files.mapPath = [root](const std::string &path, bool) -> std::optional<stdfs::path> {
        return root / path.substr(path.rfind('\\') + 1);
    };
    CHECK(m.call(0x0100, 0x20));
    const uint16_t segment = m.ax();
    const uint32_t buffer = uint32_t(segment) << 4;
    m.put(buffer, std::string_view("GAME.DAT\0", 9));
    m.cpu.setSegment(Cpu::kEs, Dpmi::kData, 0);
    const uint32_t s = kData; // the structure
    const auto realCall = [&](uint8_t vector, uint32_t eax, uint32_t ebx, uint32_t ecx, uint32_t edx) {
        std::memset(m.cpu.memory().data() + s, 0, 0x32);
        m.setWord(s + 0x10, ebx);
        m.setWord(s + 0x14, edx);
        m.setWord(s + 0x18, ecx);
        m.setWord(s + 0x1c, eax);
        m.setWord(s + 0x24, segment); // DS
        m.cpu.reg[Cpu::EDI] = s;
        m.cpu.reg[Cpu::EBP] = 0x1234;
        CHECK(m.call(0x0300, vector) && m.cpu.reg[Cpu::EBP] == 0x1234 && m.cpu.reg[Cpu::EDI] == s);
        return !(m.half(s + 0x20) & Cpu::CF);
    };
    CHECK(realCall(0x21, 0x3000, 0, 0, 0) && m.half(s + 0x1c) == 0x0005);
    // The upper halves aren't real mode's: DX's 16 bits are the offset.
    CHECK(realCall(0x21, 0x3d00, 0, 0, 0xabcd0000));
    const uint16_t handle = m.half(s + 0x1c);
    CHECK(realCall(0x21, 0x3f00, handle, 0x10000 | 100, 0x0100) && m.half(s + 0x1c) == 16);
    CHECK(std::string(reinterpret_cast<char *>(m.cpu.memory().data()) + buffer + 0x100, 16) == "real mode's data");
    CHECK(realCall(0x21, 0x3e00, handle, 0, 0));
    CHECK(!realCall(0x21, 0x3d00, 0, 0, 0x0001) && m.half(s + 0x1c) == dos::kFileNotFound); // "AME.DAT"
    CHECK(realCall(0x1a, 0x0200, 0, 0, 0) && m.half(s + 0x18) == 0x1345 && m.half(s + 0x14) == 0x5800);
    CHECK(realCall(0x1a, 0x0400, 0, 0, 0) && m.half(s + 0x18) == 0x1996 && m.half(s + 0x14) == 0x0304);
    CHECK(realCall(0x16, 0x0000, 0, 0, 0) && m.half(s + 0x1c) == 0); // no key, and no wait
    CHECK(m.cpu.sreg[Cpu::kDs] == Dpmi::kData && m.cpu.segmentBase(Cpu::kDs) == 0);
}

// The BIOS: its data area, video, the keyboard's keys through IRQ 1, the
// CMOS clock, and the rest a program asks.
void testBios() {
    Machine m;
    CHECK(m.half(0x413) == 640 && m.half(0x410) == 0x23 && m.cpu.memory()[0x449] == 3);
    CHECK(m.call(0x1100, 0, 0, 0, 0x11) && m.ax() == 0x23);
    CHECK(m.call(0x1200, 0, 0, 0, 0x12) && m.ax() == 640);
    CHECK(m.call(0x8800, 0, 0, 0, 0x15) && m.ax() == 15 * 1024);
    CHECK(!m.call(0xe801, 0, 0, 0, 0x15) && (m.ax() >> 8) == 0x86);
    CHECK(m.call(0x0000, 0, 0, 0, 0x33) && m.ax() == 0); // no mouse driver

    // Video: a mode, the cursor, text through the teletype, and scrolling.
    CHECK(m.call(0x0013, 0, 0, 0, 0x10) && m.modes.size() == 1 && m.modes[0] == 0x13);
    CHECK(m.call(0x0f00, 0, 0, 0, 0x10) && m.ax() == 0x2813);
    CHECK(m.call(0x0003, 0, 0, 0, 0x10) && m.half(0x44a) == 80);
    m.put(0xb8000, std::string(4000, '\0'));
    for (const char c : std::string_view("hi\r\nthere"))
        CHECK(m.call(0x0e00 | uint8_t(c), 0, 0, 0, 0x10));
    CHECK(m.text == "hi\r\nthere" && m.cpu.memory()[0xb8000] == 'h' && m.cpu.memory()[0xb8000 + 160] == 't');
    CHECK(m.call(0x0300, 0, 0, 0, 0x10) && m.reg16(Cpu::EDX) == 0x0105);
    CHECK(m.call(0x0601, 0x0700, 0x0000, 0x184f, 0x10)); // up a line
    CHECK(m.cpu.memory()[0xb8000] == 't' && m.cpu.memory()[0xb8000 + 160] == 0);
    CHECK(m.cpu.memory()[0xb8000 + 24 * 160] == ' ' && m.cpu.memory()[0xb8000 + 24 * 160 + 1] == 7);
    CHECK(m.call(0x0200, 0, 0, 0x0a14, 0x10) && m.half(0x450) == 0x0a14);
    CHECK(m.call(0x1a00, 0, 0, 0, 0x10) && (m.ax() & 0xff) == 0x1a && m.reg16(Cpu::EBX) == 8);
    m.cpu.reg[Cpu::EAX] = 0x4f00; // no VESA BIOS: AL isn't 4Fh
    CHECK(m.dpmi.interrupt(m.cpu, 0x10) && (m.ax() & 0xff) != 0x4f);

    // The DAC, by its ports: a device of the test's at 3C7h-3C9h.
    struct Dac : pc::PortDevice {
        std::vector<uint8_t> written;
        uint8_t in(uint16_t) override { return 0x2a; }
        void out(uint16_t port, uint8_t value) override {
            written.push_back(uint8_t(port));
            written.push_back(value);
        }
    } dac;
    m.board.bus.map(0x3c7, 3, &dac);
    CHECK(m.call(0x1010, 5, 0x2030, 0x1000, 0x10));
    const std::vector<uint8_t> colour = {0xc8, 5, 0xc9, 0x10, 0xc9, 0x20, 0xc9, 0x30};
    CHECK(dac.written == colour);
    CHECK(m.call(0x1015, 9, 0, 0, 0x10) && m.reg16(Cpu::ECX) == 0x2a2a && (m.reg16(Cpu::EDX) >> 8) == 0x2a);

    // The CMOS clock, in BCD.
    CHECK(m.call(0x0200, 0, 0, 0, 0x1a) && m.reg16(Cpu::ECX) == 0x1345 && (m.reg16(Cpu::EDX) >> 8) == 0x58);
    CHECK(m.call(0x0000, 0, 0, 0, 0x1a));
    CHECK((uint32_t(m.reg16(Cpu::ECX)) << 16 | m.reg16(Cpu::EDX)) == m.word(0x46c));

    // Keys, by IRQ 1 from the keyboard, read by a program waiting at 16h.
    Machine k;
    const uint8_t keys[] = {0x2a, 0x1e, 0x9e, 0xaa, 0x1e, 0x9e, 0xe0, 0x48, 0xe0, 0xc8, 0x1c, 0x9c};
    k.board.keyboard.fromKeyboard(keys);
    Asm p;
    for (uint32_t i = 0; i < 4; ++i)
        p.mov(Cpu::EAX, 0x1000).intn(0x16).store(kData + i * 4);
    p.mov(Cpu::EAX, 0x0100).intn(0x16).bytes({0x0f, 0x94, 0xc0, 0xa2}).imm32(kData + 16); // setz al
    p.exit(0);
    CHECK(k.run(p));
    CHECK(uint16_t(k.word(kData)) == 0x1e41);      // Shift+A
    CHECK(uint16_t(k.word(kData + 4)) == 0x1e61);  // a
    CHECK(uint16_t(k.word(kData + 8)) == 0x48e0);  // the gray up arrow, for 10h
    CHECK(uint16_t(k.word(kData + 12)) == 0x1c0d); // Enter
    CHECK((k.word(kData + 16) & 0xff) == 1);       // nothing left
    CHECK(k.cpu.memory()[0x417] == 0);
}

void testHost() {
    Machine m;
    CHECK(m.call(0x0400) && m.ax() == 0x005a && m.reg16(Cpu::EBX) == 1);
    CHECK((m.cpu.reg[Cpu::ECX] & 0xff) == 4 && m.reg16(Cpu::EDX) == 0x0870);
    m.cpu.eflags |= Cpu::IF;
    CHECK(m.call(0x0900) && (m.ax() & 0xff) == 1 && !(m.cpu.eflags & Cpu::IF));
    CHECK(m.call(0x0902) && (m.ax() & 0xff) == 0);
    CHECK(m.call(0x0901) && (m.ax() & 0xff) == 0 && (m.cpu.eflags & Cpu::IF));
    CHECK(m.call(0x1686, 0, 0, 0, 0x2f) && m.ax() == 0);
    std::vector<uint16_t> unsupported;
    m.dpmi.onUnsupported = [&](uint16_t ax) { unsupported.push_back(ax); };
    CHECK(!m.call(0x0301) && m.ax() == 0x8001);
    CHECK(!m.call(0x0e01) && m.ax() == 0x8001);
    const std::vector<uint16_t> asked = {0x0301, 0x0e01};
    CHECK(unsupported == asked);
    CHECK(m.call(0x0000, 0, 0, 0, 0x05)); // nothing at it: as an IRET
}

// Real-mode callbacks, as a program uses them: one allocated (0303h),
// called from real mode by 0301h, by a real-mode interrupt it's the
// vector of, by an interrupt reflected to it, and by a driver; its
// procedure taking real mode's return from its stack, or chaining to the
// vector's old handler; freed (0304h).
constexpr uint32_t kStructure = kData + 0x100; // the callback's
constexpr uint32_t kRecord = kData + 0x200;
constexpr uint16_t kCallSegment = 0xf000;

// A callback's procedure that returns as from a far call: real mode's CS:IP
// from its stack, AX 2222h, and its flags kept at kRecord + 8.
Asm farReturn() {
    return Asm()
        .bytes({0x8b, 0x06})                         // mov eax, [esi]
        .bytes({0x26, 0x89, 0x47, 0x2a})             // mov es:[edi+2Ah], eax
        .bytes({0x26, 0x66, 0x83, 0x47, 0x2e, 0x04}) // add word es:[edi+2Eh], 4
        .bytes({0x26, 0xc7, 0x47, 0x1c})
        .imm32(0x2222) // mov dword es:[edi+1Ch], 2222h
        .bytes({0x9c, 0x58, 0x26, 0xa3})
        .imm32(kRecord + 8) // pushfd; pop eax; mov es:[kRecord+8], eax
        .bytes({0x26, 0xff, 0x05})
        .imm32(kRecord + 12) // inc dword es:[kRecord+12]
        .bytes({0xcf});      // iretd
}

// One that chains to interrupt 21h's handler with AH 30h, the vector's
// default: DOS's version comes back.
Asm chain() {
    return Asm()
        .bytes({0x26, 0xc7, 0x47, 0x1c})
        .imm32(0x3000)
        .bytes({0x26, 0xc7, 0x47, 0x2a})
        .imm32(uint32_t(kCallSegment) << 16 | 0x21 * 8)
        .bytes({0xcf});
}

// 0303h for the procedure at kHandler, its address kept at kRecord.
Asm allocate(Asm a) {
    return a
        .bytes({0x0e, 0x1f}) // push cs; pop ds
        .mov(Cpu::ESI, kHandler)
        .mov(Cpu::EDI, kStructure)
        .mov(Cpu::EAX, 0x0303)
        .intn(0x31)
        .bytes({0x06, 0x1f}) // push es; pop ds
        .storeCarry(kRecord + 16)
        .bytes({0x66, 0x89, 0x15})
        .imm32(kRecord) // mov [kRecord], dx
        .bytes({0x66, 0x89, 0x0d})
        .imm32(kRecord + 2); // mov [kRecord+2], cx
}

void testCallbacks() {
    for (const Path path : kPaths) {
        Machine m(path);
        std::vector<std::pair<uint16_t, uint16_t>> realCode;
        m.dpmi.onRealCode = [&](uint16_t segment, uint16_t offset) { realCode.emplace_back(segment, offset); };
        m.place(kHandler, farReturn());
        m.setWord(kData + 0x1c, 0x1111); // 0301h's structure at kData: EAX
        Asm a = allocate(Asm());
        a.bytes({0xa1})
            .imm32(kRecord) // mov eax, [kRecord]: CS:IP
            .store(kData + 0x2a)
            .mov(Cpu::EDI, kData)
            .mov(Cpu::ECX, 0)
            .mov(Cpu::EBP, 0x5555)
            .mov(Cpu::EAX, 0x0301)
            .intn(0x31)
            .storeCarry(kRecord + 17)
            .bytes({0x89, 0x2d})
            .imm32(kRecord + 20) // mov [kRecord+20], ebp
            .bytes({0x8b, 0x15})
            .imm32(kRecord) // mov edx, [kRecord]
            .bytes({0x8b, 0x0d})
            .imm32(kRecord)            // mov ecx, [kRecord]
            .bytes({0xc1, 0xe9, 0x10}) // shr ecx, 16
            .mov(Cpu::EAX, 0x0304)
            .intn(0x31)
            .storeCarry(kRecord + 18)
            .mov(Cpu::EAX, 0x0304)
            .intn(0x31)
            .store(kRecord + 24)
            .storeCarry(kRecord + 19)
            .exit(0);
        CHECK(m.run(a));
        CHECK(m.cpu.memory()[kRecord + 16] == 0 && m.half(kRecord + 2) == kCallSegment);
        // Called: real mode's AX back in 0301h's structure, its CS:IP as it was.
        CHECK(m.cpu.memory()[kRecord + 17] == 0 && m.word(kData + 0x1c) == 0x2222 && m.word(kRecord + 12) == 1);
        CHECK(m.word(kData + 0x2a) == m.word(kRecord) && m.word(kRecord + 20) == 0x5555);
        CHECK(!(m.word(kRecord + 8) & Cpu::IF));
        // The procedure's structure: real mode's stack, and the host's return it found there.
        CHECK(m.half(kStructure + 0x30) == kCallSegment && m.half(kStructure + 0x2c) == kCallSegment);
        CHECK(realCode.empty());
        // Freed once; then not a callback.
        CHECK(m.cpu.memory()[kRecord + 18] == 0 && m.cpu.memory()[kRecord + 19] == 1);
        CHECK(m.half(kRecord + 24) == 0x8024);
    }
}

void testCallbackInterrupts() {
    Machine m;
    m.place(kHandler, chain());
    Asm a = allocate(Asm());
    a.bytes({0x8b, 0x15})
        .imm32(kRecord) // mov edx, [kRecord]
        .bytes({0x8b, 0x0d})
        .imm32(kRecord)
        .bytes({0xc1, 0xe9, 0x10}) // shr ecx, 16
        .mov(Cpu::EBX, 0x60)
        .mov(Cpu::EAX, 0x0201) // real mode's 60h: the callback
        .intn(0x31)
        .mov(Cpu::EAX, 0)
        .intn(0x60) // not hooked in protected mode: reflected
        .store(kRecord + 20)
        .mov(Cpu::EDI, kData)
        .mov(Cpu::EBX, 0x60)
        .mov(Cpu::ECX, 0)
        .mov(Cpu::EAX, 0x0300)
        .intn(0x31)
        .storeCarry(kRecord + 24)
        .exit(0);
    CHECK(m.run(a));
    CHECK(m.word(kRecord + 20) == 0x0005);                                      // DOS 5's version
    CHECK(m.cpu.memory()[kRecord + 24] == 0 && m.half(kData + 0x1c) == 0x0005); // in 0300h's structure
}

void testCallbackFromDriver() {
    Machine m;
    m.place(kHandler, farReturn());
    m.cpu.setSegment(Cpu::kDs, Dpmi::kCode, 0);
    m.cpu.reg[Cpu::ESI] = kHandler;
    m.cpu.reg[Cpu::EDI] = kStructure;
    CHECK(m.call(0x0303));
    const uint16_t segment = m.reg16(Cpu::ECX);
    const uint16_t offset = m.reg16(Cpu::EDX);
    m.cpu.setSegment(Cpu::kDs, Dpmi::kData, 0);
    CHECK(m.dpmi.isCallback(segment, offset) && !m.dpmi.isCallback(segment, uint16_t(offset + 1)));
    Dpmi::RealRegisters r;
    r.reg[Cpu::EAX] = 0x0004;
    r.reg[Cpu::ECX] = 160;
    m.place(kCode, Asm().bytes({0xeb, 0xfe})); // jmp $: the program, busy
    m.cpu.eip = kCode;
    m.cpu.eflags &= ~Cpu::IF;
    CHECK(m.dpmi.callReal(m.cpu, segment, offset, r) == Dpmi::RealCall::kBusy);
    m.cpu.eflags |= Cpu::IF;
    CHECK(m.dpmi.callReal(m.cpu, 0x1234, 0, r) == Dpmi::RealCall::kNotCallback);
    CHECK(m.dpmi.callReal(m.cpu, segment, offset, r) == Dpmi::RealCall::kCalled);
    CHECK(m.dpmi.callReal(m.cpu, segment, offset, r) == Dpmi::RealCall::kBusy); // one at a time
    Cpu::RunEnd end = Cpu::RunEnd::kSlice;
    CHECK(!m.board.run(kClockRate / 100, end));
    // The registers in the structure, the procedure called once, the program back.
    CHECK(m.half(kStructure + 0x1c) == 0x2222 && m.half(kStructure + 0x18) == 160 && m.word(kRecord + 12) == 1);
    CHECK(m.cpu.eip == kCode && (m.cpu.eflags & Cpu::IF) && m.cpu.sreg[Cpu::kSs] != Dpmi::kHostStack);
    CHECK(m.dpmi.callReal(m.cpu, segment, offset, r) == Dpmi::RealCall::kCalled);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.dpmi",
           {
               {"far transfers", [](const std::filesystem::path &) { testFarTransfers(); }},
               {"descriptors", [](const std::filesystem::path &) { testDescriptors(); }},
               {"memory", [](const std::filesystem::path &) { testMemory(); }},
               {"vectors", [](const std::filesystem::path &) { testVectors(); }},
               {"timer", [](const std::filesystem::path &) { testTimer(); }},
               {"nested interrupts", [](const std::filesystem::path &) { testNestedInterrupts(); }},
               {"exceptions", [](const std::filesystem::path &) { testExceptions(); }},
               {"real-mode interrupts", [](const std::filesystem::path &) { testRealModeInterrupts(); }},
               {"bios", [](const std::filesystem::path &) { testBios(); }},
               {"host", [](const std::filesystem::path &) { testHost(); }},
               {"callbacks", [](const std::filesystem::path &) { testCallbacks(); }},
               {"callback interrupts", [](const std::filesystem::path &) { testCallbackInterrupts(); }},
               {"callback from a driver", [](const std::filesystem::path &) { testCallbackFromDriver(); }},
           });
