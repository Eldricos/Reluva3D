// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// DOS for real-mode programs (src/emulation/dos/kernel.cpp), with
// hand-encoded programs on the 16-bit processor in real mode: a COM and
// an MZ loaded with their PSP and environment, memory's blocks allocated,
// freed and resized, a child run and one kept resident, overlays, a
// program's own interrupt 21h chaining to DOS's, and what fails.
//
//   reluva-tests common.unit.real_dos

#include "emulation/dos/files.h"
#include "emulation/dos/interrupt21.h"
#include "emulation/dos/kernel.h"
#include "emulation/x86/cpu16.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace {

using namespace reluva;
namespace stdfs = std::filesystem;
using x86::Cpu16;
using RunEnd = Cpu16::RunEnd;

using Bytes = std::vector<uint8_t>;

// A COM program's bytes: its code at 100h, and data at the addresses given.
Bytes com(const Bytes &code, const std::map<uint16_t, std::string> &data = {}) {
    Bytes image = code;
    for (const auto &[at, text] : data) {
        const size_t offset = at - 0x100u;
        if (image.size() < offset + text.size())
            image.resize(offset + text.size(), 0);
        std::memcpy(image.data() + offset, text.data(), text.size());
    }
    return image;
}

// An MZ: a 32-byte header with its relocations, then `image`.
Bytes mz(const Bytes &image, const std::vector<std::pair<uint16_t, uint16_t>> &relocations, uint16_t minimum,
         uint16_t maximum, uint16_t ss, uint16_t sp) {
    Bytes f(0x20, 0);
    const auto put = [&](size_t at, uint16_t v) {
        f[at] = uint8_t(v);
        f[at + 1] = uint8_t(v >> 8);
    };
    const size_t size = 0x20 + image.size();
    f[0] = 'M';
    f[1] = 'Z';
    put(0x02, uint16_t(size % 512));
    put(0x04, uint16_t((size + 511) / 512));
    put(0x06, uint16_t(relocations.size()));
    put(0x08, 2);
    put(0x0a, minimum);
    put(0x0c, maximum);
    put(0x0e, ss);
    put(0x10, sp);
    put(0x18, 0x1c);
    CHECK(relocations.size() <= 1);
    for (const auto &[offset, segment] : relocations) {
        put(0x1c, offset);
        put(0x1e, segment);
    }
    f.insert(f.end(), image.begin(), image.end());
    return f;
}

struct Dos {
    stdfs::path root;
    Cpu16 cpu{0x110000};
    dos::Files files;
    dos::Interrupt21 i21{files};
    dos::Kernel kernel;
    std::string out;
    std::vector<std::pair<uint8_t, uint8_t>> unsupported;

    explicit Dos(const std::string &name, dos::Kernel::Settings settings = {})
        : root(stdfs::temp_directory_path() / ("reluva-real-dos-" + name)), kernel(i21, files, settings) {
        stdfs::remove_all(root);
        stdfs::create_directories(root);
        cpu.setRealMode(0xf800);
        files.mapPath = [this](const std::string &path, bool) -> std::optional<stdfs::path> {
            if (!path.starts_with("C:\\"))
                return std::nullopt;
            return root / path.substr(3);
        };
        i21.output = [this](std::string_view t) { out += t; };
        i21.onUnsupported = [this](uint8_t ah, uint8_t al) { unsupported.emplace_back(ah, al); };
        kernel.start(cpu);
    }
    ~Dos() {
        std::error_code e;
        stdfs::remove_all(root, e);
    }
    void put(const std::string &name, const Bytes &bytes) const {
        std::ofstream(root / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    }
    void load(const std::string &name, const std::string &tail = "") {
        const Error e = kernel.load(cpu, "C:\\" + name, tail, {"PATH=C:\\"});
        CHECK(!e);
        if (e)
            std::fprintf(stderr, "  %s\n", e.message.c_str());
    }
    RunEnd run() {
        for (int i = 0; i < 100; ++i) {
            RunEnd end = RunEnd::kSlice;
            const Error e = cpu.run(1000000, end);
            CHECK(!e);
            if (e) {
                std::fprintf(stderr, "  %s\n", e.message.c_str());
                return end;
            }
            if (end != RunEnd::kSlice)
                return end;
        }
        return RunEnd::kSlice;
    }
    uint8_t byte(uint16_t segment, uint16_t offset) const { return cpu.memory()[(uint32_t(segment) << 4) + offset]; }
    uint16_t word(uint16_t segment, uint16_t offset) const {
        return uint16_t(byte(segment, offset) | byte(segment, uint16_t(offset + 1)) << 8);
    }
    std::string text(uint16_t segment, uint16_t offset, size_t size) const {
        return {reinterpret_cast<const char *>(cpu.memory().data()) + (uint32_t(segment) << 4) + offset, size};
    }
    // The memory control blocks: segment, mark, owner and size.
    struct Block {
        uint16_t at;
        char mark;
        uint16_t owner;
        uint16_t size;
    };
    std::vector<Block> blocks() const {
        std::vector<Block> all;
        for (uint16_t at = 0x100;;) {
            all.push_back({at, char(byte(at, 0)), word(at, 1), word(at, 3)});
            if (all.back().mark != 'M' || all.size() > 50)
                return all;
            at = uint16_t(at + all.back().size + 1);
        }
    }
};

// A COM program: its registers, PSP, environment, FCBs and blocks as
// DOS starts it; what it writes; its end; and RET to its PSP's INT 20h.
void testCom() {
    Dos d("com");
    // mov ah, 9; mov dx, 180h; int 21h
    // mov ah, 40h; mov bx, 1; mov cx, 1; mov dx, 184h; int 21h
    // mov ax, 4C07h; int 21h
    d.put("HELLO.COM", com({0xb4, 0x09, 0xba, 0x80, 0x01, 0xcd, 0x21, 0xb4, 0x40, 0xbb, 0x01, 0x00, 0xb9,
                            0x01, 0x00, 0xba, 0x84, 0x01, 0xcd, 0x21, 0xb8, 0x07, 0x4c, 0xcd, 0x21},
                           {{0x180, "hi$"}, {0x184, "!"}}));
    d.load("HELLO.COM", " FILE.TXT b:x.*");
    const uint16_t psp = d.kernel.psp();
    CHECK(d.cpu.segment(Cpu16::CS) == psp && d.cpu.segment(Cpu16::DS) == psp && d.cpu.segment(Cpu16::SS) == psp);
    CHECK(d.cpu.ip == 0x100 && d.cpu.get16(Cpu16::SP) == 0xfffe && d.word(psp, 0xfffe) == 0);
    CHECK(d.byte(psp, 0) == 0xcd && d.byte(psp, 1) == 0x20 && d.word(psp, 2) == 0xa000);
    CHECK(d.word(psp, 0x16) == psp && d.byte(psp, 0x18) == 1 && d.byte(psp, 0x1b) == 0 && d.byte(psp, 0x1d) == 0xff);
    CHECK(d.text(psp, 0x50, 3) == "\xcd\x21\xcb");
    CHECK(d.byte(psp, 0x80) == 15 && d.text(psp, 0x81, 16) == " FILE.TXT b:x.*\r");
    CHECK(d.text(psp, 0x5c, 12) == std::string("\0FILE    TXT", 12) && d.text(psp, 0x6c, 12) == "\x02X       ???");
    const uint16_t environment = d.word(psp, 0x2c);
    CHECK(d.text(environment, 0, 25) == std::string("PATH=C:\\\0\0\x01\0C:\\HELLO.COM\0", 25));
    const std::vector<Dos::Block> b = d.blocks();
    CHECK(b.size() == 2 && b[0].at == 0x100 && b[0].owner == psp && b[1].at == psp - 1 && b[1].mark == 'Z');
    CHECK(d.text(uint16_t(psp - 1), 8, 6) == std::string("HELLO\0", 6));
    CHECK(d.run() == RunEnd::kYield && d.out == "hi!" && d.kernel.exitCode() == 7 && !d.kernel.resident());
    CHECK(d.run() == RunEnd::kHalted); // and it stays ended

    Dos r("ret");
    r.put("RET.COM", {0xc3});
    r.load("RET.COM");
    CHECK(r.run() == RunEnd::kYield && r.kernel.exitCode() == 0);
}

// An MZ program: its image relocated a paragraph past its PSP, its
// stack and start from its header, its block cut to what it asks for.
void testMz() {
    Dos d("mz");
    // mov ax, 0002h (relocated); mov ds, ax; mov ah, 9; mov dx, 0; int 21h; mov ax, 4C00h; int 21h
    Bytes image = {0xb8, 0x02, 0x00, 0x8e, 0xd8, 0xb4, 0x09, 0xba, 0x00,
                   0x00, 0xcd, 0x21, 0xb8, 0x00, 0x4c, 0xcd, 0x21};
    image.resize(0x20, 0x90);
    const std::string text = "mz$";
    image.insert(image.end(), text.begin(), text.end());
    image.resize(0x30, 0);
    d.put("GAME.EXE", mz(image, {{1, 0}}, 0x10, 0x100, 3, 0x100));
    d.load("GAME.EXE");
    const uint16_t psp = d.kernel.psp();
    const auto load = uint16_t(psp + 0x10);
    CHECK(d.cpu.segment(Cpu16::CS) == load && d.cpu.ip == 0 && d.cpu.segment(Cpu16::DS) == psp);
    CHECK(d.cpu.segment(Cpu16::SS) == load + 3 && d.cpu.get16(Cpu16::SP) == 0x100);
    CHECK(d.word(load, 1) == load + 2);
    const std::vector<Dos::Block> b = d.blocks();
    CHECK(b.size() == 3 && b[1].size == 0x10 + 3 + 0x100 && b[2].owner == 0 && b[2].mark == 'Z');
    CHECK(d.word(psp, 2) == psp + 0x113);
    CHECK(d.run() == RunEnd::kYield && d.out == "mz" && d.kernel.exitCode() == 0);
}

// 48h, 49h and 4Ah: a block after the program's once it has shrunk,
// the largest when there's too little, a free block taken back, and a
// block grown too far.
void testMemory() {
    Dos d("memory");
    d.put("MEM.COM",
          com({0xb4, 0x4a, 0xbb, 0x00, 0x10, 0xcd, 0x21, 0x9c, 0x58, 0xa3, 0x00, 0x02,             // shrink to 1000h
               0xb4, 0x48, 0xbb, 0x00, 0x01, 0xcd, 0x21, 0xa3, 0x02, 0x02,                         // allocate 100h
               0xb4, 0x48, 0xbb, 0xff, 0xff, 0xcd, 0x21, 0xa3, 0x04, 0x02, 0x89, 0x1e, 0x06, 0x02, // too many
               0x8e, 0x06, 0x02, 0x02, 0xb4, 0x49, 0xcd, 0x21, 0x9c, 0x58, 0xa3, 0x08, 0x02,       // free it
               0xb4, 0x48, 0xbb, 0xff, 0xff, 0xcd, 0x21, 0x89, 0x1e, 0x0a, 0x02,                   // the largest
               0x8c, 0xc8, 0x8e, 0xc0, 0xb4, 0x4a, 0xbb, 0x00, 0xf0, 0xcd, 0x21,                   // grow too far
               0xa3, 0x0c, 0x02, 0x89, 0x1e, 0x0e, 0x02, 0xb8, 0x00, 0x4c, 0xcd, 0x21}));
    d.load("MEM.COM");
    const uint16_t psp = d.kernel.psp();
    CHECK(d.run() == RunEnd::kYield);
    CHECK(!(d.word(psp, 0x200) & Cpu16::CF));
    CHECK(d.word(psp, 0x202) == psp + 0x1001);
    CHECK(d.word(psp, 0x204) == 8 && d.word(psp, 0x206) == 0xa000 - psp - 0x1102);
    CHECK(!(d.word(psp, 0x208) & Cpu16::CF) && d.word(psp, 0x20a) == 0xa000 - psp - 0x1001);
    CHECK(d.word(psp, 0x20c) == 8 && d.word(psp, 0x20e) == 0xa000 - psp);
}

// 4B00h runs a child with its tail; its open file is closed at its end,
// its memory taken back, and 4Dh gives its code; 31h keeps one resident.
void testExec() {
    Dos d("exec");
    Bytes code = {
        0xb4, 0x4a, 0xbb, 0x00, 0x01, 0xcd, 0x21,                         // shrink to 100h
        0xc7, 0x06, 0x00, 0x02, 0x00, 0x00, 0xc7, 0x06, 0x02, 0x02,       // the block: the environment the parent's,
        0x10, 0x02, 0x8c, 0x0e, 0x04, 0x02,                               // the tail at CS:210h
        0xb8, 0x00, 0x4b, 0xba, 0x20, 0x02, 0xbb, 0x00, 0x02, 0xcd, 0x21, // exec CHILD.COM
        0x9c, 0x58, 0xa3, 0x30, 0x02, 0xb4, 0x4d, 0xcd, 0x21, 0xa3, 0x32,
        0x02, 0xb4, 0x3e, 0xbb, 0x05, 0x00, 0xcd, 0x21, 0xa3, 0x34, 0x02, // close handle 5: the child's, closed
        0xb8, 0x00, 0x4b, 0xba, 0x50, 0x02, 0xbb, 0x00, 0x02, 0xcd, 0x21, // exec TSR.COM
        0xb4, 0x4d, 0xcd, 0x21, 0xa3, 0x36, 0x02, 0xb4, 0x09, 0xba, 0x40,
        0x02, 0xcd, 0x21, 0xb8, 0x00, 0x4c, 0xcd, 0x21};
    d.put("PARENT.COM", com(code, {{0x210, "\x04 abc\r"},
                                   {0x220, std::string("CHILD.COM\0", 10)},
                                   {0x250, std::string("TSR.COM\0", 8)},
                                   {0x240, "p$"}}));
    // mov ah, 9; mov dx, 180h; int 21h; its tail to handle 1; open CHILD.COM; mov ax, 4C2Ah; int 21h
    d.put("CHILD.COM", com({0xb4, 0x09, 0xba, 0x80, 0x01, 0xcd, 0x21, 0xb4, 0x40, 0xbb, 0x01, 0x00,
                            0x30, 0xed, 0x8a, 0x0e, 0x80, 0x00, 0xba, 0x81, 0x00, 0xcd, 0x21, 0xb8,
                            0x00, 0x3d, 0xba, 0x90, 0x01, 0xcd, 0x21, 0xb8, 0x2a, 0x4c, 0xcd, 0x21},
                           {{0x180, "c$"}, {0x190, std::string("CHILD.COM\0", 10)}}));
    d.put("TSR.COM", {0xb8, 0x05, 0x31, 0xba, 0x10, 0x00, 0xcd, 0x21}); // mov ax, 3105h; mov dx, 10h; int 21h
    d.load("PARENT.COM");
    const uint16_t psp = d.kernel.psp();
    CHECK(d.run() == RunEnd::kYield);
    CHECK(d.out == "c abcp" && d.kernel.exitCode() == 0);
    CHECK(!(d.word(psp, 0x230) & Cpu16::CF) && d.word(psp, 0x232) == 0x002a);
    CHECK(d.word(psp, 0x234) == dos::kBadHandle);
    CHECK(d.word(psp, 0x236) == 0x0305);
    // Kept: the resident one's PSP block of 10h paragraphs and its environment.
    int kept = 0;
    for (const Dos::Block &b : d.blocks())
        if (b.owner && b.owner != psp) {
            ++kept;
            CHECK(b.owner == b.at + 1 ? b.size == 0x10 : true);
        }
    CHECK(kept == 2);
}

// A program's own handler for 21h, set by 25h over the one 35h gave,
// chaining to DOS's with JMP FAR.
void testVectors() {
    Dos d("vectors");
    d.put("HOOK.COM", com({0xb8, 0x21, 0x35, 0xcd, 0x21, 0x89, 0x1e, 0x00, 0x02, 0x8c, 0x06, 0x02, 0x02, // the old one
                           0xb8, 0x21, 0x25, 0xba, 0x80, 0x01, 0xcd, 0x21,                               // its own
                           0xb4, 0x09, 0xba, 0x10, 0x02, 0xcd, 0x21,                                     // print
                           0xb8, 0x21, 0x25, 0xc5, 0x16, 0x00, 0x02, 0xcd, 0x21, 0x0e, 0x1f,             // the old back
                           0xb8, 0x00, 0x4c, 0xcd, 0x21},
                          {{0x180, std::string("\x2e\xff\x06\x04\x02\x2e\xff\x2e\x00\x02", 10)},
                           {0x210, "h$"}})); // inc cs:[204h]; jmp far
    d.load("HOOK.COM");
    const uint16_t psp = d.kernel.psp();
    const uint32_t dos = d.word(0, 0x86) << 16 | d.word(0, 0x84);
    CHECK(d.run() == RunEnd::kYield && d.out == "h");
    CHECK(d.word(psp, 0x204) == 2 && (uint32_t(d.word(psp, 0x202)) << 16 | d.word(psp, 0x200)) == dos);
    CHECK((uint32_t(d.word(0, 0x86)) << 16 | d.word(0, 0x84)) == dos &&
          d.byte(d.word(0, 0x86), d.word(0, 0x84)) == 0xcf);
}

// 4B03h: a file's bytes whole, and an MZ's image relocated by the factor.
void testOverlay() {
    Dos d("overlay");
    d.put("OVL.COM",
          com({0xb4, 0x4a, 0xbb, 0x00, 0x01, 0xcd, 0x21, 0xb4, 0x48, 0xbb, 0x10, 0x00, 0xcd, 0x21, 0xa3, 0x00, 0x02,
               0xa3, 0x04, 0x02, 0xa3, 0x06, 0x02, 0x40, 0xa3, 0x08, 0x02, 0xa3, 0x0a, 0x02, 0xb8, 0x03, 0x4b, 0xba,
               0x20, 0x02, 0xbb, 0x04, 0x02, 0xcd, 0x21, 0x9c, 0x58, 0xa3, 0x0c, 0x02, 0xb8, 0x03, 0x4b, 0xba, 0x30,
               0x02, 0xbb, 0x08, 0x02, 0xcd, 0x21, 0x9c, 0x58, 0xa3, 0x0e, 0x02, 0xb8, 0x00, 0x4c, 0xcd, 0x21},
              {{0x220, std::string("OVL.BIN\0", 8)}, {0x230, std::string("SUB.EXE\0", 8)}}));
    d.put("OVL.BIN", {0x11, 0x22});
    d.put("SUB.EXE", mz({0x05, 0x00}, {{0, 0}}, 0, 0, 0, 0));
    d.load("OVL.COM");
    const uint16_t psp = d.kernel.psp();
    CHECK(d.run() == RunEnd::kYield);
    const uint16_t at = d.word(psp, 0x200);
    CHECK(!(d.word(psp, 0x20c) & Cpu16::CF) && !(d.word(psp, 0x20e) & Cpu16::CF));
    CHECK(d.byte(at, 0) == 0x11 && d.word(uint16_t(at + 1), 0) == at + 1 + 5);
}

// What fails: a child that isn't there, loading without running, and a
// program too big for memory, or that isn't there.
void testErrors() {
    Dos d("errors");
    d.put("ERR.COM", com({0xb4, 0x4a, 0xbb, 0x00, 0x01, 0xcd, 0x21, 0xb8, 0x00, 0x4b, 0xba, 0x20, 0x02, 0xbb, 0x00,
                          0x02, 0xcd, 0x21, 0xa3, 0x32, 0x02, 0x9c, 0x58, 0xa3, 0x30, 0x02, 0xb8, 0x01, 0x4b, 0xba,
                          0x20, 0x02, 0xbb, 0x00, 0x02, 0xcd, 0x21, 0xa3, 0x34, 0x02, 0xb8, 0x00, 0x4c, 0xcd, 0x21},
                         {{0x220, std::string("NONE.COM\0", 9)}}));
    d.load("ERR.COM");
    const uint16_t psp = d.kernel.psp();
    CHECK(d.run() == RunEnd::kYield);
    CHECK((d.word(psp, 0x230) & Cpu16::CF) && d.word(psp, 0x232) == dos::kFileNotFound);
    CHECK(d.word(psp, 0x234) == dos::kInvalidFunction);
    using Asked = std::vector<std::pair<uint8_t, uint8_t>>;
    CHECK(d.unsupported == Asked({{0x4b, 0x01}}));

    Dos small("small", {0x0080, 0x0100, 0x1000});
    small.put("BIG.EXE", mz(Bytes(0x10, 0), {}, 0xf000, 0xffff, 0, 0x100));
    CHECK(small.kernel.load(small.cpu, "C:\\BIG.EXE", "", {}).message.find("error 8") != std::string::npos);
    CHECK(small.kernel.load(small.cpu, "C:\\NONE.EXE", "", {}).message.find("error 2") != std::string::npos);
    // The environment given back: free, till the next allocation joins it to the rest.
    for (const Dos::Block &b : small.blocks())
        CHECK(b.owner == 0);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.real_dos",
                                        {
                                            {"com", [](const std::filesystem::path &) { testCom(); }},
                                            {"mz", [](const std::filesystem::path &) { testMz(); }},
                                            {"memory", [](const std::filesystem::path &) { testMemory(); }},
                                            {"exec", [](const std::filesystem::path &) { testExec(); }},
                                            {"vectors", [](const std::filesystem::path &) { testVectors(); }},
                                            {"overlay", [](const std::filesystem::path &) { testOverlay(); }},
                                            {"errors", [](const std::filesystem::path &) { testErrors(); }},
                                        });
