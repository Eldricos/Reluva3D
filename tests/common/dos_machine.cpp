// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The DOS machine (src/emulation/dos/machine.cpp) with programs built
// here: an LE program loaded and started as DOS/4GW starts one, its PSP,
// environment and files; the processor's LAR, LSL and far pointer loads;
// MSCDEX on a disc image made here; the mouse driver; and DOS's answers
// a game asks first.
//
//   reluva-tests common.unit.dos_machine

#include "emulation/dos/machine.h"
#include "emulation/dos/mouse.h"
#include "emulation/dos/mscdex.h"
#include "tests/support/le_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;
using Cpu = x86::Cpu;
using dos::Machine;

// A program's code, assembled here, with its references to the data
// object as fixups.
struct Program {
    std::vector<uint8_t> code;
    std::vector<std::pair<int16_t, uint32_t>> fixups; // where in the code, and the data's offset
    Program &bytes(std::initializer_list<uint8_t> b) {
        code.insert(code.end(), b);
        return *this;
    }
    Program &imm32(uint32_t v) {
        for (int i = 0; i < 4; ++i)
            code.push_back(uint8_t(v >> (8 * i)));
        return *this;
    }
    Program &data(uint32_t offset) { // the data object's address of offset, as a fixup
        fixups.emplace_back(int16_t(code.size()), offset);
        return imm32(0);
    }
    Program &mov(Cpu::Reg r, uint32_t v) { return bytes({uint8_t(0xb8 + r)}).imm32(v); }
    Program &movData(Cpu::Reg r, uint32_t offset) { return bytes({uint8_t(0xb8 + r)}).data(offset); }
    Program &store(uint32_t offset) { return bytes({0xa3}).data(offset); } // mov [data], eax
    Program &intn(uint8_t n) { return bytes({0xcd, n}); }

    std::vector<uint8_t> le(const std::vector<uint8_t> &dataBytes) const {
        test::TestLe le;
        test::TestLeObject c;
        c.data = code;
        c.data.resize(0x1000, 0x90);
        c.base = 0x10000;
        test::TestLeObject d;
        d.data = dataBytes;
        d.data.resize(0x1000, 0);
        d.base = 0x20000;
        d.flags = 0x2003;
        test::TestLeObject stack;
        stack.data.assign(0x2000, 0);
        stack.base = 0x30000;
        stack.flags = 0x2003;
        le.objects = {c, d, stack};
        le.espObject = 3;
        le.esp = 0x2000;
        le.fixups = {{}, {}, {}, {}};
        for (const auto &[at, offset] : fixups) {
            const std::vector<uint8_t> r = test::leFixup(7, at, 2, offset);
            le.fixups[0].insert(le.fixups[0].end(), r.begin(), r.end());
        }
        return test::writeLe(le);
    }
};

struct Folder {
    stdfs::path root;
    explicit Folder(const std::string &name) : root(stdfs::temp_directory_path() / ("reluva-" + name)) {
        stdfs::remove_all(root);
        stdfs::create_directories(root / "c" / "game");
        stdfs::create_directories(root / "writes");
    }
    ~Folder() {
        std::error_code e;
        stdfs::remove_all(root, e);
    }
    void put(const stdfs::path &path, const std::string &text) const {
        std::ofstream(root / path, std::ios::binary) << text;
    }
    std::string get(const stdfs::path &path) const {
        std::ifstream in(root / path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), {});
    }
};

Machine::Settings settings(const Folder &f) {
    Machine::Settings s;
    s.memoryBytes = 8u << 20;
    s.instructionsPerSecond = 10000000;
    s.drives['C'] = f.root / "c";
    s.writes = f.root / "writes";
    s.program = "C:\\GAME\\GAME.EXE";
    s.arguments = "-x";
    s.environment = {"RELUVA=1"};
    return s;
}

uint32_t word(Machine &m, uint32_t at) {
    uint32_t v = 0;
    std::memcpy(&v, m.cpu().memory().data() + at, 4);
    return v;
}

// A program started as DOS/4GW starts one: ES its PSP's selector, with
// the command line and the environment's selector; its files from drive
// C:, through the folder it starts in, and what it writes kept apart.
void testProgram() {
    const Folder f("dos-machine");
    f.put("c/game/data.txt", "the game's data");
    Program p;
    p.bytes({0x8c, 0x05}).data(0);                              // mov [d], es
    p.mov(Cpu::EAX, 0x3d00).movData(Cpu::EDX, 0x20).intn(0x21); // open DATA.TXT, from C:\GAME
    p.bytes({0x89, 0xc3});                                      // mov ebx, eax
    p.mov(Cpu::EAX, 0x3f00).mov(Cpu::ECX, 64).movData(Cpu::EDX, 0x100).intn(0x21);
    p.store(4);
    p.mov(Cpu::EAX, 0x3e00).intn(0x21);
    p.mov(Cpu::EAX, 0x3c00).mov(Cpu::ECX, 0).movData(Cpu::EDX, 0x30).intn(0x21); // create SAVE.DAT
    p.bytes({0x89, 0xc3});
    p.mov(Cpu::EAX, 0x4000).mov(Cpu::ECX, 4).movData(Cpu::EDX, 0x100).intn(0x21);
    p.mov(Cpu::EAX, 0x3e00).intn(0x21);
    p.mov(Cpu::EAX, 0x3400).intn(0x21); // InDOS's address, last: it changes ES
    p.bytes({0x89, 0xd8}).store(8);     // mov eax, ebx
    p.mov(Cpu::EAX, 0x4c07).intn(0x21);
    std::vector<uint8_t> d(0x200, 0);
    std::memcpy(d.data() + 0x20, "DATA.TXT", 8);
    std::memcpy(d.data() + 0x30, "SAVE.DAT", 8);
    const std::vector<uint8_t> file = p.le(d);
    std::ofstream(f.root / "c/game/game.exe", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));

    Machine m(settings(f));
    CHECK(!m.load());
    CHECK(!m.run(pc::kClockRate));
    CHECK(m.ended() && m.dos().exitCode() == 7);
    const uint32_t data = m.objects()[1];
    CHECK(m.objects()[0] == 0x110000 && data == 0x111000);
    const auto psp = uint16_t(word(m, data));
    const dos::Dpmi::Descriptor *pspSegment = m.dpmi().descriptor(psp);
    CHECK(pspSegment != nullptr && pspSegment->limit == 0xff);
    const uint8_t *pspBytes = m.cpu().memory().data() + pspSegment->base;
    CHECK(pspBytes[0] == 0xcd && pspBytes[1] == 0x20 && pspBytes[0x80] == 3);
    CHECK(std::string(reinterpret_cast<const char *>(pspBytes) + 0x81, 4) == " -x\r");
    const dos::Dpmi::Descriptor *environment = m.dpmi().descriptor(uint16_t(pspBytes[0x2c] | pspBytes[0x2d] << 8));
    CHECK(environment != nullptr);
    const char *strings = reinterpret_cast<const char *>(m.cpu().memory().data() + environment->base);
    CHECK(std::string(strings) == "RELUVA=1" && std::string(strings + 12) == "C:\\GAME\\GAME.EXE");
    CHECK(word(m, data + 4) == 15);
    CHECK(f.get("writes/C/GAME/SAVE.DAT") == "the " && !stdfs::exists(f.root / "c/game/SAVE.DAT"));
    CHECK(word(m, data + 8) == 0xfff0 && m.cpu().memory()[0xfff0] == 0);
    // A program not there, and one that isn't an LE program.
    Machine::Settings missing = settings(f);
    missing.program = "C:\\GAME\\NONE.EXE";
    CHECK(Machine(missing).load());
    f.put("c/game/text.exe", "MZ, but no more");
    missing.program = "C:\\GAME\\TEXT.EXE";
    CHECK(Machine(missing).load());
}

// LAR and LSL, and LES, LFS and LGS, on the DPMI host's selectors.
void testInstructions() {
    const Folder f("dos-machine-cpu");
    Program p;
    p.bytes({0x8c, 0xc0});                                   // mov eax, es
    p.bytes({0x0f, 0x02, 0xc8}).bytes({0x89, 0x0d}).data(0); // lar ecx, eax; mov [d], ecx
    p.bytes({0x0f, 0x03, 0xd0}).bytes({0x89, 0x15}).data(4); // lsl edx, eax; mov [d+4], edx
    p.mov(Cpu::EAX, 0x0107);
    p.bytes({0x0f, 0x02, 0xc8, 0x0f, 0x94, 0x05}).data(8); // lar ecx, eax; setz [d+8]
    p.bytes({0x0f, 0xb4, 0x1d}).data(0x10);                // lfs ebx, [d+10h]
    p.bytes({0x89, 0x1d}).data(0x18);                      // mov [d+18h], ebx
    p.bytes({0x8c, 0x25}).data(0x1c);                      // mov [d+1Ch], fs
    p.bytes({0x0f, 0xb5, 0x1d}).data(0x10);                // lgs ebx, [d+10h]
    p.bytes({0x8c, 0x2d}).data(0x20);                      // mov [d+20h], gs
    p.bytes({0xc4, 0x1d}).data(0x10);                      // les ebx, [d+10h]
    p.bytes({0x8c, 0x05}).data(0x24);                      // mov [d+24h], es
    p.mov(Cpu::EAX, 0x4c00).intn(0x21);
    std::vector<uint8_t> d(0x100, 0);
    d[0x10] = 0x78; // offset 12345678h, selector 17h (the host's flat data)
    d[0x11] = 0x56;
    d[0x12] = 0x34;
    d[0x13] = 0x12;
    d[0x14] = 0x17;
    const std::vector<uint8_t> file = p.le(d);
    std::ofstream(f.root / "c/game/game.exe", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    for (const bool jit : {false, true}) {
        Machine m(settings(f));
        m.cpu().jitOn = jit;
        CHECK(!m.load());
        CHECK(!m.run(pc::kClockRate) && m.dos().exitCode() == 0);
        const uint32_t data = m.objects()[1];
        CHECK(word(m, data) == 0x0040f200); // present, DPL 3, writable data; 32-bit
        CHECK(word(m, data + 4) == 0xff);   // the PSP's 256 bytes
        CHECK(m.cpu().memory()[data + 8] == 0);
        CHECK(word(m, data + 0x18) == 0x12345678 && uint16_t(word(m, data + 0x1c)) == 0x17);
        CHECK(uint16_t(word(m, data + 0x20)) == 0x17 && uint16_t(word(m, data + 0x24)) == 0x17);
    }
    // Off, without DOS, they're as they were: not implemented.
    Cpu off(1u << 20);
    off.memory()[0x2000] = 0x0f;
    off.memory()[0x2001] = 0x02;
    off.memory()[0x2002] = 0xc8;
    off.eip = 0x2000;
    off.setStack(0x80000);
    Cpu::RunEnd end = Cpu::RunEnd::kSlice;
    const Error e = off.run(10, end);
    CHECK(e && e.message.find("not implemented") != std::string::npos);
}

// MSCDEX on an image of 2048-byte sectors made here: a primary volume
// descriptor at 16, the set's terminator at 17.
void testMscdex() {
    const Folder f("dos-machine-cd");
    std::vector<uint8_t> image(20 * 2048, 0);
    image[16 * 2048] = 1;
    std::memcpy(image.data() + 16 * 2048 + 1, "CD001", 5);
    image[17 * 2048] = 0xff;
    std::memcpy(image.data() + 17 * 2048 + 1, "CD001", 5);
    std::ofstream(f.root / "disc.iso", std::ios::binary)
        .write(reinterpret_cast<const char *>(image.data()), std::streamsize(image.size()));
    dos::Mscdex cd("D");
    IsoTrack track;
    track.file = f.root / "disc.iso";
    CHECK(!cd.insert('D', track));
    Cpu cpu(2u << 20);
    cd.start(cpu);
    const auto call = [&](uint16_t ax, uint32_t bx = 0, uint32_t cx = 3, uint32_t dx = 0) {
        cpu.reg[Cpu::EAX] = ax;
        cpu.reg[Cpu::EBX] = bx;
        cpu.reg[Cpu::ECX] = cx;
        cpu.reg[Cpu::EDX] = dx;
        cpu.eflags &= ~Cpu::CF;
        return cd.interrupt(cpu, true);
    };
    CHECK(call(0x1500) && uint16_t(cpu.reg[Cpu::EBX]) == 1 && uint16_t(cpu.reg[Cpu::ECX]) == 3);
    CHECK(call(0x150b) && uint16_t(cpu.reg[Cpu::EAX]) != 0 && uint16_t(cpu.reg[Cpu::EBX]) == 0xadad);
    CHECK(call(0x150b, 0, 2) && uint16_t(cpu.reg[Cpu::EAX]) == 0);
    CHECK(call(0x150c) && uint16_t(cpu.reg[Cpu::EBX]) == 0x0215);
    CHECK(call(0x150d, 0x8000) && cpu.memory()[0x8000] == 3);
    CHECK(call(0x1505, 0x9000) && !(cpu.eflags & Cpu::CF) && uint16_t(cpu.reg[Cpu::EAX]) == 1);
    CHECK(std::memcmp(cpu.memory().data() + 0x9001, "CD001", 5) == 0);
    CHECK(call(0x1505, 0x9000, 3, 1) && uint16_t(cpu.reg[Cpu::EAX]) == 0xff);
    CHECK(call(0x1505, 0x9000, 2) && (cpu.eflags & Cpu::CF) && uint16_t(cpu.reg[Cpu::EAX]) == 15);
    CHECK(call(0x1501) && (cpu.eflags & Cpu::CF));
    CHECK(!call(0x1600)); // not MSCDEX's

    // Device requests at 7000h, their blocks at 7100h.
    uint8_t *m = cpu.memory().data();
    const auto request = [&](uint8_t command, std::initializer_list<uint8_t> block) {
        std::memset(m + 0x7000, 0, 0x200);
        m[0x7000] = 0x1b;
        m[0x7002] = command;
        m[0x700e] = 0x00; // the transfer address, 0710h:0000
        m[0x7010] = 0x10;
        m[0x7011] = 0x07;
        std::copy(block.begin(), block.end(), m + 0x7100);
        CHECK(call(0x1510, 0x7000) && !(cpu.eflags & Cpu::CF));
        return uint16_t(m[0x7003] | m[0x7004] << 8);
    };
    CHECK(request(0x03, {0x00}) == 0x0100 && m[0x7101] == 0x00 && m[0x7103] == 0x00 && m[0x7104] == 0xf1);
    CHECK(std::memcmp(m + 0xf100a, "MSCD001 ", 8) == 0);
    CHECK(request(0x03, {0x06}) == 0x0100 && (m[0x7102] & 0x08) == 0); // a disc in it
    CHECK(request(0x03, {0x08}) == 0x0100 && m[0x7101] == 20);
    CHECK(request(0x03, {0x07, 0x00}) == 0x0100 && m[0x7102] == 0x00 && m[0x7103] == 0x08);
    CHECK(request(0x03, {0x09}) == 0x0100 && m[0x7101] == 1);
    CHECK(request(0x03, {0x05}) == 0x8003); // raw drive bytes: not supported
    // Reading sector 16, cooked, to 0710h:0000.
    std::memset(m + 0x7000, 0, 0x30);
    m[0x7000] = 0x1b;
    m[0x7002] = 0x80;
    m[0x7010] = 0x10;
    m[0x7011] = 0x07;
    m[0x7012] = 1;
    m[0x7014] = 16;
    CHECK(call(0x1510, 0x7000) && m[0x7003] == 0x00 && m[0x7004] == 0x01);
    CHECK(std::memcmp(m + 0x7101, "CD001", 5) == 0);
    m[0x7014] = 20; // past the disc's end
    CHECK(call(0x1510, 0x7000) && m[0x7003] == 0x08 && m[0x7004] == 0x80);
    CHECK(call(0x1510, 0x7000, 2) && (cpu.eflags & Cpu::CF) && uint16_t(cpu.reg[Cpu::EAX]) == 15);
}

void testMouse() {
    dos::Mouse mouse;
    Cpu cpu(1u << 20);
    const auto call = [&](uint16_t ax, uint16_t bx = 0, uint16_t cx = 0, uint16_t dx = 0) {
        cpu.reg[Cpu::EAX] = ax;
        cpu.reg[Cpu::EBX] = bx;
        cpu.reg[Cpu::ECX] = cx;
        cpu.reg[Cpu::EDX] = dx;
        CHECK(mouse.interrupt(cpu, false));
    };
    call(0x0000);
    CHECK(uint16_t(cpu.reg[Cpu::EAX]) == 0xffff && uint16_t(cpu.reg[Cpu::EBX]) == 2 && !mouse.visible());
    call(0x0001);
    CHECK(mouse.visible());
    call(0x0002);
    call(0x0001);
    CHECK(mouse.visible());
    call(0x0002);
    call(0x0002);
    call(0x0001);
    CHECK(!mouse.visible()); // hidden twice, shown once
    mouse.move(0.5, 0.5);
    call(0x0003);
    CHECK(uint16_t(cpu.reg[Cpu::ECX]) == 320 && uint16_t(cpu.reg[Cpu::EDX]) == 100);
    call(0x000b); // the motion so far, and none after
    mouse.move(1, 0.5);
    call(0x000b);
    CHECK(int16_t(cpu.reg[Cpu::ECX]) == 319 && int16_t(cpu.reg[Cpu::EDX]) == 0);
    call(0x000b);
    CHECK(uint16_t(cpu.reg[Cpu::ECX]) == 0);
    mouse.setButtons(1);
    mouse.setButtons(0);
    mouse.setButtons(1);
    call(0x0005, 0);
    CHECK(uint16_t(cpu.reg[Cpu::EAX]) == 1 && uint16_t(cpu.reg[Cpu::EBX]) == 2 && uint16_t(cpu.reg[Cpu::ECX]) == 639);
    call(0x0005, 0);
    CHECK(uint16_t(cpu.reg[Cpu::EBX]) == 0);
    call(0x0006, 0);
    CHECK(uint16_t(cpu.reg[Cpu::EBX]) == 1);
    call(0x0007, 0, 100, 200); // a range, which holds it
    call(0x0003);
    CHECK(uint16_t(cpu.reg[Cpu::ECX]) == 200);
    call(0x0004, 0, 50, 20);
    call(0x0003);
    CHECK(uint16_t(cpu.reg[Cpu::ECX]) == 100 && uint16_t(cpu.reg[Cpu::EDX]) == 20);
    call(0x0024);
    CHECK(uint16_t(cpu.reg[Cpu::EBX]) == 0x0805);
    std::vector<uint16_t> unsupported;
    mouse.onUnsupported = [&](uint16_t ax) { unsupported.push_back(ax); };
    call(0x000c);
    CHECK(unsupported == std::vector<uint16_t>{0x000c});
}

// DOS's answers that a game asks first: the time to the hundredth from
// the BIOS's ticks, the drives, the country.
void testDosAnswers() {
    const Folder f("dos-machine-answers");
    Machine::Settings s = settings(f);
    s.drives['D'] = f.root;
    s.cdDrives = "D";
    Machine m(s);
    Cpu &cpu = m.cpu();
    cpu.setSegment(Cpu::kDs, 0, 0);
    const auto call = [&](uint16_t ax, uint32_t bx = 0, uint32_t dx = 0) {
        cpu.reg[Cpu::EAX] = ax;
        cpu.reg[Cpu::EBX] = bx;
        cpu.reg[Cpu::EDX] = dx;
        cpu.eflags &= ~Cpu::CF;
        CHECK(m.dos().interrupt(cpu, 0x21));
        return !(cpu.eflags & Cpu::CF);
    };
    // 2Ch from the ticks at 46Ch: 12:00:00.00, then a tick on.
    const uint32_t noon = 0x1800b0 / 2;
    std::memcpy(cpu.memory().data() + 0x46c, &noon, 4);
    CHECK(call(0x2c00) && uint16_t(cpu.reg[Cpu::ECX]) == 0x0c00 && uint16_t(cpu.reg[Cpu::EDX]) == 0x0000);
    const uint32_t next = noon + 1;
    std::memcpy(cpu.memory().data() + 0x46c, &next, 4);
    CHECK(call(0x2c00) && uint16_t(cpu.reg[Cpu::EDX]) == 0x0005);
    CHECK(call(0x4409, 3) && uint16_t(cpu.reg[Cpu::EDX]) == 0x0000);    // C:, local
    CHECK(call(0x4409, 4) && uint16_t(cpu.reg[Cpu::EDX]) == 0x1000);    // D:, a CD under MSCDEX
    CHECK(!call(0x4409, 5) && uint16_t(cpu.reg[Cpu::EAX]) == 15);       // E:, none
    CHECK(call(0x4408, 4) && uint16_t(cpu.reg[Cpu::EAX]) == 0);         // removable
    CHECK(call(0x3800, 0, 0x8000) && uint16_t(cpu.reg[Cpu::EBX]) == 1); // the United States
    CHECK(cpu.memory()[0x8002] == '$' && cpu.memory()[0x8007] == ',' && cpu.memory()[0x8009] == '.');
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.dos_machine",
                                        {
                                            {"program", [](const std::filesystem::path &) { testProgram(); }},
                                            {"instructions", [](const std::filesystem::path &) { testInstructions(); }},
                                            {"mscdex", [](const std::filesystem::path &) { testMscdex(); }},
                                            {"mouse", [](const std::filesystem::path &) { testMouse(); }},
                                            {"dos answers", [](const std::filesystem::path &) { testDosAnswers(); }},
                                        });
