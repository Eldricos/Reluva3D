// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// XMS 3.0 and LIM EMS 4.0 on the real-mode machine
// (src/emulation/dos/xms.cpp, ems.cpp): each function called as a
// program calls it, by CALL FAR to the entry 2Fh's 4310h gives or by
// INT 67h, on the processor; and a program that finds both drivers as
// programs do.
//
//   reluva-tests common.unit.xms
//   reluva-tests common.unit.ems

#include "emulation/dos/real_machine.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using namespace reluva;
namespace stdfs = std::filesystem;
using x86::Cpu16;
using Bytes = std::vector<uint8_t>;

// Code and its data run from 0700:0000h, in DOS's own memory below the
// programs', its stack at 0700:0F00h, the data at DS:0400h.
constexpr uint16_t kSegment = 0x0700;
constexpr uint16_t kData = 0x0400;
constexpr uint32_t kLinear = uint32_t(kSegment) << 4;
constexpr uint32_t kExtended = dos::RealMachine::kExtended;

struct Regs {
    uint32_t ax = 0;
    uint32_t bx = 0;
    uint32_t cx = 0;
    uint32_t dx = 0;
    uint32_t si = 0;
    uint32_t di = 0;
    uint16_t es = kSegment;
};

// Registers by name, each one left 0 unless given.
struct In {
    Regs r;
    In &bx(uint32_t v) {
        r.bx = v;
        return *this;
    }
    In &cx(uint32_t v) {
        r.cx = v;
        return *this;
    }
    In &dx(uint32_t v) {
        r.dx = v;
        return *this;
    }
    In &si(uint32_t v) {
        r.si = v;
        return *this;
    }
    In &di(uint32_t v) {
        r.di = v;
        return *this;
    }
    operator const Regs &() const { return r; } // NOLINT(google-explicit-constructor): for the calls' arguments
};

struct Machine {
    stdfs::path root;
    std::unique_ptr<dos::RealMachine> m;
    std::vector<uint16_t> unsupported;

    Machine(const std::string &name, uint32_t xmsKiB, uint32_t emsKiB, const Bytes &program = {0xcd, 0x20})
        : root(stdfs::temp_directory_path() / ("reluva-ems-xms-" + name)) {
        stdfs::remove_all(root);
        stdfs::create_directories(root);
        std::ofstream(root / "T.COM", std::ios::binary)
            .write(reinterpret_cast<const char *>(program.data()), std::streamsize(program.size()));
        dos::RealMachine::Settings s;
        s.drives['C'] = root;
        s.program = "C:\\T.COM";
        s.instructionsPerSecond = 10000000;
        s.xmsKiB = xmsKiB;
        s.emsKiB = emsKiB;
        m = std::make_unique<dos::RealMachine>(s);
        CHECK(!m->load());
        if (m->xms())
            m->xms()->onUnsupported = [this](uint8_t f) { unsupported.push_back(f); };
        if (m->ems())
            m->ems()->onUnsupported = [this](uint16_t ax) { unsupported.push_back(ax); };
    }
    ~Machine() {
        m.reset();
        std::error_code e;
        stdfs::remove_all(root, e);
    }
    std::vector<uint8_t> &memory() const { return m->cpu().memory(); }
    // Runs `code`, then CLI and HLT, with `in`'s registers; gives them after.
    Regs run(Bytes code, const Regs &in) const {
        Cpu16 &cpu = m->cpu();
        code.insert(code.end(), {0xfa, 0xf4});
        std::copy(code.begin(), code.end(), memory().begin() + kLinear);
        cpu.reg[Cpu16::AX] = in.ax;
        cpu.reg[Cpu16::BX] = in.bx;
        cpu.reg[Cpu16::CX] = in.cx;
        cpu.reg[Cpu16::DX] = in.dx;
        cpu.reg[Cpu16::SI] = in.si;
        cpu.reg[Cpu16::DI] = in.di;
        cpu.reg[Cpu16::SP] = 0x0f00;
        cpu.flags = 0x0002;
        for (const int s : {Cpu16::CS, Cpu16::DS, Cpu16::SS})
            cpu.setSegment(s, kSegment);
        cpu.setSegment(Cpu16::ES, in.es);
        cpu.ip = 0;
        cpu.wake();
        Cpu16::RunEnd end = Cpu16::RunEnd::kSlice;
        const Error e = cpu.run(100000, end);
        CHECK(!e && end == Cpu16::RunEnd::kHalted);
        if (e)
            std::fprintf(stderr, "  %s\n", e.message.c_str());
        return {cpu.reg[Cpu16::AX], cpu.reg[Cpu16::BX], cpu.reg[Cpu16::CX],    cpu.reg[Cpu16::DX],
                cpu.reg[Cpu16::SI], cpu.reg[Cpu16::DI], cpu.segment(Cpu16::ES)};
    }
    // The driver's entry from 2Fh's 4310h, kept at DS:0300h, then CALL FAR
    // [0300h]; BX, which 4310h overwrites, from DS:0310h.
    Regs xms(uint8_t function, Regs in) const {
        in.ax = (in.ax & 0xff) | uint32_t(function) << 8;
        put16(kLinear + 0x310, uint16_t(in.bx));
        return run({0x50, 0x06,                   // push ax; push es
                    0xb8, 0x10, 0x43, 0xcd, 0x2f, // 2Fh's 4310h
                    0x89, 0x1e, 0x00, 0x03,       // mov [0300h], bx
                    0x8c, 0x06, 0x02, 0x03,       // mov [0302h], es
                    0x07, 0x58,                   // pop es; pop ax
                    0x8b, 0x1e, 0x10, 0x03,       // mov bx, [0310h]
                    0xff, 0x1e, 0x00, 0x03},      // call far [0300h]
                   in);
    }
    Regs ems(uint16_t ax, Regs in = {}) const {
        in.ax = ax;
        return run({0xcd, 0x67}, in);
    }
    void put(uint32_t at, const Bytes &bytes) const { std::copy(bytes.begin(), bytes.end(), memory().begin() + at); }
    void put16(uint32_t at, uint16_t v) const { put(at, {uint8_t(v), uint8_t(v >> 8)}); }
    void put32(uint32_t at, uint32_t v) const {
        put16(at, uint16_t(v));
        put16(at + 2, uint16_t(v >> 16));
    }
};

uint8_t ah(const Regs &r) {
    return uint8_t(r.ax >> 8);
}
uint8_t bl(const Regs &r) {
    return uint8_t(r.bx);
}
uint16_t w(uint32_t v) {
    return uint16_t(v);
}

// A program finds both as programs do: 2Fh's 4300h answering 80h, and
// EMMXXXX0 at 0Ah in the 67h vector's segment. Its code is what it finds:
// 1 for XMS, 2 for EMS.
void testFound() {
    const Bytes finds = {0x31, 0xdb,                         // xor bx, bx
                         0xb8, 0x00, 0x43, 0xcd, 0x2f,       // 2Fh's 4300h
                         0x3c, 0x80, 0x75, 0x01, 0x43,       // cmp al, 80h; jne; inc bx
                         0x31, 0xc0, 0x8e, 0xc0,             // es = 0
                         0x26, 0x8e, 0x06, 0x9e, 0x01,       // es = [es:19Eh], 67h's segment
                         0xbf, 0x0a, 0x00, 0xbe, 0x40, 0x01, // di = 0Ah, si = 140h
                         0xb9, 0x08, 0x00, 0xfc, 0xf3, 0xa6, // repe cmpsb
                         0x75, 0x02, 0x43, 0x43,             // jne; bx += 2
                         0x88, 0xd8, 0xb4, 0x4c, 0xcd, 0x21};
    Bytes program = finds;
    program.resize(0x40, 0x90);
    const std::string name = "EMMXXXX0";
    program.insert(program.end(), name.begin(), name.end());
    for (const auto &[xms, ems, code] : {std::tuple{1024u, 0u, 1}, {0u, 512u, 2}, {1024u, 512u, 3}, {0u, 0u, 0}}) {
        Machine t("found", xms, ems, program);
        CHECK(!t.m->run(uint64_t(pc::kClockRate / 10)));
        CHECK(t.m->kernel().exitCode() == code);
    }
}

// The version, the high memory area, and address line 20 as the driver
// turns it on and off, globally and by count.
void testXmsHmaAndA20() {
    Machine t("xms-a20", 4096, 0);
    const Regs v = t.xms(0x00, {});
    CHECK(w(v.ax) == 0x0300 && w(v.dx) == 1);
    const uint32_t entry = uint32_t(t.memory()[kLinear + 0x302] | t.memory()[kLinear + 0x303] << 8) * 16 +
                           uint32_t(t.memory()[kLinear + 0x300] | t.memory()[kLinear + 0x301] << 8);
    CHECK(t.memory()[entry] == 0xeb && t.memory()[entry + 1] == 0x03); // hookable, as the specification asks

    CHECK(w(t.xms(0x01, In().dx(0xffff)).ax) == 1);
    const Regs again = t.xms(0x01, In().dx(0xffff));
    CHECK(w(again.ax) == 0 && bl(again) == 0x91);
    CHECK(w(t.xms(0x02, {}).ax) == 1);
    CHECK(bl(t.xms(0x02, {})) == 0x93);

    const auto wraps = [&] {
        t.memory()[0] = 0x11;
        t.memory()[0x100000] = 0x22;
        return t.run({0xb8, 0xff, 0xff, 0x8e, 0xc0, 0x26, 0xa0, 0x10, 0x00}, {}).ax & 0xff; // al = FFFF:0010h
    };
    CHECK(w(t.xms(0x07, {}).ax) == 0 && wraps() == 0x11);
    CHECK(w(t.xms(0x03, {}).ax) == 1 && w(t.xms(0x07, {}).ax) == 1 && wraps() == 0x22);
    CHECK(w(t.xms(0x04, {}).ax) == 1 && w(t.xms(0x07, {}).ax) == 0);
    CHECK(w(t.xms(0x05, {}).ax) == 1 && w(t.xms(0x05, {}).ax) == 1);
    const Regs still = t.xms(0x06, {});
    CHECK(w(still.ax) == 0 && bl(still) == 0x94 && w(t.xms(0x07, {}).ax) == 1);
    CHECK(w(t.xms(0x06, {}).ax) == 1 && w(t.xms(0x07, {}).ax) == 0);
    CHECK(bl(t.xms(0x06, {})) == 0x82);
}

// Blocks: the free memory, allocated and freed, moved to and from
// conventional memory, locked at their address, grown in place or moved.
void testXmsBlocks() {
    Machine t("xms-blocks", 4096, 0);
    Regs q = t.xms(0x08, {});
    CHECK(w(q.ax) == 4096 && w(q.dx) == 4096);
    const Regs a = t.xms(0x09, In().dx(1000));
    CHECK(w(a.ax) == 1);
    const uint16_t handle = w(a.dx);
    q = t.xms(0x08, {});
    CHECK(w(q.ax) == 3096 && w(q.dx) == 3096);
    const Regs info = t.xms(0x0e, In().dx(handle));
    CHECK(w(info.ax) == 1 && w(info.dx) == 1000 && (info.bx >> 8 & 0xff) == 0 && bl(info) == 63);
    const Regs big = t.xms(0x88, {});
    CHECK(big.ax == 3096 && big.dx == 3096 && big.cx == kExtended + 4096 * 1024 - 1);

    // Conventional at 0700:0600h to the block's 2000h, and back to 0700:0800h.
    t.put(kLinear + 0x600, {'x', 'm', 's', '!'});
    const auto move = [&](uint32_t length, uint16_t from, uint32_t fromOffset, uint16_t to, uint32_t toOffset) {
        t.put32(kLinear + kData, length);
        t.put16(kLinear + kData + 4, from);
        t.put32(kLinear + kData + 6, fromOffset);
        t.put16(kLinear + kData + 10, to);
        t.put32(kLinear + kData + 12, toOffset);
        return t.xms(0x0b, In().si(kData));
    };
    CHECK(w(move(4, 0, uint32_t(kSegment) << 16 | 0x600, handle, 0x2000).ax) == 1);
    CHECK(w(move(4, handle, 0x2000, 0, uint32_t(kSegment) << 16 | 0x800).ax) == 1);
    CHECK(std::memcmp(t.memory().data() + kLinear + 0x800, "xms!", 4) == 0);
    CHECK(bl(move(3, handle, 0, handle, 8)) == 0xa7);               // odd
    CHECK(bl(move(4, 99, 0, handle, 8)) == 0xa3);                   // no such source
    CHECK(bl(move(4, handle, 0, 99, 8)) == 0xa5);                   // nor destination
    CHECK(bl(move(4, handle, 1000 * 1024 + 2, 0, 0x6000)) == 0xa4); // past its end
    CHECK(bl(move(4, handle, 1000 * 1024 - 2, 0, 0x6000)) == 0xa7);

    const Regs lock = t.xms(0x0c, In().dx(handle));
    const uint32_t address = w(lock.dx) << 16 | w(lock.bx);
    CHECK(w(lock.ax) == 1 && std::memcmp(t.memory().data() + address + 0x2000, "xms!", 4) == 0);
    CHECK(bl(t.xms(0x0a, In().dx(handle))) == 0xab); // locked
    CHECK(bl(t.xms(0x0f, In().bx(2000).dx(handle))) == 0xab);
    CHECK(w(t.xms(0x0d, In().dx(handle)).ax) == 1);
    CHECK(bl(t.xms(0x0d, In().dx(handle))) == 0xaa);

    // A second block after the first: the first grown moves past it, its bytes with it.
    const uint16_t second = w(t.xms(0x09, In().dx(100)).dx);
    CHECK(w(t.xms(0x0f, In().bx(2000).dx(handle)).ax) == 1);
    const Regs moved = t.xms(0x0c, In().dx(handle));
    const uint32_t now = w(moved.dx) << 16 | w(moved.bx);
    CHECK(now != address && std::memcmp(t.memory().data() + now + 0x2000, "xms!", 4) == 0);
    CHECK(w(t.xms(0x0d, In().dx(handle)).ax) == 1);
    CHECK(w(t.xms(0x0f, In().bx(50).dx(second)).ax) == 1); // shrunk in place
    CHECK(bl(t.xms(0x0f, In().bx(5000).dx(second))) == 0xa0);
    CHECK(w(t.xms(0x0a, In().dx(second)).ax) == 1);
    CHECK(bl(t.xms(0x0a, In().dx(second))) == 0xa2);
    CHECK(w(t.xms(0x8f, In().bx(3000).dx(handle)).ax) == 1 && t.xms(0x8e, In().dx(handle)).dx == 3000);
    CHECK(bl(t.xms(0x09, In().dx(2000))) == 0xa0);
}

// What it doesn't have: upper memory, and handles past its 64; a
// function it doesn't know, reported.
void testXmsLimits() {
    Machine t("xms-limits", 1024, 0);
    const Regs umb = t.xms(0x10, In().dx(100));
    CHECK(w(umb.ax) == 0 && bl(umb) == 0xb1 && w(umb.dx) == 0);
    for (int i = 0; i < 64; ++i)
        CHECK(w(t.xms(0x09, In().dx(0)).ax) == 1);
    CHECK(bl(t.xms(0x09, In().dx(0))) == 0xa1);
    CHECK(bl(t.xms(0x20, {})) == 0x80 && t.unsupported == std::vector<uint16_t>{0x20});
    // 15h's 88h with the driver there: none, HIMEM's.
    CHECK(w(t.run({0xb4, 0x88, 0xcd, 0x15}, {}).ax) == 0);
    // 15h's 87h, the BIOS's own move: a table at ES:SI whose third and
    // fourth descriptors hold the source's and destination's bases.
    const auto base = [&](uint32_t at, uint32_t linear) {
        t.put(at, {0xff, 0xff, uint8_t(linear), uint8_t(linear >> 8), uint8_t(linear >> 16), 0x93, 0,
                   uint8_t(linear >> 24)});
    };
    t.put(kLinear + 0x600, {'b', 'i', 'o', 's'});
    base(kLinear + kData + 0x10, kLinear + 0x600);
    base(kLinear + kData + 0x18, kExtended + 0x1000);
    const Regs moved = t.run({0xb4, 0x87, 0xcd, 0x15}, In().cx(2).si(kData));
    CHECK(ah(moved) == 0 && std::memcmp(t.memory().data() + kExtended + 0x1000, "bios", 4) == 0);
}

// Pages: the frame, allocated, mapped and mapped again with what the
// program wrote kept, saved and restored, and the errors.
void testEmsPages() {
    Machine t("ems-pages", 0, 2048);
    CHECK(ah(t.ems(0x4000)) == 0);
    CHECK(w(t.ems(0x4100).bx) == 0xe000);
    Regs r = t.ems(0x4200);
    CHECK(w(r.bx) == 128 && w(r.dx) == 128);
    CHECK((t.ems(0x4600).ax & 0xffff) == 0x0040);
    r = t.ems(0x4300, In().bx(4));
    CHECK(ah(r) == 0);
    const uint16_t handle = w(r.dx);
    CHECK(w(t.ems(0x4200).bx) == 124);
    CHECK(ah(t.ems(0x4300, In().bx(0))) == 0x89);
    CHECK(ah(t.ems(0x4300, In().bx(200))) == 0x87);
    CHECK(ah(t.ems(0x4300, In().bx(125))) == 0x88);

    uint8_t *frame = t.memory().data() + 0xe0000;
    CHECK(ah(t.ems(0x4400, In().bx(0).dx(handle))) == 0);
    std::memcpy(frame, "page 0", 6);
    CHECK(ah(t.ems(0x4400, In().bx(1).dx(handle))) == 0);
    CHECK(frame[0] == 0);
    std::memcpy(frame, "page 1", 6);
    CHECK(ah(t.ems(0x4403, In().bx(0).dx(handle))) == 0); // page 0 at the frame's fourth page too
    CHECK(std::memcmp(frame + 3 * 0x4000, "page 0", 6) == 0);
    CHECK(ah(t.ems(0x4400, In().bx(0).dx(handle))) == 0);
    CHECK(std::memcmp(frame, "page 0", 6) == 0);
    CHECK(ah(t.ems(0x4400, In().bx(4).dx(handle))) == 0x8a);
    CHECK(ah(t.ems(0x4404, In().bx(0).dx(handle))) == 0x8b);
    CHECK(ah(t.ems(0x4400, In().bx(0).dx(77))) == 0x83);

    // 47h and 48h: the map saved, changed, put back.
    CHECK(ah(t.ems(0x4700, In().dx(handle))) == 0 && ah(t.ems(0x4700, In().dx(handle))) == 0x8d);
    CHECK(ah(t.ems(0x4400, In().bx(1).dx(handle))) == 0 && std::memcmp(frame, "page 1", 6) == 0);
    CHECK(ah(t.ems(0x4800, In().dx(handle))) == 0 && std::memcmp(frame, "page 0", 6) == 0);
    CHECK(ah(t.ems(0x4800, In().dx(handle))) == 0x8e);

    // 4Eh: the map to ES:DI, then from DS:SI after a change.
    CHECK((t.ems(0x4e03).ax & 0xff) == 16);
    CHECK(ah(t.ems(0x4e00, In().di(kData))) == 0);
    CHECK(ah(t.ems(0x4400, In().bx(1).dx(handle))) == 0);
    CHECK(ah(t.ems(0x4e01, In().si(kData))) == 0 && std::memcmp(frame, "page 0", 6) == 0);

    // 50h: two pages by segment.
    t.put16(kLinear + kData + 0x40, 1);
    t.put16(kLinear + kData + 0x42, 0xe400);
    t.put16(kLinear + kData + 0x44, 0);
    t.put16(kLinear + kData + 0x46, 0xe800);
    CHECK(ah(t.ems(0x5001, In().cx(2).dx(handle).si(kData + 0x40))) == 0);
    CHECK(std::memcmp(frame + 0x4000, "page 1", 6) == 0 && std::memcmp(frame + 0x8000, "page 0", 6) == 0);

    CHECK(w(t.ems(0x4b00).bx) == 2 && w(t.ems(0x4c00, In().dx(handle)).bx) == 4);
    r = t.ems(0x4d00, In().di(kData));
    CHECK(w(r.bx) == 2 && t.memory()[kLinear + kData + 4] == handle && t.memory()[kLinear + kData + 6] == 4);
    r = t.ems(0x5100, In().bx(8).dx(handle));
    CHECK(ah(r) == 0 && w(r.bx) == 8 && w(t.ems(0x4200).bx) == 120);
    CHECK(ah(t.ems(0x4500, In().dx(handle))) == 0 && w(t.ems(0x4b00).bx) == 1 && w(t.ems(0x4200).bx) == 128);
}

// 57h's moves and exchanges between conventional and expanded memory;
// names; the frame's pages and the hardware; what isn't there.
void testEmsMovesAndNames() {
    Machine t("ems-moves", 0, 1024);
    const uint16_t handle = w(t.ems(0x4300, In().bx(4)).dx);
    const auto region = [&](uint32_t length, uint8_t fromType, uint16_t fromHandle, uint16_t fromOffset,
                            uint16_t fromPlace, uint8_t toType, uint16_t toHandle, uint16_t toOffset,
                            uint16_t toPlace) {
        const uint32_t at = kLinear + kData;
        t.put32(at, length);
        t.put(at + 4, {fromType});
        t.put16(at + 5, fromHandle);
        t.put16(at + 7, fromOffset);
        t.put16(at + 9, fromPlace);
        t.put(at + 11, {toType});
        t.put16(at + 12, toHandle);
        t.put16(at + 14, toOffset);
        t.put16(at + 16, toPlace);
    };
    // Across a page's end: 0700:0600h to the handle's page 1 at 3FFEh.
    t.put(kLinear + 0x600, {'e', 'm', 's', '4'});
    region(4, 0, 0, 0x600, kSegment, 1, handle, 0x3ffe, 1);
    CHECK(ah(t.ems(0x5700, In().si(kData))) == 0);
    CHECK(ah(t.ems(0x4400, In().bx(2).dx(handle))) == 0);
    CHECK(t.memory()[0xe0000] == 's' && t.memory()[0xe0001] == '4');
    // Exchanged with conventional memory at 0700:0700h.
    t.put(kLinear + 0x700, {'a', 'b', 'c', 'd'});
    region(4, 0, 0, 0x700, kSegment, 1, handle, 0x3ffe, 1);
    CHECK(ah(t.ems(0x5701, In().si(kData))) == 0);
    CHECK(std::memcmp(t.memory().data() + kLinear + 0x700, "ems4", 4) == 0);
    CHECK(t.memory()[0xe0000] == 'c' && t.memory()[0xe0001] == 'd'); // the frame shows it
    region(8, 1, handle, 0, 0, 1, handle, 4, 0);
    CHECK(ah(t.ems(0x5700, In().si(kData))) == 0x92); // overlapping: moved, and said so
    CHECK(ah(t.ems(0x5701, In().si(kData))) == 0x97);
    region(16, 1, handle, 0x4000, 0, 0, 0, 0, 0);
    CHECK(ah(t.ems(0x5700, In().si(kData))) == 0x95);
    region(0x10000, 1, handle, 0, 3, 0, 0, 0, 0x7000);
    CHECK(ah(t.ems(0x5700, In().si(kData))) == 0x93);
    region(0x200000, 0, 0, 0, 0, 0, 0, 0, 0);
    CHECK(ah(t.ems(0x5700, In().si(kData))) == 0x96);

    t.put(kLinear + 0x500, {'G', 'A', 'M', 'E', 0, 0, 0, 0});
    CHECK(ah(t.ems(0x5301, In().dx(handle).si(0x500))) == 0);
    const Regs found = t.ems(0x5401, In().si(0x500));
    CHECK(ah(found) == 0 && w(found.dx) == handle);
    const uint16_t other = w(t.ems(0x4300, In().bx(1)).dx);
    CHECK(ah(t.ems(0x5301, In().dx(other).si(0x500))) == 0xa1);
    CHECK(ah(t.ems(0x5300, In().dx(handle).di(0x510))) == 0 &&
          std::memcmp(t.memory().data() + kLinear + 0x510, "GAME", 4) == 0);
    CHECK(w(t.ems(0x5402).bx) == 255);

    Regs r = t.ems(0x5800, In().di(kData));
    CHECK(w(r.cx) == 4 && t.memory()[kLinear + kData + 12] == 0x00 && t.memory()[kLinear + kData + 13] == 0xec);
    r = t.ems(0x5901, {});
    CHECK(w(r.bx) == 59 && w(r.dx) == 64);
    CHECK(ah(t.ems(0x5d00)) == 0xa4);
    CHECK(ah(t.ems(0x5b00)) == 0x84 && t.unsupported == std::vector<uint16_t>{0x5b00});
}

} // namespace

static const reluva::test::Suite kXms("common.unit.xms",
                                      {
                                          {"found", [](const std::filesystem::path &) { testFound(); }},
                                          {"hma and a20", [](const std::filesystem::path &) { testXmsHmaAndA20(); }},
                                          {"blocks", [](const std::filesystem::path &) { testXmsBlocks(); }},
                                          {"limits", [](const std::filesystem::path &) { testXmsLimits(); }},
                                      });
static const reluva::test::Suite
    kEms("common.unit.ems", {
                                {"pages", [](const std::filesystem::path &) { testEmsPages(); }},
                                {"moves and names", [](const std::filesystem::path &) { testEmsMovesAndNames(); }},
                            });
