// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The DOS machine (src/emulation/dos/machine.cpp) with programs built
// here: an LE program loaded and started as DOS/4GW starts one, its PSP,
// environment and files; the processor's LAR, LSL and far pointer loads;
// MSCDEX on a disc image made here; the mouse driver; and DOS's answers
// a game asks first.
//
//   reluva-tests common.unit.dos_machine

#include "audio/sound.h"
#include "audio/wav.h"
#include "emulation/pc/cp437_font.h"
#include "backends/networking/sockets/socket_net.h"
#include "common/text.h"
#include "emulation/dos/machine.h"
#include "emulation/dos/mouse.h"
#include "emulation/dos/mscdex.h"
#include "tests/support/iso_writer.h"
#include "tests/support/le_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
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
    std::vector<std::pair<int16_t, uint32_t>> fixups;     // where in the code, and the data's offset
    std::vector<std::pair<int16_t, uint32_t>> codeFixups; // where, and the code's own offset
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
    Program &at(uint32_t offset) { // the code's own address of offset, as a fixup
        codeFixups.emplace_back(int16_t(code.size()), offset);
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
        for (const auto &[at, offset] : codeFixups) {
            const std::vector<uint8_t> r = test::leFixup(7, at, 1, offset);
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
    // JCXZ and LOOP with the address-size prefix count with CX alone.
    p.mov(Cpu::ECX, 0x10000).mov(Cpu::EAX, 0);
    p.bytes({0x67, 0xe3, 0x05}).mov(Cpu::EAX, 1).store(0x28); // jcxz: taken
    p.mov(Cpu::EAX, 0);
    p.bytes({0xe3, 0x05}).mov(Cpu::EAX, 1).store(0x2c); // jecxz: not
    p.mov(Cpu::ECX, 0x10003).bytes({0x31, 0xdb});       // xor ebx, ebx
    p.bytes({0x43, 0x67, 0xe2, 0xfc});                  // inc ebx; loop with CX
    p.bytes({0x89, 0x1d}).data(0x30).bytes({0x89, 0x0d}).data(0x34);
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
        CHECK(word(m, data + 0x28) == 0 && word(m, data + 0x2c) == 1);
        CHECK(word(m, data + 0x30) == 3 && word(m, data + 0x34) == 0x10000);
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

    // A folder for a disc, its volume made up: the label and size a game
    // reads from its primary descriptor, the set ended at 17.
    dos::Mscdex folder("D");
    folder.insertVolume('D', "A_LABEL", 1234);
    Cpu other(2u << 20);
    folder.start(other);
    other.reg[Cpu::EAX] = 0x1505;
    other.reg[Cpu::EBX] = 0x9000;
    other.reg[Cpu::ECX] = 3;
    other.reg[Cpu::EDX] = 0;
    other.eflags &= ~Cpu::CF;
    CHECK(folder.interrupt(other, true) && !(other.eflags & Cpu::CF));
    const uint8_t *pvd = other.memory().data() + 0x9000;
    CHECK(pvd[0] == 1 && std::memcmp(pvd + 1, "CD001", 5) == 0 && std::memcmp(pvd + 40, "A_LABEL ", 8) == 0);
    CHECK(pvd[80] == 0xd2 && pvd[81] == 0x04 && pvd[87] == 0xd2 && pvd[86] == 0x04); // both ends
    CHECK(pvd[128] == 0x00 && pvd[129] == 0x08 && pvd[881] == 1);
    other.reg[Cpu::EAX] = 0x1505;
    other.reg[Cpu::EDX] = 1;
    CHECK(folder.interrupt(other, true) && uint16_t(other.reg[Cpu::EAX]) == 0xff);
}

// A disc of a data track and two audio tracks, in one BINARY file as a
// cue sheet gives them: the data's 20 raw sectors, the audio's 10 with a
// left channel counting up and a right counting down, then 5 of 1000 and
// 2000.
void writeAudioDisc(const std::filesystem::path &folder) {
    std::vector<uint8_t> bin(35 * 2352, 0);
    bin[16 * 2352 + 16] = 1;
    std::memcpy(bin.data() + 16 * 2352 + 17, "CD001", 5);
    const auto sample = [&](uint32_t frame, int16_t left, int16_t right) {
        std::memcpy(bin.data() + 20 * 2352 + frame * 4, &left, 2);
        std::memcpy(bin.data() + 20 * 2352 + frame * 4 + 2, &right, 2);
    };
    for (uint32_t i = 0; i < 10 * 588; ++i)
        sample(i, int16_t(i), int16_t(-int32_t(i)));
    for (uint32_t i = 10 * 588; i < 15 * 588; ++i)
        sample(i, 1000, 2000);
    std::ofstream(folder / "disc.bin", std::ios::binary)
        .write(reinterpret_cast<const char *>(bin.data()), std::streamsize(bin.size()));
    std::ofstream(folder / "disc.cue") << "FILE \"disc.bin\" BINARY\n"
                                          "  TRACK 01 MODE1/2352\n    INDEX 01 00:00:00\n"
                                          "  TRACK 02 AUDIO\n    INDEX 01 00:00:20\n"
                                          "  TRACK 03 AUDIO\n    INDEX 01 00:00:30\n";
}

// The disc's audio as a game plays it through 1510h: its tracks, a play
// from track 2 on the machine's time, the Q channel's place, a pause and
// resume, the channels' volumes and inputs, the play's end.
void testCdAudio() {
    const Folder f("dos-machine-cd-audio");
    writeAudioDisc(f.root);
    dos::Mscdex cd("D");
    uint64_t cycles = 0;
    cd.clock = [&] { return cycles; };
    CHECK(!cd.insertImage('D', f.root / "disc.cue"));
    Cpu cpu(2u << 20);
    cd.start(cpu);
    uint8_t *m = cpu.memory().data();
    const auto request = [&](uint8_t command, std::initializer_list<uint8_t> block,
                             std::initializer_list<uint8_t> header = {}) {
        std::memset(m + 0x7000, 0, 0x200);
        m[0x7000] = 0x1b;
        m[0x7002] = command;
        std::copy(header.begin(), header.end(), m + 0x700d);
        if (command == 0x03 || command == 0x0c) {
            m[0x700e] = 0x00; // the block at 0710h:0000
            m[0x7010] = 0x10;
            m[0x7011] = 0x07;
        }
        std::copy(block.begin(), block.end(), m + 0x7100);
        cpu.reg[Cpu::EAX] = 0x1510;
        cpu.reg[Cpu::EBX] = 0x7000;
        cpu.reg[Cpu::ECX] = 3;
        CHECK(cd.interrupt(cpu, true));
        return uint16_t(m[0x7003] | m[0x7004] << 8);
    };
    const auto at = [&](uint32_t sector) {
        return uint32_t(((sector + 150) / 4500) << 16 | ((sector + 150) / 75 % 60) << 8 | (sector + 150) % 75);
    };
    const auto dword = [&](uint32_t address) {
        return uint32_t(m[address] | m[address + 1] << 8 | m[address + 2] << 16 | m[address + 3] << 24);
    };
    // The tracks: 1 to 3, the lead-out after 35 sectors; 2's start and kind.
    CHECK(request(0x03, {0x0a}) == 0x0100 && m[0x7101] == 1 && m[0x7102] == 3 && dword(0x7103) == at(35));
    CHECK(request(0x03, {0x0b, 2}) == 0x0100 && dword(0x7102) == at(20) && m[0x7106] == 0x00);
    CHECK(request(0x03, {0x0b, 1}) == 0x0100 && m[0x7106] == 0x40);
    CHECK(request(0x03, {0x0b, 4}) == 0x8008);
    CHECK(request(0x03, {0x06}) == 0x0100 && (dword(0x7101) & 0x0310) == 0x0310); // plays audio, Red Book
    // Sector 16 from the data track's raw sectors.
    std::memset(m + 0x7000, 0, 0x30);
    m[0x7000] = 0x1b;
    m[0x7002] = 0x80;
    m[0x7010] = 0x10;
    m[0x7011] = 0x07;
    m[0x7012] = 1;
    m[0x7014] = 16;
    cpu.reg[Cpu::EAX] = 0x1510;
    cpu.reg[Cpu::EBX] = 0x7000;
    CHECK(cd.interrupt(cpu, true) && m[0x7004] == 0x01 && std::memcmp(m + 0x7101, "CD001", 5) == 0);

    // Track 2 from its start, by Red Book address, for 10 sectors.
    cycles = 1000;
    const uint32_t start = at(20);
    CHECK(request(0x84, {}, {1, uint8_t(start), uint8_t(start >> 8), uint8_t(start >> 16), 0, 10, 0, 0, 0}) == 0x0300);
    CHECK(cd.playing());
    const uint64_t from = 1000 * 44100 / pc::kClockRate;
    std::vector<int32_t> mix(200 * 2, 0);
    cd.addAudio(from, mix.data(), 200);
    CHECK(mix[0] == 0 && mix[1] == 0 && mix[2] == 1 && mix[3] == -1 && mix[398] == 199 && mix[399] == -199);
    // A second and a third in: sector 20 + 75 * 4 / 3... the Q channel's place in its track and on the disc.
    cycles = 1000 + pc::kClockRate / 15; // 5 frames, a sector each
    CHECK(request(0x03, {0x0c}) == 0x0300 && m[0x7101] == 0x01 && m[0x7102] == 2 && m[0x7106] == 5);
    CHECK(m[0x7108] == 0 && m[0x7109] == 2 && m[0x710a] == 25); // 20 + 5 + 150 frames: 00:02:25
    CHECK(request(0x03, {0x01, 0}) == 0x0300 && dword(0x7102) == 25);
    // Stopped: paused there, silent after; resumed from it.
    CHECK(request(0x85, {}) == 0x0100 && !cd.playing());
    CHECK(request(0x03, {0x0f}) == 0x0100 && m[0x7101] == 1 && dword(0x7103) == at(25) && dword(0x7107) == at(30));
    std::fill(mix.begin(), mix.end(), 0);
    const uint64_t paused = cycles * 44100 / pc::kClockRate;
    cd.addAudio(paused, mix.data(), 200);
    CHECK(std::all_of(mix.begin(), mix.end(), [](int32_t s) { return s == 0; }));
    cycles += pc::kClockRate;
    CHECK(request(0x88, {}) == 0x0300 && cd.playing());
    cd.addAudio(cycles * 44100 / pc::kClockRate, mix.data(), 1);
    CHECK(mix[0] == 5 * 588 && mix[1] == -5 * 588);
    // The outputs swapped, the right at half volume; then track 3's level.
    CHECK(request(0x0c, {0x03, 1, 0xff, 0, 0x80, 2, 0, 3, 0}) == 0x0300);
    CHECK(request(0x03, {0x04}) == 0x0300 && m[0x7101] == 1 && m[0x7104] == 0x80);
    std::fill(mix.begin(), mix.end(), 0);
    cd.addAudio(cycles * 44100 / pc::kClockRate, mix.data(), 1);
    CHECK(mix[0] == -5 * 588 && mix[1] == 5 * 588 * 0x80 / 255);
    // The play ends after its 10 sectors: 5 played, 5 more.
    cycles += pc::kClockRate * 5 / 75 + pc::kClockRate / 100;
    CHECK(!cd.playing() && request(0x03, {0x0f}) == 0x0100 && m[0x7101] == 0);
    // Track 3 by HSG address: its level, then the stop that forgets.
    request(0x0c, {0x03, 0, 0xff, 1, 0xff, 2, 0, 3, 0});
    CHECK(request(0x84, {}, {0, 30, 0, 0, 0, 5, 0, 0, 0}) == 0x0300);
    std::fill(mix.begin(), mix.end(), 0);
    cd.addAudio(cycles * 44100 / pc::kClockRate + 10, mix.data(), 1);
    CHECK(mix[0] == 1000 && mix[1] == 2000);
    CHECK(request(0x85, {}) == 0x0100 && request(0x85, {}) == 0x0100 && request(0x88, {}) == 0x800c);
    CHECK(request(0x84, {}, {0, 40, 0, 0, 0, 1, 0, 0, 0}) == 0x8008); // past the lead-out
}

void writeProgram(const Folder &f, const std::string &name, const std::vector<uint8_t> &file);

// A DJGPP program: a stub of one block, its information as stubedit
// leaves it, then a COFF image of .text, .data and .bss.
std::vector<uint8_t> djgpp(const std::vector<uint8_t> &text, const std::vector<uint8_t> &data) {
    std::vector<uint8_t> f(0x200, 0);
    const auto put16 = [&](size_t at, uint32_t v) {
        f[at] = uint8_t(v);
        f[at + 1] = uint8_t(v >> 8);
    };
    const auto put32 = [&](size_t at, uint32_t v) {
        put16(at, v);
        put16(at + 2, v >> 16);
    };
    f[0] = 'M';
    f[1] = 'Z';
    put16(4, 1); // one block of 512, the last one whole
    put16(8, 2); // a header of 32 bytes, the information after it
    std::memcpy(f.data() + 0x20, "go32stub, v 2.02", 16);
    f[0x30] = 0x54;
    put32(0x34, 0x40000); // the stack's least
    put16(0x40, 0x4000);  // the transfer buffer's 16 KB
    std::memcpy(f.data() + 0x64, "CWSDPMI.EXE", 11);
    const size_t coff = f.size();
    f.resize(coff + 0xa8 + 0x1000 + 0x1000, 0);
    put16(coff, 0x14c);
    put16(coff + 2, 3);
    put16(coff + 16, 28);
    put16(coff + 18, 0x10f);
    put16(coff + 20, 0x10b);
    put32(coff + 20 + 16, 0x10a8); // the entry
    const auto section = [&](int i, const char *name, uint32_t address, uint32_t size, uint32_t at, uint32_t flags) {
        const size_t h = coff + 48 + size_t(i) * 40;
        std::memcpy(f.data() + h, name, std::strlen(name));
        put32(h + 8, address);
        put32(h + 12, address);
        put32(h + 16, size);
        put32(h + 20, at);
        put32(h + 36, flags);
    };
    section(0, ".text", 0x10a8, 0xf58, 0xa8, 0x20);
    section(1, ".data", 0x2000, 0x1000, 0x1000, 0x40);
    section(2, ".bss", 0x3000, 0x1000, 0, 0x80);
    std::copy(text.begin(), text.end(), f.begin() + long(coff + 0xa8));
    std::copy(data.begin(), data.end(), f.begin() + long(coff + 0x1000));
    return f;
}

// A DJGPP program started as its stub leaves one: its addresses from its
// block's base, FS the stub's information, the PSP and environment from
// it, and its exit as DJGPP's is: 16-bit code copied to the transfer
// buffer and run from the stub's own code selector.
void testDjgppProgram() {
    const Folder f("dos-machine-djgpp");
    const std::vector<uint8_t> text = {
        0xc7, 0x05, 0x00, 0x20, 0x00, 0x00, 0x44, 0x33, 0x22, 0x11, // mov dword [2000h], 11223344h
        0x64, 0x0f, 0xb7, 0x05, 0x26, 0,    0,    0,                // movzx eax, word fs:[26h], the PSP
        0x8e, 0xc0,                                                 // mov es, ax
        0x26, 0x0f, 0xb6, 0x05, 0x80, 0,    0,    0,                // movzx eax, byte es:[80h], the tail's length
        0xa3, 0x04, 0x20, 0,    0,                                  // mov [2004h], eax
        0x64, 0x0f, 0xb7, 0x05, 0x2a, 0,    0,    0,                // movzx eax, word fs:[2Ah], the environment's size
        0xa3, 0x08, 0x20, 0,    0,                                  // mov [2008h], eax
        0xc7, 0x05, 0x0c, 0x20, 0,    0,    0,    0,    0,    0,    // mov dword [200Ch], 0: bss
        0x64, 0x0f, 0xb7, 0x05, 0x22, 0,    0,    0,                // movzx eax, word fs:[22h], the stub's data
        0x8e, 0xc0,                                                 // mov es, ax
        0xbe, 0x30, 0x20, 0,    0,                                  // mov esi, 2030h
        0x31, 0xff,                                                 // xor edi, edi
        0xb9, 0x20, 0,    0,    0,                                  // mov ecx, 32
        0xf3, 0xa4,                                                 // rep movsb
        0x64, 0x0f, 0xb7, 0x05, 0x28, 0,    0,    0,                // movzx eax, word fs:[28h], the stub's code
        0xa3, 0x24, 0x20, 0,    0,                                  // mov [2024h], eax
        0xff, 0x2d, 0x20, 0x20, 0,    0,                            // jmp far [2020h]
    };
    std::vector<uint8_t> data(0x60, 0);
    // In 16-bit code: 16-bit operands, addresses, pushes and a near call.
    const uint8_t exit[] = {
        0xb8, 0x05, 0x4c,       // mov ax, 4C05h
        0xa3, 0x10, 0x00,       // mov [10h], ax
        0x8b, 0x1e, 0x10, 0x00, // mov bx, [10h]
        0x89, 0x1e, 0x12, 0x00, // mov [12h], bx
        0x50, 0x59,             // push ax; pop cx
        0x89, 0x0e, 0x14, 0x00, // mov [14h], cx
        0xe8, 0x02, 0x00,       // call to the ret
        0xeb, 0x02,             // jmp over it
        0xc3, 0x90,             // ret
        0xcd, 0x21,             // int 21h
    };
    std::copy(std::begin(exit), std::end(exit), data.begin() + 0x30);
    writeProgram(f, "game.exe", djgpp(text, data));

    Machine m(settings(f));
    CHECK(!m.load());
    CHECK(!m.run(pc::kClockRate));
    CHECK(m.ended() && m.dos().exitCode() == 5);
    const uint32_t block = m.objects()[0];
    CHECK(block == 0x110000);
    const uint8_t *memory = m.cpu().memory().data();
    CHECK(word(m, block + 0x2000) == 0x11223344);
    CHECK(word(m, block + 0x2004) == 3);          // " -x"
    CHECK(word(m, block + 0x2008) == 9 + 3 + 17); // "RELUVA=1", the count, the path
    CHECK(memory[block + 0x10a8] == 0xc7);
    // The 16-bit code's stores, through DS, the program's block.
    CHECK(word(m, block + 0x10) == 0x4c054c05u && (word(m, block + 0x14) & 0xffff) == 0x4c05);
    // A program that's none of LE, COFF and P3 says so.
    Machine::Settings other = settings(f);
    f.put("c/game/text.exe", "MZ, but no more");
    other.program = "C:\\GAME\\TEXT.EXE";
    const Error e = Machine(other).load();
    CHECK(e && e.message.find("nor a Phar Lap or DJGPP program") != std::string::npos);
}

// The network's devices, only when asked for: COM1's UART at 3F8h with
// its base in the BIOS's data area and its count in the equipment word,
// no carrier while nothing is at the cable's far end; and IPX, found by
// 2Fh's 7A00h through DPMI's 0300h.
void testNetwork() {
    const Folder f("dos-machine-network");
    Program p;
    p.bytes({0x0f, 0xb7, 0x05}).imm32(0x400).store(0x100);                  // movzx eax, word [400h]
    p.bytes({0x0f, 0xb7, 0x05}).imm32(0x410).store(0x104);                  // movzx eax, word [410h]
    p.bytes({0x66, 0xba, 0xfe, 0x03, 0xec, 0x0f, 0xb6, 0xc0}).store(0x108); // in al, 3FEh: the modem status
    p.bytes({0x1e, 0x07});                                                  // push ds; pop es
    p.mov(Cpu::EAX, 0x0300).mov(Cpu::EBX, 0x2f).movData(Cpu::EDI, 0x200).intn(0x31);
    p.mov(Cpu::EAX, 0x4c00).intn(0x21);
    std::vector<uint8_t> d(0x300, 0);
    d[0x21c] = 0x00; // the structure's EAX: 7A00h
    d[0x21d] = 0x7a;
    writeProgram(f, "game.exe", p.le(d));
    const auto run = [&](bool network) {
        Machine::Settings s = settings(f);
        if (network) {
            s.sockets = net::systemSockets();
            s.ipx = true;
            s.serial[0] = "listen:0";
            s.netAddress = 0x7f000001;
        }
        auto m = std::make_unique<Machine>(s);
        CHECK(!m->load());
        CHECK(!m->run(pc::kClockRate / 4));
        CHECK(m->ended() && m->dos().exitCode() == 0);
        return m;
    };
    const auto m = run(true);
    const uint32_t data = m->objects()[1];
    CHECK(word(*m, data + 0x100) == 0x3f8 && (word(*m, data + 0x104) >> 9 & 7) == 1);
    CHECK(word(*m, data + 0x108) == 0 && m->serialPort(0) && !m->serialPort(1));
    CHECK((word(*m, data + 0x21c) & 0xff) == 0xff && (word(*m, data + 0x222) & 0xffff) == dos::Ipx::kEntrySegment);
    CHECK((word(*m, data + 0x200) & 0xffff) == dos::Ipx::kEntryOffset && m->ipx());
    // Not asked for: neither is there, as before.
    const auto none = run(false);
    const uint32_t noData = none->objects()[1];
    CHECK(word(*none, noData + 0x100) == 0 && word(*none, noData + 0x108) == 0xff);
    CHECK((word(*none, noData + 0x21c) & 0xffff) == 0x7a00 && !none->ipx() && !none->serialPort(0));
}

// 52h's list of lists: its system file table, an entry for each handle
// open, and the PSP's job file table leading to them.
void testFileTable() {
    const Folder f("dos-machine-sft");
    f.put("c/game/data.txt", "the game's data");
    Program p;
    p.mov(Cpu::EAX, 0x3d00).movData(Cpu::EDX, 0x20).intn(0x21); // open DATA.TXT
    p.store(0x100);
    p.mov(Cpu::EAX, 0x5200).intn(0x21);
    p.bytes({0x26, 0x8b, 0x43, 0x04}).store(0x104); // mov eax, es:[ebx + 4], the first table
    p.bytes({0x89, 0xd8}).store(0x108);             // mov eax, ebx
    p.mov(Cpu::EAX, 0x4c00).intn(0x21);
    std::vector<uint8_t> d(0x200, 0);
    std::memcpy(d.data() + 0x20, "DATA.TXT", 8);
    writeProgram(f, "game.exe", p.le(d));

    Machine m(settings(f));
    CHECK(!m.load());
    CHECK(!m.run(pc::kClockRate));
    CHECK(m.ended() && m.dos().exitCode() == 0);
    const uint32_t data = m.objects()[1];
    const uint32_t handle = word(m, data + 0x100) & 0xffff;
    CHECK(handle == 5);
    const uint32_t pointer = word(m, data + 0x104);
    const uint32_t table = (pointer >> 16) * 16 + (pointer & 0xffff);
    const uint8_t *memory = m.cpu().memory().data();
    CHECK(word(m, data + 0x108) != 0 && table != 0);
    CHECK(word(m, table) == 0xffffffffu && (word(m, table + 4) & 0xffff) == 20);
    const uint32_t entry = table + 6 + handle * 0x3b;
    CHECK((word(m, entry) & 0xffff) == 1);
    CHECK(word(m, entry + 0x11) == 15); // its size
    CHECK(std::string(reinterpret_cast<const char *>(memory) + entry + 0x20, 11) == "DATA    TXT");
    CHECK((word(m, entry + 0x05) & 0x80) == 0 && (word(m, table + 6 + 0x05) & 0x80)); // a file; CON a device
    // The PSP's job file table: the handle's entry, and FFh for one closed.
    const uint32_t psp = 0x10800;
    CHECK(memory[psp + 0x18 + handle] == handle && memory[psp + 0x18 + 6] == 0xff);
    CHECK((word(m, psp + 0x32) & 0xffff) == 20 && word(m, psp + 0x34) == (psp >> 4 << 16 | 0x18));
}

void writeProgram(const Folder &f, const std::string &name, const std::vector<uint8_t> &file) {
    std::ofstream(f.root / "c/game" / name, std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
}

// EXEC of the block at `block`: `name` and the tail at `tail`, in the
// data object, as DOS/4GW takes it: a selector and a 16:32 pointer.
void exec(Program &p, uint32_t name, uint32_t block, uint32_t tail) {
    p.movData(Cpu::EAX, tail).store(block + 2);
    p.bytes({0x8c, 0x1d}).data(block + 6);                 // mov [block + 6], ds
    p.bytes({0x66, 0xc7, 0x05}).data(block).bytes({0, 0}); // the caller's environment
    p.bytes({0x1e, 0x07});                                 // push ds; pop es
    p.mov(Cpu::EAX, 0x4b00).movData(Cpu::EDX, name).movData(Cpu::EBX, block).intn(0x21);
}

constexpr uint32_t kParentData = 0x111000; // the parent's data object, as the machine places it

// A parent that runs a child twice, by its name and through DOS4GW.EXE
// with the child first in its tail, and asks 4Dh how each ended. The
// child counts its runs, keeps its tail's length, hooks a vector, takes
// memory and leaves a file open, all undone at its end.
void testChildPrograms() {
    const Folder f("dos-machine-child");
    f.put("c/game/data.txt", "the game's data");
    f.put("c/game/dos4gw.exe", "MZ, the extender itself: not an LE program");
    Program child;
    child.bytes({0xff, 0x05}).imm32(kParentData + 0x100); // inc dword [runs]
    child.bytes({0x26, 0xa0}).imm32(0x80);                // mov al, es:[80h]: the tail's length
    child.bytes({0xa2}).imm32(kParentData + 0x108);
    child.mov(Cpu::EAX, 0x0205).mov(Cpu::EBX, 0x60).bytes({0x8c, 0xc9}).mov(Cpu::EDX, 0x1234).intn(0x31);
    child.mov(Cpu::EAX, 0x0501).mov(Cpu::EBX, 1).mov(Cpu::ECX, 0).intn(0x31);
    child.mov(Cpu::EAX, 0x3d00).movData(Cpu::EDX, 0x20).intn(0x21);
    child.mov(Cpu::EAX, 0x4c07).intn(0x21);
    std::vector<uint8_t> childData(0x100, 0);
    std::memcpy(childData.data() + 0x20, "DATA.TXT", 8);
    writeProgram(f, "child.exe", child.le(childData));

    Program parent;
    exec(parent, 0x20, 0x40, 0x60);
    parent.bytes({0x9c, 0x58}).store(0x80); // pushfd; pop eax: CF
    parent.mov(Cpu::EAX, 0x4d00).intn(0x21).store(0x84);
    exec(parent, 0x30, 0x50, 0x70);
    parent.mov(Cpu::EAX, 0x4d00).intn(0x21).store(0x88);
    parent.mov(Cpu::EAX, 0x4d00).intn(0x21).store(0x8c); // read once
    parent.mov(Cpu::EAX, 0x4c00).intn(0x21);
    std::vector<uint8_t> d(0x200, 0);
    std::memcpy(d.data() + 0x20, "CHILD.EXE", 9);
    std::memcpy(d.data() + 0x30, "DOS4GW.EXE", 10);
    std::memcpy(d.data() + 0x60, "\x05 -abc\r", 7);
    std::memcpy(d.data() + 0x70, "\x0a CHILD -ab\r", 12);
    writeProgram(f, "game.exe", parent.le(d));

    Machine m(settings(f));
    CHECK(!m.load());
    const dos::Dpmi::Client before = m.dpmi().client();
    CHECK(!m.run(pc::kClockRate));
    CHECK(m.ended() && m.dos().exitCode() == 0 && m.programs() == 1);
    CHECK(word(m, kParentData + 0x100) == 2);
    CHECK(m.cpu().memory()[kParentData + 0x108] == 4); // " -ab", after the child's name
    CHECK(!(word(m, kParentData + 0x80) & Cpu::CF));
    CHECK((word(m, kParentData + 0x84) & 0xffff) == 0x0007 && (word(m, kParentData + 0x88) & 0xffff) == 0x0007);
    CHECK((word(m, kParentData + 0x8c) & 0xffff) == 0);
    const dos::Dpmi::Client after = m.dpmi().client();
    CHECK(after.vectors[0x60] == before.vectors[0x60] && after.linear == before.linear);
    CHECK(after.conventional == before.conventional && m.files().handles().empty());
    CHECK(m.crashReport().empty());
}

// A child an exception ends: its parent goes on, told by 4Dh, and the
// crash report says where; a program not found is error 2.
void testChildCrash() {
    const Folder f("dos-machine-crash");
    Program child;
    child.bytes({0x90, 0x90}).bytes({0xa1}).imm32(0x7ffffff0); // mov eax, [past the memory]
    writeProgram(f, "child.exe", child.le({}));
    Program parent;
    exec(parent, 0x30, 0x50, 0x70); // not there
    parent.store(0x90);
    exec(parent, 0x20, 0x40, 0x60);
    parent.mov(Cpu::EAX, 0x4d00).intn(0x21).store(0x84);
    parent.mov(Cpu::EAX, 0x4c03).intn(0x21);
    std::vector<uint8_t> d(0x200, 0);
    std::memcpy(d.data() + 0x20, "CHILD.EXE", 9);
    std::memcpy(d.data() + 0x30, "NOWHERE.EXE", 11);
    std::memcpy(d.data() + 0x60, "\x00\r", 2);
    std::memcpy(d.data() + 0x70, "\x00\r", 2);
    writeProgram(f, "game.exe", parent.le(d));

    Machine m(settings(f));
    CHECK(!m.load());
    CHECK(!m.run(pc::kClockRate));
    CHECK(m.dos().exitCode() == 3 && m.programs() == 1);
    CHECK((word(m, kParentData + 0x90) & 0xffff) == 2);
    CHECK((word(m, kParentData + 0x84) & 0xffff) == 0x00ff);
    const std::string &r = m.crashReport();
    CHECK(r.find("C:\\GAME\\CHILD.EXE, run by C:\\GAME\\GAME.EXE") != std::string::npos);
    CHECK(r.find("Exception 0Eh, page fault") != std::string::npos);
    CHECK(r.find(", object 1 + 00000002") != std::string::npos);
    CHECK(r.find("Code: A1 F0 FF FF 7F") != std::string::npos);
}

// BOUND: an index within its bounds goes on; one past them is exception
// 5, which ends a program with no handler for it, with its report.
void testBound() {
    const Folder f("dos-machine-bound");
    Program p;
    p.mov(Cpu::EAX, 3).bytes({0x62, 0x05}).data(0); // bound eax, [d]: 0 to 3
    p.mov(Cpu::EAX, 1).store(0x10);
    p.mov(Cpu::EAX, 4).bytes({0x62, 0x05}).data(0);
    p.mov(Cpu::EAX, 0x4c00).intn(0x21);
    std::vector<uint8_t> d(0x20, 0);
    d[4] = 3;
    writeProgram(f, "game.exe", p.le(d));
    Machine m(settings(f));
    CHECK(!m.load());
    CHECK(m.run(pc::kClockRate)); // the run ends with the fault
    CHECK(word(m, kParentData + 0x10) == 1 && !m.dos().exitCode());
    CHECK(m.crashReport().find("Exception 05h, BOUND range exceeded") != std::string::npos);
    CHECK(m.crashReport().find("EAX=00000004") != std::string::npos);
}

// A folder for a disc's audio, its music ripped as track02.wav at
// 22 kHz: track 2 after the folder's made-up data track, as long as
// the file, played at the disc's rate from the nearest of its samples.
void testRippedTracks() {
    const Folder f("dos-machine-ripped");
    audio::Sound sound;
    sound.rate = 22050;
    sound.channels = 2;
    for (int i = 0; i < 22050; ++i) { // a second
        sound.samples.push_back(int16_t(i));
        sound.samples.push_back(int16_t(-i));
    }
    const std::vector<uint8_t> wav = audio::encodePcmWav(sound);
    stdfs::create_directories(f.root / "music");
    Program p;
    p.mov(Cpu::EAX, 0x4c00).intn(0x21);
    const std::vector<uint8_t> file = p.le(std::vector<uint8_t>(16, 0));
    std::ofstream(f.root / "c/game/game.exe", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    std::ofstream(f.root / "music" / "track02.wav", std::ios::binary)
        .write(reinterpret_cast<const char *>(wav.data()), std::streamsize(wav.size()));
    Machine::Settings s = settings(f);
    s.drives['D'] = f.root / "music";
    s.cdDrives = "D";
    s.labels['D'] = "MUSIC";
    s.discs['D'] = f.root / "music";
    Machine m(s);
    CHECK(!m.load());
    Cpu &cpu = m.cpu();
    uint8_t *mem = cpu.memory().data();
    const auto request = [&](uint8_t command, std::initializer_list<uint8_t> block,
                             std::initializer_list<uint8_t> header = {}) {
        std::memset(mem + 0x7000, 0, 0x200);
        mem[0x7000] = 0x1b;
        mem[0x7002] = command;
        std::copy(header.begin(), header.end(), mem + 0x700d);
        if (command == 0x03) { // the block at 0710h:0000
            mem[0x7010] = 0x10;
            mem[0x7011] = 0x07;
        }
        std::copy(block.begin(), block.end(), mem + 0x7100);
        cpu.reg[Cpu::EAX] = 0x1510;
        cpu.reg[Cpu::EBX] = 0x7000;
        cpu.reg[Cpu::ECX] = 3;
        cpu.setSegment(Cpu::kEs, 0, 0); // as a real-mode call's
        CHECK(m.mscdex().interrupt(cpu, true));
        return uint16_t(mem[0x7003] | mem[0x7004] << 8);
    };
    CHECK(request(0x03, {0x0a}) == 0x0100 && mem[0x7101] == 1 && mem[0x7102] == 2);
    CHECK(request(0x03, {0x0b, 2}) == 0x0100 && mem[0x7106] == 0x00);
    const uint32_t start = mem[0x7102] + mem[0x7103] * 75u + mem[0x7104] * 4500u - 150; // as HSG
    CHECK(request(0x03, {0x08}) == 0x0100 && start == uint32_t(mem[0x7101] | mem[0x7102] << 8) && start > 32);
    CHECK(request(0x84, {}, {0, uint8_t(start), 0, 0, 0, 75, 0, 0, 0}) == 0x0300);
    std::vector<int32_t> mix(8, 0);
    m.mscdex().addAudio(0, mix.data(), 4);
    CHECK(mix[0] == 0 && mix[1] == 0 && mix[2] == 0 && mix[4] == 1 && mix[5] == -1 && mix[6] == 1);
    CHECK(request(0x03, {0x0a}) == 0x0300); // the lead-out a second on
    CHECK(mem[0x7103] + mem[0x7104] * 75u + mem[0x7105] * 4500u - 150 == start + 75);
}

// From a program, a disc's audio in the machine's sound: 1510h's play
// from protected mode, and the track's samples in what the machine makes.
// A CD drive given only its disc's image: its files the image's, read off
// it as the program opens them, laid out under the writes.
void testDiscFiles() {
    const Folder f("dos-machine-disc-files");
    std::vector<uint8_t> level(5000);
    for (size_t i = 0; i < level.size(); ++i)
        level[i] = uint8_t(i * 7);
    const std::vector<uint8_t> iso =
        test::makeIsoImage({{"DATA/LEVEL.DAT", level}, {"README.TXT", {'h', 'i'}}}, "GAMECD");
    std::ofstream(f.root / "disc.iso", std::ios::binary)
        .write(reinterpret_cast<const char *>(iso.data()), std::streamsize(iso.size()));
    Program p;
    p.mov(Cpu::EAX, 0x3d00).movData(Cpu::EDX, 0x20).intn(0x21); // open D:\DATA\LEVEL.DAT
    p.bytes({0x89, 0xc3});                                      // mov ebx, eax
    p.mov(Cpu::EAX, 0x3f00).mov(Cpu::ECX, 64).movData(Cpu::EDX, 0x100).intn(0x21);
    p.store(4);
    p.mov(Cpu::EAX, 0x4c00).intn(0x21);
    std::vector<uint8_t> d(0x200, 0);
    std::memcpy(d.data() + 0x20, "D:\\DATA\\LEVEL.DAT", 17);
    const std::vector<uint8_t> file = p.le(d);
    std::ofstream(f.root / "c/game/game.exe", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    Machine::Settings s = settings(f);
    s.cdDrives = "D";
    s.discs['D'] = f.root / "disc.iso";
    Machine m(s);
    CHECK(!m.load());
    CHECK(!m.run(pc::kClockRate / 10));
    CHECK(m.ended());
    const uint32_t data = m.objects()[1];
    CHECK(word(m, data + 4) == 64);
    CHECK(std::equal(level.begin(), level.begin() + 64, m.cpu().memory().begin() + data + 0x100));
    const stdfs::path laidOut = f.root / "writes/discs/D/files";
    CHECK(stdfs::file_size(laidOut / "README.TXT") == 2 && stdfs::file_size(laidOut / "DATA/LEVEL.DAT") == 5000);
    CHECK(m.mscdex().hasDisc('D'));
}

void testCdAudioMachine() {
    const Folder f("dos-machine-cd-sound");
    writeAudioDisc(f.root);
    Program p;
    p.bytes({0x1e, 0x07});                                                       // push ds; pop es
    p.mov(Cpu::EAX, 0x1510).mov(Cpu::ECX, 3).movData(Cpu::EBX, 0x40).intn(0x2f); // play, the request at 40h
    p.bytes({0xeb, 0xfe});                                                       // and wait: jmp $
    std::vector<uint8_t> d(0x100, 0);
    d[0x40] = 0x1b;
    d[0x42] = 0x84;
    d[0x4e] = 25; // from sector 25, 8 of them: 107 ms
    d[0x52] = 8;
    const std::vector<uint8_t> file = p.le(d);
    std::ofstream(f.root / "c/game/game.exe", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    Machine::Settings s = settings(f);
    s.drives['D'] = f.root;
    s.cdDrives = "D";
    s.discs['D'] = f.root / "disc.cue";
    Machine m(s);
    CHECK(!m.load());
    CHECK(!m.run(pc::kClockRate / 10));
    std::vector<int16_t> sound;
    m.takeSound(sound);
    // The first sample that sounds is 25's first: its left 5 sectors into track 2.
    const auto first = std::find_if(sound.begin(), sound.end(), [](int16_t v) { return v != 0; });
    CHECK(first != sound.end() && *first == 5 * 588 && (first - sound.begin()) % 2 == 0);
    CHECK(first != sound.end() && first + 1 != sound.end() && first[1] == -5 * 588 && first[2] == 5 * 588 + 1);
    CHECK(m.mscdex().playing());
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
    call(0x0018);
    CHECK(unsupported == std::vector<uint16_t>{0x0018});

    // The host's pointer where the program's own is: on the screen, at the
    // scale its range across gives, as Fable's play on 640 by 480, four
    // units to a pixel; and a range larger than the screen there, as its
    // title menu's 0 to 1023 down, across all of it.
    call(0x0000);
    mouse.setScreen(640, 480);
    call(0x0007, 0, 0, 2559);
    call(0x0008, 0, 160, 1759);
    mouse.move(0.5, 0.7875);
    call(0x0003);
    CHECK(uint16_t(cpu.reg[Cpu::ECX]) == 1280 && uint16_t(cpu.reg[Cpu::EDX]) == 1511);
    mouse.move(0.5, 0);
    call(0x0003);
    CHECK(uint16_t(cpu.reg[Cpu::EDX]) == 160); // above the picture: its top
    call(0x0007, 0, 0, 511);
    call(0x0008, 0, 0, 1023);
    mouse.move(1, 0.5);
    call(0x0003);
    CHECK(uint16_t(cpu.reg[Cpu::ECX]) == 511 && uint16_t(cpu.reg[Cpu::EDX]) == 512);
    // A range smaller than the screen, across all of it too: the driver's
    // own from its reset at 640 by 200, on Links LS's 800 by 600 after.
    mouse.setScreen(640, 200);
    call(0x0000);
    mouse.setScreen(800, 600);
    mouse.move(0.25, 0.75);
    call(0x0003);
    CHECK(uint16_t(cpu.reg[Cpu::ECX]) == 160 && uint16_t(cpu.reg[Cpu::EDX]) == 149);
    mouse.setScreen(640, 200);

    // The event handler at ES:EDX, told of what's in its mask once.
    call(0x0000);
    mouse.setButtons(0);
    CHECK(!mouse.takeEvent());
    cpu.setSegment(Cpu::kEs, 0x0f, 0);
    cpu.reg[Cpu::EDX] = 0x1234567;
    cpu.reg[Cpu::EAX] = 0x000c;
    cpu.reg[Cpu::ECX] = 0x0006; // the left button's press and release only
    CHECK(mouse.interrupt(cpu, false));
    mouse.move(0.25, 0.5);
    CHECK(!mouse.takeEvent()); // moved: not asked for
    mouse.setButtons(1);
    std::optional<dos::Mouse::Event> event = mouse.takeEvent();
    CHECK(event && event->selector == 0x0f && event->offset == 0x1234567 && event->condition == 0x02);
    CHECK(event && event->buttons == 1 && event->x == 160 && event->y == 100);
    CHECK(!mouse.takeEvent());
    if (event)
        mouse.keep(*event); // not delivered: told again
    CHECK(mouse.takeEvent().has_value());
    // From real mode: a handler there, for DPMI's callback.
    cpu.reg[Cpu::EAX] = 0x000c;
    cpu.reg[Cpu::EDX] = 0x00120034;
    CHECK(mouse.interrupt(cpu, true));
    mouse.setButtons(0);
    event = mouse.takeEvent();
    CHECK(event && event->realMode && event->offset == 0x0034 && event->condition == 0x04);
    // A mask of 0: none.
    cpu.reg[Cpu::ECX] = 0;
    CHECK(mouse.interrupt(cpu, false));
    mouse.setButtons(1);
    CHECK(!mouse.takeEvent());
}

// The driver's other functions: the handler swapped, the state saved to
// a program's buffer and restored, the sensitivity, the page, the
// language, the largest place, the counter and hot spot, the range.
void testMouseFunctions() {
    dos::Mouse mouse;
    Cpu cpu(1u << 20);
    const auto call = [&](uint16_t ax, uint16_t bx = 0, uint16_t cx = 0, uint16_t dx = 0) {
        cpu.reg[Cpu::EAX] = ax;
        cpu.reg[Cpu::EBX] = bx;
        cpu.reg[Cpu::ECX] = cx;
        cpu.reg[Cpu::EDX] = dx;
        CHECK(mouse.interrupt(cpu, false));
    };
    const auto reg = [&](int r) { return uint16_t(cpu.reg[size_t(r)]); };
    std::vector<uint16_t> unsupported;
    mouse.onUnsupported = [&](uint16_t ax) { unsupported.push_back(ax); };
    call(0x0000);
    // 14h: the old handler back in CX and ES:EDX, the new one called.
    cpu.setSegment(Cpu::kEs, 0x17, 0x4000);
    cpu.reg[Cpu::EDX] = 0x100;
    cpu.reg[Cpu::EAX] = 0x000c;
    cpu.reg[Cpu::ECX] = 0x0002;
    CHECK(mouse.interrupt(cpu, false));
    cpu.setSegment(Cpu::kEs, 0x1f, 0x8000);
    cpu.reg[Cpu::EDX] = 0x200;
    cpu.reg[Cpu::EAX] = 0x0014;
    cpu.reg[Cpu::ECX] = 0x0001;
    CHECK(mouse.interrupt(cpu, false));
    CHECK(reg(Cpu::ECX) == 2 && cpu.sreg[Cpu::kEs] == 0x17 && cpu.segmentBase(Cpu::kEs) == 0x4000);
    CHECK(cpu.reg[Cpu::EDX] == 0x100);
    mouse.move(0.25, 0.5);
    const std::optional<dos::Mouse::Event> moved = mouse.takeEvent();
    CHECK(moved && moved->selector == 0x1f && moved->offset == 0x200 && moved->condition == 1);
    // 15h's size, 16h's save to ES:EDX, a change, and 17h's restore.
    call(0x0015);
    const uint16_t size = reg(Cpu::EBX);
    CHECK(size > 16 && size < 512);
    call(0x0004, 0, 100, 50);
    cpu.setSegment(Cpu::kEs, 0x27, 0x9000);
    call(0x0016, 0, 0, 0x10);
    CHECK(cpu.memory()[0x9010] != 0 || cpu.memory()[0x9011] != 0);
    call(0x0004, 0, 300, 150);
    call(0x0017, 0, 0, 0x10);
    call(0x0003);
    CHECK(reg(Cpu::ECX) == 100 && reg(Cpu::EDX) == 50);
    // 1Ah and 1Bh; 13h's threshold; 1Dh and 1Eh; 23h.
    call(0x001a, 30, 40, 60);
    call(0x001b);
    CHECK(reg(Cpu::EBX) == 30 && reg(Cpu::ECX) == 40 && reg(Cpu::EDX) == 60);
    call(0x0013, 0, 0, 80);
    call(0x001b);
    CHECK(reg(Cpu::EDX) == 80);
    call(0x001d, 2);
    call(0x001e);
    CHECK(reg(Cpu::EBX) == 2);
    call(0x0023, 9);
    CHECK(reg(Cpu::EBX) == 0);
    // 26h: the screen's largest place; 31h: the range; 2Ah: the counter, the hot spot, a PS/2 mouse.
    call(0x0026);
    CHECK(reg(Cpu::EBX) == 0 && reg(Cpu::ECX) == 639 && reg(Cpu::EDX) == 199);
    call(0x0007, 0, 8, 600);
    call(0x0008, 0, 4, 190);
    call(0x0031);
    CHECK(reg(Cpu::EAX) == 8 && reg(Cpu::EBX) == 4 && reg(Cpu::ECX) == 600 && reg(Cpu::EDX) == 190);
    call(0x0009, 7, 3);
    call(0x0002);
    call(0x002a);
    CHECK(int16_t(reg(Cpu::EAX)) == -2 && reg(Cpu::EBX) == 7 && reg(Cpu::ECX) == 3 && reg(Cpu::EDX) == 4);
    // Taken, with nothing to do: 10h, 1Ch, 22h.
    call(0x0010, 0, 0, 0);
    call(0x001c, 1);
    call(0x0022, 0);
    CHECK(unsupported.empty());
}

// The game port, with a joystick: at 201h, and through 15h's 84h; none
// without one, 84h saying so.
void testJoystick() {
    const Folder f("dos-machine-joystick");
    Machine::Settings s = settings(f);
    s.joysticks = 1;
    Machine m(s);
    pc::GamePort *port = m.gamePort();
    CHECK(port && m.board().bus.deviceAt(0x201) == port && port->connected(0) && !port->connected(1));
    Cpu &cpu = m.cpu();
    const auto call = [&](uint16_t dx) {
        cpu.reg[Cpu::EAX] = 0x8400;
        cpu.reg[Cpu::EDX] = dx;
        cpu.eflags &= ~Cpu::CF;
        m.bios().interrupt(cpu, 0x15);
        return (cpu.eflags & Cpu::CF) == 0;
    };
    port->setAxis(0, 1);
    port->setAxis(1, -1);
    port->setButtons(0x02);
    CHECK(call(1));
    CHECK(uint16_t(cpu.reg[Cpu::EAX]) == 255 && uint16_t(cpu.reg[Cpu::EBX]) == 0);
    CHECK(uint16_t(cpu.reg[Cpu::ECX]) == 0 && uint16_t(cpu.reg[Cpu::EDX]) == 0); // B: none
    CHECK(call(0) && uint8_t(cpu.reg[Cpu::EAX]) == 0xd0);                        // A's second held
    Machine none(settings(f));
    CHECK(!none.gamePort() && !none.board().bus.deviceAt(0x201));
    none.cpu().reg[Cpu::EAX] = 0x8400;
    none.cpu().reg[Cpu::EDX] = 1;
    none.bios().interrupt(none.cpu(), 0x15);
    CHECK((none.cpu().eflags & Cpu::CF) != 0);
}

// Text mode from a program: DOS's console written on the screen with the
// cursor after it, the ROM's fonts where 1130h says, and 1112h's 8 by 8
// font giving 50 rows.
void testText() {
    const Folder f("dos-machine-text");
    Program p;
    p.mov(Cpu::EAX, 0x0900).movData(Cpu::EDX, 0x40).intn(0x21); // "Hi\tthere$"
    p.mov(Cpu::EAX, 0x1130).mov(Cpu::EBX, 0x0600).intn(0x10);
    p.bytes({0x89, 0xe8}).store(0); // mov eax, ebp
    p.mov(Cpu::EAX, 0x1130).mov(Cpu::EBX, 0x0200).intn(0x10);
    p.bytes({0x89, 0xe8}).store(4);
    p.mov(Cpu::EAX, 0x1112).mov(Cpu::EBX, 0).intn(0x10);
    p.mov(Cpu::EAX, 0x1130).mov(Cpu::EBX, 0x0300).intn(0x10);
    p.bytes({0x89, 0xc8}).store(8);  // mov eax, ecx: the height
    p.bytes({0x89, 0xd0}).store(12); // mov eax, edx: the rows less one
    p.mov(Cpu::EAX, 0x4c00).intn(0x21);
    std::vector<uint8_t> d(0x100, 0);
    std::memcpy(d.data() + 0x40, "Hi\tthere$", 10);
    const std::vector<uint8_t> file = p.le(d);
    std::ofstream(f.root / "c/game/game.exe", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    Machine m(settings(f));
    CHECK(!m.load());
    CHECK(!m.run(pc::kClockRate) && m.ended());
    const uint8_t *memory = m.cpu().memory().data();
    const uint32_t data = m.objects()[1];
    const auto word = [&](uint32_t at) { return uint32_t(memory[at] | memory[at + 1] << 8); };
    CHECK(memory[0xb8000] == 'H' && memory[0xb8002] == 'i' && memory[0xb8004] == ' ' && memory[0xb8010] == 't');
    CHECK(memory[0xb8001] == 0x07 && memory[0xb8014] == 'e');
    m.vga().out(0x3d4, 0x0f);
    CHECK(m.vga().in(0x3d5) == 13); // after "there", from column 8
    const std::span<const uint8_t> sixteen = pc::cp437Font(16);
    const std::span<const uint8_t> fourteen = pc::cp437Font(14);
    CHECK(std::equal(sixteen.begin(), sixteen.end(), memory + 0xf0000 + (word(data) & 0xffff)));
    CHECK(std::equal(fourteen.begin(), fourteen.end(), memory + 0xf0000 + (word(data + 4) & 0xffff)));
    CHECK((word(data + 8) & 0xffff) == 8 && (memory[data + 12]) == 49);
    m.vga().out(0x3d4, 0x09);
    CHECK((m.vga().in(0x3d5) & 0x1f) == 7);
    const std::span<const uint8_t> eight = pc::cp437Font(8);
    const std::span<const uint8_t> loaded = m.vga().font();
    CHECK(std::equal(eight.begin() + 'A' * 8, eight.begin() + 'A' * 8 + 8, loaded.begin() + 'A' * 32));
    CHECK(loaded['A' * 32 + 8] == 0);
    CHECK(m.vga().frame().height == 400);
}

// The mouse driver's handler, called from the machine as the driver's
// interrupt calls it: between the program's instructions, with the
// event in its registers, back to where it was by its far return.
void testMouseHandler() {
    const Folder f("dos-machine-mouse");
    Program p;
    p.mov(Cpu::EAX, 0).intn(0x33);
    p.bytes({0x0e, 0x07}); // push cs; pop es
    p.mov(Cpu::EAX, 0x0c).mov(Cpu::ECX, 0x1f).bytes({0xba}).at(0x100).intn(0x33);
    const uint32_t wait = uint32_t(p.code.size());
    p.bytes({0x83, 0x3d}).data(0x10).bytes({0x00}); // cmp dword [d+10h], 0
    p.bytes({0x74, uint8_t(wait - (p.code.size() + 2))});
    p.bytes({0xa1}).data(0x10).bytes({0x89, 0xc0}); // mov eax, [d+10h]
    p.bytes({0xb4, 0x4c}).intn(0x21);               // ah = 4Ch: ends with what the handler had in AL
    p.code.resize(0x100, 0x90);
    p.bytes({0xa3}).data(0x00);       // the handler: mov [d], eax
    p.bytes({0x89, 0x0d}).data(0x04); // mov [d+4], ecx
    p.bytes({0x89, 0x15}).data(0x08); // mov [d+8], edx
    p.bytes({0x89, 0x1d}).data(0x0c); // mov [d+0Ch], ebx
    p.mov(Cpu::EAX, 1).store(0x10);
    p.bytes({0xcb}); // retf
    const std::vector<uint8_t> file = p.le(std::vector<uint8_t>(0x100, 0));
    std::ofstream(f.root / "c/game/game.exe", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    for (const bool jit : {false, true}) {
        Machine m(settings(f));
        m.cpu().jitOn = jit;
        CHECK(!m.load());
        CHECK(!m.run(pc::kClockRate / 100) && !m.ended());
        m.mouse().move(0.25, 0.5);
        m.mouse().setButtons(1);
        CHECK(!m.run(pc::kClockRate / 10) && m.ended());
        const uint32_t data = m.objects()[1];
        CHECK(uint16_t(word(m, data)) == 0x03); // moved, the left button pressed
        CHECK(uint16_t(word(m, data + 4)) == 160 && uint16_t(word(m, data + 8)) == 100);
        CHECK(uint16_t(word(m, data + 0x0c)) == 1);
        CHECK(m.dos().exitCode() == 1); // EAX restored after the handler: 1 from [d+10h]
    }
}

// A machine with a Sound Blaster: BLASTER in the environment, the card and
// its FM chip on the bus, and the DSP's output, here 10h's level, taken.
void testSoundBlaster() {
    const Folder f("dos-machine-sound");
    Program p;
    p.mov(Cpu::EDX, 0x226).bytes({0xb0, 0x01, 0xee, 0xb0, 0x00, 0xee}); // reset the DSP
    p.mov(Cpu::EDX, 0x22c).bytes({0xb0, 0x10, 0xee, 0xb0, 0xc0, 0xee}); // 10h: C0h
    p.mov(Cpu::ECX, 100000).bytes({0xe2, 0xfe});                        // loop $: 10 ms
    p.mov(Cpu::EAX, 0x4c00).intn(0x21);
    const std::vector<uint8_t> file = p.le(std::vector<uint8_t>(0x100, 0));
    std::ofstream(f.root / "c/game/game.exe", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    Machine::Settings s = settings(f);
    s.soundBlaster = pc::SoundBlaster::Settings{};
    Machine m(s);
    CHECK(!m.load());
    CHECK(m.soundBlaster() != nullptr && m.opl() != nullptr);
    pc::PortBus &bus = m.board().bus;
    CHECK(bus.deviceAt(0x22c) == m.soundBlaster());
    CHECK(bus.deviceAt(0x388) && bus.deviceAt(0x38b) && bus.deviceAt(0x228) && bus.deviceAt(0x220));
    CHECK(bus.deviceAt(0x228) != m.soundBlaster() && !bus.deviceAt(0x22b));
    CHECK(!m.run(pc::kClockRate) && m.ended());
    std::vector<int16_t> sound;
    m.takeSound(sound);
    CHECK(sound.size() > 600 && sound.size() % 2 == 0);
    CHECK(sound[sound.size() - 2] == 0x4000 && sound.back() == 0x4000);
    sound.clear();
    m.takeSound(sound);
    CHECK(sound.empty());
    // The environment's strings: the game's own, then BLASTER.
    const uint8_t *pspBytes = m.cpu().memory().data() + 0x10800; // the PSP, after the environment's 2K
    const dos::Dpmi::Descriptor *environment = m.dpmi().descriptor(uint16_t(pspBytes[0x2c] | pspBytes[0x2d] << 8));
    CHECK(environment != nullptr);
    const char *strings = reinterpret_cast<const char *>(m.cpu().memory().data() + environment->base);
    CHECK(std::string(strings) == "RELUVA=1" && std::string(strings + 9) == "BLASTER=A220 I5 D1 H5 T6");
    // A game's own BLASTER is kept.
    s.environment.push_back("blaster=A240 I7 D3 T4");
    Machine own(s);
    CHECK(!own.load());
    const char *ownStrings = reinterpret_cast<const char *>(own.cpu().memory().data() + environment->base);
    CHECK(std::string(ownStrings + 9) == "blaster=A240 I7 D3 T4" && ownStrings[9 + 22] == 0);
    // None without a card: the ports empty.
    Machine silent(settings(f));
    CHECK(!silent.load() && !silent.soundBlaster() && !silent.board().bus.deviceAt(0x388));
}

// A machine with an UltraSound: ULTRASND and ULTRADIR in the environment,
// the card on the bus, and a voice a program starts heard in the sound.
void testUltraSound() {
    const Folder f("dos-machine-ultrasound");
    Program p;
    const auto out = [&](uint32_t port, uint8_t value) { p.mov(Cpu::EDX, port).bytes({0xb0, value, 0xee}); };
    out(0x248, 0x55);
    p.mov(Cpu::EDX, 0x24a).bytes({0xec, 0x88, 0xc3}); // in al, dx; mov bl, al
    const auto reg = [&](uint8_t index, uint16_t value) {
        out(0x343, index);
        out(0x344, uint8_t(value));
        out(0x345, uint8_t(value >> 8));
    };
    out(0x343, 0x4c);
    out(0x345, 0x07); // running, the DAC on, IRQs
    for (uint8_t at = 0; at < 2; ++at) {
        reg(0x43, at);
        out(0x347, 0x40);
    }
    out(0x342, 0);
    reg(0x05, 1 << 9); // the end at sample 1
    reg(0x01, 0x0400);
    reg(0x09, 0xfff0);
    out(0x343, 0x0c);
    out(0x345, 4); // left of centre
    out(0x343, 0x00);
    out(0x345, 0x08);                            // looping
    p.mov(Cpu::ECX, 100000).bytes({0xe2, 0xfe}); // loop $: 10 ms
    p.mov(Cpu::EAX, 0x4c00).intn(0x21);
    const std::vector<uint8_t> file = p.le(std::vector<uint8_t>(0x100, 0));
    std::ofstream(f.root / "c/game/game.exe", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    Machine::Settings s = settings(f);
    s.ultrasound = pc::UltraSound::Settings{};
    s.ultradir = "U:\\";
    Machine m(s);
    CHECK(!m.load());
    CHECK(m.ultrasound() != nullptr && m.board().bus.deviceAt(0x342) == m.ultrasound());
    CHECK(!m.board().bus.deviceAt(0x22c) && !m.board().bus.deviceAt(0x388));
    CHECK(!m.run(pc::kClockRate) && m.ended());
    CHECK((m.cpu().reg[Cpu::EBX] & 0xff) == 0x55);
    std::vector<int16_t> sound;
    m.takeSound(sound);
    CHECK(sound.size() > 600 && sound.size() % 2 == 0);
    const int16_t left = sound[sound.size() - 2];
    const int16_t right = sound.back();
    CHECK(left > right && right > 0);
    const uint8_t *pspBytes = m.cpu().memory().data() + 0x10800;
    const dos::Dpmi::Descriptor *environment = m.dpmi().descriptor(uint16_t(pspBytes[0x2c] | pspBytes[0x2d] << 8));
    CHECK(environment != nullptr);
    const char *strings = reinterpret_cast<const char *>(m.cpu().memory().data() + environment->base);
    CHECK(std::string(strings + 9) == "ULTRASND=240,3,3,11,7" && std::string(strings + 31) == "ULTRADIR=U:\\");
}

// A machine with an MPU-401: a program resets it, waits for its
// acknowledgement, puts it in UART mode and plays a note, which the
// synthesizer sounds in the machine's time, the same on each run.
void testMpu401() {
    const Folder f("dos-machine-mpu");
    Program p;
    p.mov(Cpu::EDX, 0x331).bytes({0xb0, 0xff, 0xee});                // reset
    p.bytes({0xec, 0xa8, 0x80, 0x75, 0xfb});                         // in al, dx; test al, 80h; jnz back
    p.mov(Cpu::EDX, 0x330).bytes({0xec, 0x88, 0xc3});                // in al, dx; mov bl, al: the ACK
    p.mov(Cpu::EDX, 0x331).bytes({0xb0, 0x3f, 0xee});                // UART mode
    p.mov(Cpu::EDX, 0x330).bytes({0xec});                            // its ACK
    p.bytes({0xb0, 0xc0, 0xee, 0xb0, 0x00, 0xee});                   // program 0 on channel 1
    p.bytes({0xb0, 0x90, 0xee, 0xb0, 0x3c, 0xee, 0xb0, 0x64, 0xee}); // note on: middle C
    p.mov(Cpu::ECX, 2000000).bytes({0xe2, 0xfe});                    // loop $: 200 ms
    p.bytes({0xb0, 0x3c, 0xee, 0xb0, 0x00, 0xee});                   // off, by running status
    p.mov(Cpu::ECX, 1000000).bytes({0xe2, 0xfe});
    p.bytes({0x88, 0xd8, 0xb4, 0x4c}).intn(0x21); // mov al, bl; exit with it
    const std::vector<uint8_t> file = p.le(std::vector<uint8_t>(0x100, 0));
    std::ofstream(f.root / "c/game/game.exe", std::ios::binary)
        .write(reinterpret_cast<const char *>(file.data()), std::streamsize(file.size()));
    Machine::Settings s = settings(f);
    s.mpu401 = pc::Mpu401::Settings{};
    const auto play = [&](std::vector<int16_t> &sound) {
        Machine m(s);
        CHECK(!m.load() && m.mpu401() && !m.soundBlaster());
        CHECK(m.board().bus.deviceAt(0x330) == m.mpu401());
        CHECK(!m.run(pc::kClockRate) && m.ended() && m.dos().exitCode() == 0xfe);
        CHECK(m.mpu401()->uart());
        m.takeSound(sound);
    };
    std::vector<int16_t> sound;
    play(sound);
    // About 300 ms of the machine's time, the note in its first 200.
    CHECK(sound.size() > 2 * 44100 / 4 && sound.size() % 2 == 0);
    const auto loud = [&](size_t from, size_t to) {
        size_t n = 0;
        for (size_t i = from; i < to && i < sound.size(); ++i)
            n += sound[i] > 256 || sound[i] < -256;
        return n;
    };
    CHECK(loud(0, 2 * 4410) > 1000); // in the first 100 ms
    CHECK(loud(sound.size() - 200, sound.size()) == 0);
    std::vector<int16_t> again;
    play(again);
    CHECK(again == sound);
    // With an SB16 as well: BLASTER names it.
    s.soundBlaster = pc::SoundBlaster::Settings{};
    Machine both(s);
    CHECK(!both.load());
    const uint8_t *pspBytes = both.cpu().memory().data() + 0x10800;
    const dos::Dpmi::Descriptor *environment = both.dpmi().descriptor(uint16_t(pspBytes[0x2c] | pspBytes[0x2d] << 8));
    CHECK(environment != nullptr);
    const char *strings = reinterpret_cast<const char *>(both.cpu().memory().data() + environment->base);
    CHECK(std::string(strings + 9) == "BLASTER=A220 I5 D1 H5 P330 T6");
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
    CHECK(call(0x4409, 3) && uint16_t(cpu.reg[Cpu::EDX]) == 0x0000); // C:, local
    CHECK(call(0x4409, 4) && uint16_t(cpu.reg[Cpu::EDX]) == 0x1000); // D:, a CD under MSCDEX
    CHECK(!call(0x4409, 5) && uint16_t(cpu.reg[Cpu::EAX]) == 15);    // E:, none
    CHECK(call(0x4408, 4) && uint16_t(cpu.reg[Cpu::EAX]) == 0);      // removable
    CHECK(call(0x440e, 3) && uint8_t(cpu.reg[Cpu::EAX]) == 0);       // C:, one letter of its own
    CHECK(!call(0x440e, 5));
    CHECK(call(0x1c00, 0, 3) && uint8_t(cpu.reg[Cpu::EAX]) == 32 && uint16_t(cpu.reg[Cpu::ECX]) == 512);
    CHECK(call(0x1c00, 0, 5) && uint8_t(cpu.reg[Cpu::EAX]) == 0xff);    // E:, none
    CHECK(call(0x3800, 0, 0x8000) && uint16_t(cpu.reg[Cpu::EBX]) == 1); // the United States
    CHECK(cpu.memory()[0x8002] == '$' && cpu.memory()[0x8007] == ',' && cpu.memory()[0x8009] == '.');
}

// A search in a folder the program has written to finds the game's own
// files there as well as its new ones.
void testSearchAfterWrites() {
    const Folder f("dos-machine-search-writes");
    f.put("c/DISK.ID", "disk 1");
    Machine m(settings(f));
    Cpu &cpu = m.cpu();
    cpu.setSegment(Cpu::kDs, 0, 0);
    const auto call = [&](uint16_t ax, const char *path, uint32_t cx = 0) {
        std::memcpy(cpu.memory().data() + 0x8000, path, std::strlen(path) + 1);
        cpu.reg[Cpu::EAX] = ax;
        cpu.reg[Cpu::ECX] = cx;
        cpu.reg[Cpu::EDX] = 0x8000;
        cpu.eflags &= ~Cpu::CF;
        CHECK(m.dos().interrupt(cpu, 0x21));
        return !(cpu.eflags & Cpu::CF);
    };
    CHECK(call(0x3c00, "C:\\NEW.TXT"));
    cpu.reg[Cpu::EBX] = cpu.reg[Cpu::EAX];
    cpu.reg[Cpu::EAX] = 0x3e00;
    CHECK(m.dos().interrupt(cpu, 0x21));
    CHECK(stdfs::exists(f.root / "writes" / "C" / "NEW.TXT"));
    CHECK(call(0x4e00, "C:\\DISK.ID", 0x27));
    CHECK(call(0x4e00, "C:\\NEW.TXT", 0x27));
    CHECK(call(0x4e00, "C:\\GAME", 0x37)); // the game's folder too
}

// NUL, the device, in any folder and with any extension: made, written,
// read and asked about as DOS's is, and never a file.
void testNul() {
    const Folder f("dos-machine-nul");
    Machine m(settings(f));
    Cpu &cpu = m.cpu();
    cpu.setSegment(Cpu::kDs, 0, 0);
    const auto call = [&](uint16_t ax, uint32_t bx = 0, uint32_t cx = 0) {
        cpu.reg[Cpu::EAX] = ax;
        cpu.reg[Cpu::EBX] = bx;
        cpu.reg[Cpu::ECX] = cx;
        cpu.reg[Cpu::EDX] = 0x8000;
        cpu.eflags &= ~Cpu::CF;
        CHECK(m.dos().interrupt(cpu, 0x21));
        return !(cpu.eflags & Cpu::CF);
    };
    std::memcpy(cpu.memory().data() + 0x8000, "C:\\GAME\\nul.txt", 16);
    CHECK(call(0x4300));
    CHECK(call(0x3c00));
    const uint32_t handle = cpu.reg[Cpu::EAX] & 0xffff;
    CHECK(call(0x4400, handle) && uint16_t(cpu.reg[Cpu::EDX]) == 0x8084);
    CHECK(call(0x4000, handle, 5) && uint16_t(cpu.reg[Cpu::EAX]) == 5);
    CHECK(call(0x4200, handle) && call(0x3f00, handle, 5) && uint16_t(cpu.reg[Cpu::EAX]) == 0);
    CHECK(call(0x3e00, handle));
    std::memcpy(cpu.memory().data() + 0x8000, "NUL", 4);
    CHECK(call(0x3d01));
    CHECK(call(0x3e00, cpu.reg[Cpu::EAX] & 0xffff));
    for (const auto &entry : stdfs::recursive_directory_iterator(f.root))
        CHECK(text::toUpper(entry.path().stem().string()) != "NUL");
}

// DOS's console input over the BIOS's key buffer: an extended key in two
// reads, 06h and 0Bh without waiting, 08h waiting at its INT, 0Ch emptying.
void testConsoleInput() {
    const Folder f("dos-machine-console");
    Machine m(settings(f));
    Cpu &cpu = m.cpu();
    std::span<uint8_t> mem = cpu.memory();
    const auto put16 = [&](uint32_t at, uint16_t v) {
        mem[at] = uint8_t(v);
        mem[at + 1] = uint8_t(v >> 8);
    };
    put16(0x480, 0x1e); // the buffer's bounds, in the BIOS's data area
    put16(0x482, 0x3e);
    const auto keys = [&](std::initializer_list<uint16_t> list) {
        put16(0x41a, 0x1e);
        uint16_t tail = 0x1e;
        for (uint16_t k : list) {
            put16(0x400 + tail, k);
            tail = uint16_t(tail + 2);
        }
        put16(0x41c, tail);
    };
    const auto call = [&](uint16_t ax, uint32_t dx = 0) {
        cpu.reg[Cpu::EAX] = ax;
        cpu.reg[Cpu::EDX] = dx;
        cpu.eip = 0x1002;
        CHECK(m.dos().interrupt(cpu, 0x21));
        return uint8_t(cpu.reg[Cpu::EAX]);
    };
    keys({0x5000, 0x1c0d});
    CHECK(call(0x0b00) == 0xff);
    CHECK(call(0x0800) == 0 && cpu.eip == 0x1002);
    CHECK(call(0x0b00) == 0xff); // the scan code still to come
    CHECK(call(0x0700) == 0x50);
    CHECK(call(0x0600, 0xff) == 0x0d && !(cpu.eflags & Cpu::ZF));
    CHECK(call(0x0600, 0xff) == 0 && (cpu.eflags & Cpu::ZF));
    CHECK(call(0x0b00) == 0);
    cpu.eflags &= ~Cpu::IF;
    call(0x0800); // none: back to the INT, interrupts on, to wait
    CHECK(cpu.eip == 0x1000 && (cpu.eflags & Cpu::IF));
    keys({0x1e61, 0x3062});
    call(0x0c08); // emptied, then 08h waits, its INT asked again as 08h
    CHECK(cpu.eip == 0x1000 && uint16_t(cpu.reg[Cpu::EAX] >> 8) == 0x08);
    keys({0x1e61});
    CHECK(call(0x0c06, 0xff) == 0 && (cpu.eflags & Cpu::ZF));
    keys({0x1e61});
    CHECK(call(0x0100) == 'a');
    keys({0x4be0}); // a cursor key's E0h, as 16h's 00h hides it
    CHECK(call(0x0800) == 0 && call(0x0800) == 0x4b);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.dos_machine",
           {
               {"program", [](const std::filesystem::path &) { testProgram(); }},
               {"search after writes", [](const std::filesystem::path &) { testSearchAfterWrites(); }},
               {"nul", [](const std::filesystem::path &) { testNul(); }},
               {"console input", [](const std::filesystem::path &) { testConsoleInput(); }},
               {"instructions", [](const std::filesystem::path &) { testInstructions(); }},
               {"mscdex", [](const std::filesystem::path &) { testMscdex(); }},
               {"disc files", [](const std::filesystem::path &) { testDiscFiles(); }},
               {"cd audio", [](const std::filesystem::path &) { testCdAudio(); }},
               {"cd audio in the machine", [](const std::filesystem::path &) { testCdAudioMachine(); }},
               {"ripped tracks", [](const std::filesystem::path &) { testRippedTracks(); }},
               {"child programs", [](const std::filesystem::path &) { testChildPrograms(); }},
               {"child crash", [](const std::filesystem::path &) { testChildCrash(); }},
               {"bound", [](const std::filesystem::path &) { testBound(); }},
               {"djgpp program", [](const std::filesystem::path &) { testDjgppProgram(); }},
               {"file table", [](const std::filesystem::path &) { testFileTable(); }},
               {"network", [](const std::filesystem::path &) { testNetwork(); }},
               {"mouse", [](const std::filesystem::path &) { testMouse(); }},
               {"mouse handler", [](const std::filesystem::path &) { testMouseHandler(); }},
               {"mouse functions", [](const std::filesystem::path &) { testMouseFunctions(); }},
               {"joystick", [](const std::filesystem::path &) { testJoystick(); }},
               {"text", [](const std::filesystem::path &) { testText(); }},
               {"sound blaster", [](const std::filesystem::path &) { testSoundBlaster(); }},
               {"ultrasound", [](const std::filesystem::path &) { testUltraSound(); }},
               {"mpu-401", [](const std::filesystem::path &) { testMpu401(); }},
               {"dos answers", [](const std::filesystem::path &) { testDosAnswers(); }},
           });
