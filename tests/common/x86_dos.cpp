// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The 32-bit processor's hooks for DOS programs (Cpu::setDos): INT n and
// IRET, the ports, CLI and STI with an external interrupt, HLT, segment
// bases, the live first page and run()'s slices; each one at a time, in
// the cache's loop and as native code. And that without them a program
// runs as it always has.
//
//   reluva-tests common.unit.x86_dos

#include "emulation/x86/cpu.h"
#include "emulation/x86/jit.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using Cpu = x86::Cpu;

constexpr uint32_t kCode = 0x2000;

// The three ways instructions run: one at a time, the cache's loop over its
// handlers, and its native code.
enum class Path { kStepped, kLooped, kJitted };
const Path kPaths[] = {Path::kStepped, Path::kLooped, Path::kJitted};

void setPath(Cpu &cpu, Path path) {
    cpu.cacheOn = path != Path::kStepped;
    cpu.jitOn = path == Path::kJitted;
}

void place(Cpu &cpu, uint32_t at, const std::vector<uint8_t> &code) {
    std::copy(code.begin(), code.end(), cpu.memory().begin() + at);
    cpu.noteWrite(at, uint32_t(code.size()));
}

// Calls code placed at kCode (ending in RET) as a function: EAX, or ~0 if it failed.
uint32_t callX86(Cpu &cpu, const std::vector<uint8_t> &code, std::string *error = nullptr) {
    place(cpu, kCode, code);
    uint32_t result = 0;
    const Error e = cpu.call(kCode, {}, result);
    if (error)
        *error = e ? e.message : std::string();
    else if (e)
        std::fprintf(stderr, "x86: %s\n", e.message.c_str());
    return e ? ~0u : result;
}

// Ports, as a program's devices would see them: what's written, and what's read.
struct Bus : Cpu::PortBus {
    struct Access {
        uint16_t port;
        uint32_t value;
        int size;
        bool write;
        bool operator==(const Access &) const = default;
    };
    std::vector<Access> log;
    uint32_t next = 0x11223344; // what's read, counting up
    std::function<void(uint16_t port, uint32_t value)> onOut;
    uint32_t in(uint16_t port, int size) override {
        const uint32_t v = next++;
        log.push_back({port, v, size, false});
        return v;
    }
    void out(uint16_t port, uint32_t value, int size) override {
        log.push_back({port, value, size, true});
        if (onOut)
            onOut(port, value);
    }
};

Cpu::Dos dosOf(Bus *bus) {
    Cpu::Dos d;
    d.ports = bus;
    d.segmentBase = [](Cpu &, uint16_t selector, uint32_t &base) {
        if (selector == 0x99)
            return false;
        base = selector == 0x2f ? 0x10000 : selector == 0x37 ? 0x30000 : 0;
        return true;
    };
    return d;
}

// Without setDos, as before: INT, INT3, HLT, IRET and the ports fault as they
// did, CLI and STI change nothing, a segment prefix but FS's is ignored, and
// the first page faults.
void testOff(Path path) {
    Cpu cpu(16u << 20);
    setPath(cpu, path);
    cpu.setStack(0x100000);
    CHECK(!cpu.dos());
    std::string error;
    callX86(cpu, {0xb8, 5, 0, 0, 0, 0xcd, 0x21, 0xc3}, &error); // mov eax, 5; int 0x21; ret
    CHECK(error == "software interrupt 33 at 0x00002005");
    Cpu::FaultKind kind = Cpu::FaultKind::kNone;
    cpu.onFault = [&](Cpu &, const Cpu::Fault &f) {
        kind = f.kind;
        return false;
    };
    callX86(cpu, {0xcc, 0xc3}, &error);
    CHECK(error == "breakpoint (INT3) at 0x00002000" && kind == Cpu::FaultKind::kBreakpoint);
    callX86(cpu, {0xf4, 0xc3}, &error);
    CHECK(error == "HLT at 0x00002000" && kind == Cpu::FaultKind::kPrivileged);
    cpu.onFault = nullptr;
    callX86(cpu, {0xcf}, &error);
    CHECK(error == "instruction cf not implemented at 0x00002000");
    callX86(cpu, {0xe4, 0x60, 0xc3}, &error);
    CHECK(error == "instruction e4 not implemented at 0x00002000");
    callX86(cpu, {0xee, 0xc3}, &error);
    CHECK(error == "instruction ee not implemented at 0x00002000");
    callX86(cpu, {0xf3, 0x6e, 0xc3}, &error);
    CHECK(error == "instruction 6e not implemented at 0x00002000");
    // cli; pushfd; pop eax; sti; ret: IF stays set.
    CHECK(callX86(cpu, {0xfa, 0x9c, 0x58, 0xfb, 0xc3}) == 0x202);
    // es: mov eax, [0x5000]; ret, with ES's selector changed: still flat.
    cpu.write32(0x5000, 77);
    cpu.sreg[Cpu::kEs] = 0x2f;
    CHECK(callX86(cpu, {0x26, 0xa1, 0, 0x50, 0, 0, 0xc3}) == 77);
    callX86(cpu, {0xa1, 0x10, 0, 0, 0, 0xc3}, &error); // mov eax, [0x10]; ret
    CHECK(error == "memory access at 0x00000010 (4 bytes) outside memory at 0x00002000");
    CHECK(cpu.read32(0x10) == 0);
}

// INT n to the host's handler, and through a gate to the program's, back by IRETD.
void testInterrupts(Path path) {
    Cpu cpu(16u << 20);
    setPath(cpu, path);
    cpu.setStack(0x100000);
    Bus bus;
    Cpu::Dos d = dosOf(&bus);
    std::vector<int> taken;
    d.interrupt = [&](Cpu &c, uint8_t vector) {
        taken.push_back(vector);
        if (vector != 0x21)
            return false;
        c.reg[Cpu::EAX] += 1;
        c.eflags |= Cpu::CF; // as DOS reports an error
        return true;
    };
    cpu.setDos(d);
    CHECK(cpu.dos());
    for (int i = 0; i < 3; ++i) { // the third as native code
        taken.clear();
        // mov eax, 5; clc; int 0x21; adc eax, 0; ret: 5 + 1 + CF
        CHECK(callX86(cpu, {0xb8, 5, 0, 0, 0, 0xf8, 0xcd, 0x21, 0x83, 0xd0, 0x00, 0xc3}) == 7);
        CHECK(taken == std::vector<int>{0x21});
    }
    // Through gate 0x30, an interrupt gate, to: pushfd; pop ecx; mov edx,
    // [esp + 4]; add eax, 1; iretd. The handler sees IF clear and CS
    // pushed; after IRETD the flags are back.
    place(cpu, 0x3000, {0x9c, 0x59, 0x8b, 0x54, 0x24, 0x04, 0x83, 0xc0, 0x01, 0xcf});
    cpu.setGate(0x30, {0x1b, 0x3000, true, false});
    for (int i = 0; i < 3; ++i) {
        taken.clear();
        // mov eax, 1; int 0x30; pushfd; pop ebx; ret
        CHECK(callX86(cpu, {0xb8, 1, 0, 0, 0, 0xcd, 0x30, 0x9c, 0x5b, 0xc3}) == 2);
        CHECK(taken == std::vector<int>{0x30});
        CHECK((cpu.reg[Cpu::ECX] & Cpu::IF) == 0 && cpu.reg[Cpu::EDX] == 0x1b);
        CHECK((cpu.reg[Cpu::EBX] & Cpu::IF) != 0);
    }
    // A trap gate keeps IF.
    cpu.setGate(0x30, {0x1b, 0x3000, true, true});
    CHECK(callX86(cpu, {0xb8, 1, 0, 0, 0, 0xcd, 0x30, 0x9c, 0x5b, 0xc3}) == 2);
    CHECK((cpu.reg[Cpu::ECX] & Cpu::IF) != 0);
    // INT3, INTO (with OF set: 0x7fffffff + 1; and without), INT1, to the same handler.
    for (const uint8_t v : {3, 4, 1})
        cpu.setGate(v, {0x1b, 0x3000, true, false});
    // mov eax, 0; xor ecx, ecx; int3; int1; into; mov ecx, 0x7fffffff; inc ecx; into; ret
    CHECK(callX86(cpu, {0xb8, 0, 0, 0, 0, 0x31, 0xc9, 0xcc, 0xf1, 0xce, 0xb9, 0xff, 0xff, 0xff, 0x7f, 0x41, 0xce,
                        0xc3}) == 3);
    // IRET with a 16-bit operand: IP, CS and FLAGS a word each. mov eax, 9;
    // sub esp, 6; mov word [esp], 0x201e; mov word [esp + 2], 0x1b; mov
    // word [esp + 4], 0x202; o16 iret; (0x201e:) ret
    CHECK(callX86(cpu, {0xb8, 9,    0,    0,    0,    0x83, 0xec, 0x06, 0x66, 0xc7, 0x04, 0x24, 0x1e, 0x20, 0x66, 0xc7,
                        0x44, 0x24, 0x02, 0x1b, 0x00, 0x66, 0xc7, 0x44, 0x24, 0x04, 0x02, 0x02, 0x66, 0xcf, 0xc3}) ==
          9);
    // A vector with no gate and no handler faults; so does a gate whose selector names nothing.
    std::string error;
    callX86(cpu, {0xcd, 0x31, 0xc3}, &error);
    CHECK(error == "interrupt 49 has no gate at 0x00002000");
    cpu.setGate(0x31, {0x99, 0x3000, true, false});
    callX86(cpu, {0xcd, 0x31, 0xc3}, &error);
    CHECK(error == "interrupt 49's gate names no segment at 0x00002000");
    // A fault given to the program as its exception (onFault): division by
    // zero to gate 0, which skips the DIV's two bytes.
    // (0x3100:) add dword [esp], 2; mov eax, 0x55; iretd
    place(cpu, 0x3100, {0x83, 0x04, 0x24, 0x02, 0xb8, 0x55, 0, 0, 0, 0xcf});
    cpu.setGate(0, {0x1b, 0x3100, true, false});
    cpu.onFault = [](Cpu &c, const Cpu::Fault &f) {
        if (f.kind != Cpu::FaultKind::kDivision)
            return false;
        c.enterInterrupt(0);
        return true;
    };
    // mov ecx, 0; div ecx; ret
    CHECK(callX86(cpu, {0xb9, 0, 0, 0, 0, 0xf7, 0xf1, 0xc3}) == 0x55);
}

// IN and OUT by an immediate port and DX, in each size, and INS and OUTS with REP.
void testPorts(Path path) {
    Cpu cpu(16u << 20);
    setPath(cpu, path);
    cpu.setStack(0x100000);
    Bus bus;
    cpu.setDos(dosOf(&bus));
    using A = Bus::Access;
    for (int i = 0; i < 3; ++i) {
        bus.log.clear();
        bus.next = 0x11223344;
        // mov dx, 0x3c8; mov al, 7; out dx, al; mov ax, 0x1234; out 0x40, ax;
        // mov eax, 0xa1b2c3d4; out dx, eax; in al, 0x60; in ax, dx; in eax, dx; ret
        const uint32_t eax =
            callX86(cpu, {0x66, 0xba, 0xc8, 0x03, 0xb0, 0x07, 0xee, 0x66, 0xb8, 0x34, 0x12, 0x66, 0xe7,
                          0x40, 0xb8, 0xd4, 0xc3, 0xb2, 0xa1, 0xef, 0xe4, 0x60, 0x66, 0xed, 0xed, 0xc3});
        CHECK(eax == 0x11223346);
        CHECK(bus.log == (std::vector<A>{{0x3c8, 7, 1, true},
                                         {0x40, 0x1234, 2, true},
                                         {0x3c8, 0xa1b2c3d4, 4, true},
                                         {0x60, 0x11223344, 1, false}, // AL its low byte
                                         {0x3c8, 0x11223345, 2, false},
                                         {0x3c8, 0x11223346, 4, false}}));
    }
    // mov esi, 0x5000; mov ecx, 3; mov dx, 0x388; rep outsb; mov edi,
    // 0x6000; mov ecx, 2; rep insw; ret
    bus.log.clear();
    bus.next = 0xaaaa0001;
    cpu.write8(0x5000, 1), cpu.write8(0x5001, 2), cpu.write8(0x5002, 3);
    callX86(cpu, {0xbe, 0,    0x50, 0,    0, 0xb9, 3,    0, 0, 0, 0x66, 0xba, 0x88, 0x03, 0xf3,
                  0x6e, 0xbf, 0,    0x60, 0, 0,    0xb9, 2, 0, 0, 0,    0xf3, 0x66, 0x6d, 0xc3});
    CHECK(bus.log == (std::vector<A>{{0x388, 1, 1, true},
                                     {0x388, 2, 1, true},
                                     {0x388, 3, 1, true},
                                     {0x388, 0xaaaa0001, 2, false},
                                     {0x388, 0xaaaa0002, 2, false}}));
    CHECK(cpu.read16(0x6000) == 1 && cpu.read16(0x6002) == 2 && cpu.reg[Cpu::ESI] == 0x5003 &&
          cpu.reg[Cpu::EDI] == 0x6004 && cpu.reg[Cpu::ECX] == 0);
    // No bus: reads are all ones.
    Cpu bare(16u << 20);
    setPath(bare, path);
    bare.setStack(0x100000);
    bare.setDos({});
    CHECK(callX86(bare, {0xb8, 0, 0, 0, 0, 0xe4, 0x60, 0x66, 0xe5, 0x61, 0xc3}) == 0xffff);
}

// CLI and STI, and the external interrupt: held while IF is clear, taken
// once STI and the instruction after it have run; at once after POPFD; and
// at the next instruction when a device raises it.
void testExternal(Path path) {
    Cpu cpu(16u << 20);
    setPath(cpu, path);
    cpu.setStack(0x100000);
    Bus bus;
    Cpu::Dos d = dosOf(&bus);
    std::vector<uint32_t> at; // ECX when it was taken
    d.acknowledge = [](Cpu &) { return uint8_t(8); };
    d.interrupt = [&](Cpu &c, uint8_t vector) {
        CHECK(vector == 8);
        at.push_back(c.reg[Cpu::ECX]);
        c.setInterruptLine(false);
        return true;
    };
    bus.onOut = [&](uint16_t port, uint32_t) { // 0x20 raises the line, 0x21 lowers it
        if (port == 0x20 || port == 0x21)
            cpu.setInterruptLine(port == 0x20);
    };
    cpu.setDos(d);
    for (int i = 0; i < 3; ++i) {
        at.clear();
        // mov ecx, 0; cli; out 0x20, al; inc ecx; inc ecx; sti; inc ecx; inc ecx; inc ecx; ret
        CHECK(callX86(cpu, {0xb9, 0, 0, 0, 0, 0xfa, 0xe6, 0x20, 0x41, 0x41, 0xfb, 0x41, 0x41, 0x41, 0xc3}) != ~0u);
        CHECK(at == std::vector<uint32_t>{3});
        at.clear();
        // IF set: taken after the OUT. mov ecx, 0; out 0x20, al; inc ecx; ret
        CHECK(callX86(cpu, {0xb9, 0, 0, 0, 0, 0xe6, 0x20, 0x41, 0xc3}) != ~0u);
        CHECK(at == std::vector<uint32_t>{0});
        at.clear();
        // POPFD setting IF: at once. mov ecx, 0; cli; out 0x20, al; inc ecx;
        // push 0x202; popfd; inc ecx; ret
        CHECK(callX86(cpu, {0xb9, 0, 0, 0, 0, 0xfa, 0xe6, 0x20, 0x41, 0x68, 0x02, 0x02, 0, 0, 0x9d, 0x41, 0xc3}) !=
              ~0u);
        CHECK(at == std::vector<uint32_t>{1});
        at.clear();
        // cli; out 0x20, al; inc ecx; ret: held, and still raised after.
        CHECK(callX86(cpu, {0xfa, 0xe6, 0x20, 0x41, 0xc3}) != ~0u);
        CHECK(at.empty() && (cpu.eflags & Cpu::IF) == 0);
        cpu.setInterruptLine(false);
        cpu.eflags |= Cpu::IF;
    }
    // Through a gate, to a handler that lowers the line and ends with IRETD.
    d.interrupt = nullptr;
    cpu.setDos(d);
    // (0x3000:) inc edx; out 0x21, al; iretd
    place(cpu, 0x3000, {0x42, 0xe6, 0x21, 0xcf});
    cpu.setGate(8, {0x1b, 0x3000, true, false});
    cpu.reg[Cpu::EDX] = 0;
    // out 0x20, al; mov eax, edx; ret
    CHECK(callX86(cpu, {0xe6, 0x20, 0x89, 0xd0, 0xc3}) == 1);
    cpu.setInterruptLine(false);
}

// HLT ends run() until an interrupt comes; then the program goes on past it.
void testHalt(Path path) {
    Cpu cpu(16u << 20);
    setPath(cpu, path);
    cpu.setStack(0x100000);
    Cpu::Dos d = dosOf(nullptr);
    int taken = 0;
    d.acknowledge = [](Cpu &) { return uint8_t(9); };
    d.interrupt = [&](Cpu &c, uint8_t vector) {
        CHECK(vector == 9);
        ++taken;
        c.setInterruptLine(false);
        return true;
    };
    cpu.setDos(d);
    // (0x2000:) sti; hlt; inc eax; jmp 0x2001
    place(cpu, kCode, {0xfb, 0xf4, 0x40, 0xeb, 0xfc});
    cpu.eip = kCode;
    cpu.reg[Cpu::EAX] = 0;
    Cpu::RunEnd end = Cpu::RunEnd::kSlice;
    CHECK(!cpu.run(1000, end) && end == Cpu::RunEnd::kHalted && cpu.halted() && cpu.eip == 0x2002);
    const uint64_t before = cpu.executed();
    CHECK(!cpu.run(1000, end) && end == Cpu::RunEnd::kHalted && cpu.executed() == before);
    for (int i = 1; i <= 3; ++i) {
        cpu.setInterruptLine(true);
        CHECK(!cpu.run(1000, end) && end == Cpu::RunEnd::kHalted && cpu.eip == 0x2002);
        CHECK(taken == i && cpu.reg[Cpu::EAX] == uint32_t(i) && cpu.executed() == before + 3 * uint64_t(i));
    }
    // STI, then HLT, with the line raised: STI's shadow lasts through the
    // HLT, and the halt is over as soon as it begins.
    Cpu second(16u << 20);
    setPath(second, path);
    second.setStack(0x100000);
    second.setDos(d);
    place(second, kCode, {0xfb, 0xf4, 0x40, 0xeb, 0xfc});
    second.eip = kCode;
    second.eflags &= ~Cpu::IF;
    second.reg[Cpu::EAX] = 0;
    second.setInterruptLine(true);
    CHECK(!second.run(1000, end) && end == Cpu::RunEnd::kHalted && taken == 4 && second.reg[Cpu::EAX] == 1);
    CHECK(second.executed() == 5);
    // With IF clear, HLT halts for good. (0x2000:) cli; hlt
    Cpu third(16u << 20);
    setPath(third, path);
    third.setStack(0x100000);
    third.setDos(d);
    place(third, kCode, {0xfa, 0xf4});
    third.eip = kCode;
    CHECK(!third.run(1000, end) && end == Cpu::RunEnd::kHalted);
    third.setInterruptLine(true);
    CHECK(!third.run(1000, end) && end == Cpu::RunEnd::kHalted && third.eip == 0x2002 && taken == 4);
}

// Segment bases: DS, SS, ES and GS's, CS's for fetching, string operations
// from DS to ES; and a block that loads DS part way, made native code.
void testBases(Path path, std::vector<uint32_t> &results) {
    Cpu cpu(16u << 20);
    setPath(cpu, path);
    cpu.setStack(0x100000);
    cpu.setDos(dosOf(nullptr));
    cpu.write32(0x5000, 1);
    cpu.write32(0x15000, 2);
    cpu.write32(0x35000, 3);
    // mov eax, [0x5000]; mov ds, bx; mov ecx, [0x5000]; mov ds, dx; mov edx, [0x5000]; ret
    for (int i = 0; i < 3; ++i) {
        cpu.reg[Cpu::EBX] = 0x2f;
        cpu.reg[Cpu::EDX] = 0x23;
        CHECK(callX86(cpu, {0xa1, 0, 0x50, 0,    0,    0x8e, 0xdb, 0x8b, 0x0d, 0, 0x50,
                            0,    0, 0x8e, 0xda, 0x8b, 0x15, 0,    0x50, 0,    0, 0xc3}) == 1);
        CHECK(cpu.reg[Cpu::ECX] == 2 && cpu.reg[Cpu::EDX] == 1 && cpu.segmentBase(Cpu::kDs) == 0);
    }
    // DS at 0x10000, ES at 0x30000, SS flat: mov eax, [0x5000]; mov ecx,
    // [ebp]; es: mov edx, [0x5000]; ss: mov ebx, [0x5000]; push eax; pop
    // esi; ret (with EBP 0x35000 - SS's base, 0)
    cpu.setSegment(Cpu::kDs, 0x2f, 0x10000);
    cpu.setSegment(Cpu::kEs, 0x37, 0x30000);
    cpu.reg[Cpu::EBP] = 0x5000;
    CHECK(callX86(cpu, {0xa1, 0, 0x50, 0,    0,    0x8b, 0x4d, 0, 0x26, 0x8b, 0x15, 0,   0x50,
                        0,    0, 0x36, 0x8b, 0x1d, 0,    0x50, 0, 0,    0x50, 0x5e, 0xc3}) == 2);
    CHECK(cpu.reg[Cpu::ECX] == 1 && cpu.reg[Cpu::EDX] == 3 && cpu.reg[Cpu::EBX] == 1 && cpu.reg[Cpu::ESI] == 2);
    results.insert(results.end(), cpu.reg.begin(), cpu.reg.end());
    // movsd from DS:ESI to ES:EDI, and LEA giving the offset: mov esi,
    // 0x5000; mov edi, 0x6000; movsd; lea eax, [esi + 4]; ret
    CHECK(callX86(cpu, {0xbe, 0, 0x50, 0, 0, 0xbf, 0, 0x60, 0, 0, 0xa5, 0x8d, 0x46, 0x04, 0xc3}) == 0x5008);
    CHECK(cpu.read32(0x36000) == 2);
    // SS at 0x10000: push and pop there, EBP's operands there, a prefix's
    // over it: mov ss, bx; mov esp, 0x6000; push 0x1234; mov eax, [ebp];
    // ds: mov ecx, [ebp]; pop edx; mov ss, si (back flat: mov esp after); ret
    cpu.setSegment(Cpu::kDs, 0x23, 0);
    cpu.setSegment(Cpu::kEs, 0x23, 0);
    cpu.reg[Cpu::EBX] = 0x2f;
    cpu.reg[Cpu::ESI] = 0x23;
    cpu.reg[Cpu::EBP] = 0x5000;
    // Without call(): its return is on the flat stack.
    place(cpu, kCode, {0x8e, 0xd3, 0xbc, 0,    0x60, 0,    0,    0x68, 0x34, 0x12, 0, 0,    0x8b, 0x45,
                       0,    0x3e, 0x8b, 0x4d, 0,    0x5a, 0x8e, 0xd6, 0xbc, 0,    0, 0x10, 0,    0xf4});
    cpu.eip = kCode;
    Cpu::RunEnd end = Cpu::RunEnd::kSlice;
    CHECK(!cpu.run(100, end) && end == Cpu::RunEnd::kHalted);
    CHECK(cpu.reg[Cpu::EAX] == 2 && cpu.reg[Cpu::ECX] == 1 && cpu.reg[Cpu::EDX] == 0x1234 &&
          cpu.read32(0x15ffc) == 0x1234 && cpu.reg[Cpu::ESP] == 0x100000);
    // GS's base by its prefix, with the others flat (the cache's blocks
    // running): gs: mov eax, [0x5000]; ret
    cpu.setSegment(Cpu::kGs, 0x37, 0x30000);
    for (int i = 0; i < 3; ++i)
        CHECK(callX86(cpu, {0x65, 0xa1, 0, 0x50, 0, 0, 0xc3}) == 3);
    // CS at 0x30000: code at 0x30100 run from offset 0x100: mov eax, [0x5000]; ret
    place(cpu, 0x30100, {0xa1, 0, 0x50, 0, 0, 0xc3});
    cpu.setSegment(Cpu::kCs, 0x37, 0x30000);
    uint32_t result = 0;
    CHECK(!cpu.call(0x100, {}, result) && result == 1);
    cpu.setSegment(Cpu::kCs, 0x1b, 0);
    // A selector that names nothing faults, and leaves DS: mov ax, 0x99; mov ds, ax; ret
    std::string error;
    callX86(cpu, {0x66, 0xb8, 0x99, 0, 0x8e, 0xd8, 0xc3}, &error);
    CHECK(error == "segment selector 0x00000099 names no segment at 0x00002004");
    CHECK(cpu.sreg[Cpu::kDs] == 0x23);
    // POP DS, the same: push 0x99; pop ds; ret
    callX86(cpu, {0x68, 0x99, 0, 0, 0, 0x1f, 0xc3}, &error);
    CHECK(!error.empty() && cpu.sreg[Cpu::kDs] == 0x23);
    results.push_back(cpu.read32(0x36000));
}

// The first page, read and written by instructions on every path and by the host.
void testFirstPage(Path path) {
    Cpu cpu(16u << 20);
    setPath(cpu, path);
    cpu.setStack(0x100000);
    cpu.setDos(dosOf(nullptr));
    cpu.setCounting(true);
    for (uint32_t i = 0; i < 4; ++i) {
        // mov [0x46c], ecx; mov eax, [0x46c]; inc dword [0xffe]; mov ecx, [0xffe]; ret
        cpu.write32(0xffe, 0x10);
        cpu.reg[Cpu::ECX] = i;
        CHECK(callX86(cpu, {0x89, 0x0d, 0x6c, 0x04, 0, 0,    0xa1, 0x6c, 0x04, 0, 0, 0xff,
                            0x05, 0xfe, 0x0f, 0,    0, 0x8b, 0x0d, 0xfe, 0x0f, 0, 0, 0xc3}) == i);
        CHECK(cpu.reg[Cpu::ECX] == 0x11 && cpu.read32(0x46c) == i && cpu.read16(0xffe) == 0x11);
    }
    // As native code, where there's a JIT, not run again by the interpreter.
    CHECK(path != Path::kJitted || !x86::Jit::supported() || (cpu.counts().jitted >= 6 && cpu.counts().stepped == 0));
    cpu.setCounting(false);
    // push and pop there: mov ebx, esp; mov esp, 0x800; push 7; pop eax; mov esp, ebx; ret
    CHECK(callX86(cpu, {0x89, 0xe3, 0xbc, 0, 8, 0, 0, 0x6a, 7, 0x58, 0x89, 0xdc, 0xc3}) == 7);
    CHECK(cpu.read32(0x7fc) == 7);
    // Not with Dos::firstPage off.
    Cpu::Dos d = dosOf(nullptr);
    d.firstPage = false;
    cpu.setDos(d);
    std::string error;
    callX86(cpu, {0xa1, 0x10, 0, 0, 0, 0xc3}, &error);
    CHECK(!error.empty());
    CHECK(cpu.read32(0x46c) == 0);
}

// run()'s slices end where they're asked to, on every path, the processor
// going on from there; without DOS too.
void testSlices(Path path, std::vector<uint32_t> &results) {
    for (const bool dos : {false, true}) {
        Cpu cpu(16u << 20);
        setPath(cpu, path);
        cpu.setStack(0x100000);
        if (dos)
            cpu.setDos({});
        // inc eax; add ebx, eax; jmp $-5 (a loop that never ends)
        place(cpu, kCode, {0x40, 0x01, 0xc3, 0xeb, 0xfb});
        cpu.eip = kCode;
        Cpu::RunEnd end = Cpu::RunEnd::kHalted;
        for (const uint64_t n : {1000ull, 1ull, 7ull, 5000ull}) {
            const uint64_t before = cpu.executed();
            CHECK(!cpu.run(n, end) && end == Cpu::RunEnd::kSlice && cpu.executed() == before + n);
        }
        results.push_back(cpu.reg[Cpu::EAX]);
        results.push_back(cpu.reg[Cpu::EBX]);
        results.push_back(cpu.eip);
        CHECK(cpu.reg[Cpu::EAX] == 2003 && cpu.eip == kCode + 3);
        // A slice between calls, as Windows threads have, still runs as it did.
        int slices = 0;
        cpu.setSlice(100, [&](Cpu &) {
            ++slices;
            return true;
        });
        CHECK(!cpu.run(1000, end) && end == Cpu::RunEnd::kSlice && slices == 10);
        cpu.setSlice(0, nullptr);
    }
}

void runPaths(const std::function<void(Path)> &test) {
    for (const Path p : kPaths)
        test(p);
}

// The same results on every path.
void testAgreement() {
    std::vector<uint32_t> results[3];
    for (int i = 0; i < 3; ++i) {
        testBases(kPaths[i], results[i]);
        testSlices(kPaths[i], results[i]);
    }
    CHECK(results[0] == results[1] && results[1] == results[2]);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.x86_dos", {
                                      {"off", [](const std::filesystem::path &) { runPaths(testOff); }},
                                      {"interrupts", [](const std::filesystem::path &) { runPaths(testInterrupts); }},
                                      {"ports", [](const std::filesystem::path &) { runPaths(testPorts); }},
                                      {"external", [](const std::filesystem::path &) { runPaths(testExternal); }},
                                      {"halt", [](const std::filesystem::path &) { runPaths(testHalt); }},
                                      {"first page", [](const std::filesystem::path &) { runPaths(testFirstPage); }},
                                      {"bases and slices", [](const std::filesystem::path &) { testAgreement(); }},
                                  });
