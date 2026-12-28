// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Phar Lap programs on the 32-bit machine (docs/common/dos/pharlap.md,
// docs/common/p3.md): the P3 format, bare and after a stub, packed and
// not, and what's refused; and a program, packed, that makes the calls
// Transport Tycoon's demo makes, its answers checked against the host's
// own state.
//
//   reluva-tests common.unit.dos_pharlap

#include "common/p3.h"
#include "emulation/dos/machine.h"
#include "emulation/pc/clock.h"
#include "tests/support/test.h"

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

using namespace reluva;
namespace stdfs = std::filesystem;
using Cpu = x86::Cpu;
using Bytes = std::vector<uint8_t>;

struct Folder {
    stdfs::path root;
    explicit Folder(const stdfs::path &at) : root(at) {
        stdfs::remove_all(root);
        stdfs::create_directories(root / "c");
    }
    ~Folder() {
        std::error_code e;
        stdfs::remove_all(root, e);
    }
    void put(const stdfs::path &path, const Bytes &bytes) const {
        std::ofstream(root / path, std::ios::binary)
            .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    }
};

void put16(Bytes &b, size_t at, uint32_t v) {
    b[at] = uint8_t(v);
    b[at + 1] = uint8_t(v >> 8);
}

void put32(Bytes &b, size_t at, uint32_t v) {
    put16(b, at, v);
    put16(b, at + 2, v >> 16);
}

struct P3File {
    Bytes stored; // the load image as the file has it
    uint32_t memoryBytes = 0;
    bool packed = false;
    uint32_t eip = 0;
    uint32_t esp = 0;
    uint32_t extraPages = 1;
    bool stub = false;
    char kind = '3';
    uint32_t level = 1;
    uint32_t relocations = 0;
};

// A P3 file as the demo's has it: the header's 180h bytes, then the image.
Bytes p3(const P3File &f) {
    const size_t at = f.stub ? 0x40 : 0;
    Bytes b(at + 0x180, 0);
    if (f.stub) {
        b[0] = 'M';
        b[1] = 'Z';
        put32(b, 0x3c, uint32_t(at));
    }
    b[at] = 'P';
    b[at + 1] = uint8_t(f.kind);
    put16(b, at + 2, f.level);
    put16(b, at + 4, 0x180);
    put32(b, at + 6, uint32_t(0x180 + f.stored.size()));
    put32(b, at + 0x18, f.relocations);
    put32(b, at + 0x26, 0x180);
    put32(b, at + 0x2a, uint32_t(f.stored.size()));
    put32(b, at + 0x56, f.extraPages);
    put32(b, at + 0x5a, f.extraPages);
    put32(b, at + 0x62, f.esp);
    put32(b, at + 0x68, f.eip);
    put16(b, at + 0x72, f.packed ? 1 : 0);
    put32(b, at + 0x74, f.memoryBytes);
    b.insert(b.end(), f.stored.begin(), f.stored.end());
    return b;
}

// Packed as the demo's image is: runs of zeros as a block of their own,
// the rest as they are.
Bytes pack(const Bytes &image) {
    Bytes out;
    for (size_t i = 0; i < image.size();) {
        size_t zeros = 0;
        while (i + zeros < image.size() && image[i + zeros] == 0 && zeros < 0x7fff)
            ++zeros;
        if (zeros >= 8) {
            out.push_back(uint8_t(zeros));
            out.push_back(uint8_t(0x80 | zeros >> 8));
            out.push_back(0);
            i += zeros;
            continue;
        }
        size_t n = 0;
        while (i + n < image.size() && n < 0x7fff &&
               !(image[i + n] == 0 && i + n + 8 <= image.size() &&
                 std::all_of(image.begin() + ptrdiff_t(i + n), image.begin() + ptrdiff_t(i + n + 8),
                             [](uint8_t c) { return c == 0; })))
            ++n;
        out.push_back(uint8_t(n));
        out.push_back(uint8_t(n >> 8));
        out.insert(out.end(), image.begin() + ptrdiff_t(i), image.begin() + ptrdiff_t(i + n));
        i += n;
    }
    return out;
}

void testFormat() {
    // Unpacked, after a stub.
    P3File f;
    f.stored = {0x90, 0x90, 0xeb, 0xfe};
    f.memoryBytes = 4;
    f.eip = 2;
    f.esp = 4;
    f.stub = true;
    Bytes file = p3(f);
    P3Image image;
    CHECK(!parseP3(file, image));
    CHECK(image.start == 0x40 && image.imageOffset == 0x40 + 0x180 && image.imageBytes == 4 && !image.packed);
    CHECK(image.eip == 2 && image.esp == 4 && image.minimumExtra == 1 && image.maximumExtra == 1);
    Bytes loaded;
    CHECK(!loadP3(file, image, loaded) && loaded == f.stored);

    // Packed, bare: as they are, zeros, and a string repeated (3 bytes of a 2-byte one).
    f = P3File{};
    f.stored = {0x02, 0x00, 0xaa, 0xbb, 0x05, 0x80, 0x00, 0x03, 0x80, 0x02, 0x12, 0x34};
    f.memoryBytes = 10;
    f.packed = true;
    file = p3(f);
    CHECK(!parseP3(file, image) && image.packed && image.memoryBytes == 10);
    CHECK(!loadP3(file, image, loaded));
    CHECK((loaded == Bytes{0xaa, 0xbb, 0, 0, 0, 0, 0, 0x12, 0x34, 0x12}));
    // The header saying more, or less, than the blocks make.
    f.memoryBytes = 11;
    file = p3(f);
    CHECK(!parseP3(file, image) && loadP3(file, image, loaded).message.find("smaller") != std::string::npos);
    f.memoryBytes = 9;
    file = p3(f);
    CHECK(!parseP3(file, image) && loadP3(file, image, loaded).message.find("larger") != std::string::npos);

    // Refused, each with what it is.
    const auto refused = [&](P3File g, const std::string &says) {
        g.stored = {0xeb, 0xfe};
        g.memoryBytes = 2;
        P3Image i;
        return parseP3(p3(g), i).message.find(says) != std::string::npos;
    };
    P3File g;
    g.stored = {0xeb, 0xfe};
    g.memoryBytes = 2;
    CHECK(!parseP3(p3(g), image)); // as the cases below are but for what each changes
    g.kind = '2';
    CHECK(refused(g, "286"));
    g = P3File{};
    g.level = 2;
    CHECK(refused(g, "segments"));
    g = P3File{};
    g.relocations = 8;
    CHECK(refused(g, "relocations"));
    g = P3File{};
    g.eip = 2;
    CHECK(refused(g, "outside"));
    const Bytes notOne = {'M', 'Z', 0, 0};
    CHECK(parseP3(notOne, image).message == "not a Phar Lap program");
}

// Where the program keeps things, in its own addresses.
constexpr uint32_t kData = 0x1000;
constexpr uint32_t kConfiguration = kData + 0x100; // 2526h's, 200h bytes
constexpr uint32_t kRealBlock = kData + 0x40;      // 2511h's
constexpr uint32_t kCallBlock = kData + 0x60;      // 2510h's
constexpr uint32_t kImageBytes = 0x2000;

Bytes program() {
    Bytes code;
    const auto bytes = [&](std::initializer_list<uint8_t> b) { code.insert(code.end(), b); };
    const auto imm32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i)
            code.push_back(uint8_t(v >> (8 * i)));
    };
    const auto call = [&](uint16_t ax) {
        bytes({0x66, 0xb8, uint8_t(ax), uint8_t(ax >> 8), 0xcd, 0x21}); // mov ax, ax; int 21h
    };
    const auto at = [&](std::initializer_list<uint8_t> op, uint32_t offset) {
        bytes(op);
        imm32(offset);
    };
    at({0x8c, 0x1d}, kData + 0x00); // mov [0], ds
    at({0x8c, 0x0d}, kData + 0x02); // mov [2], cs
    // 2526h: the configuration at DS:EBX, ECX's buffer
    at({0xbb}, kConfiguration);
    at({0xb9}, kData + 0x300);
    call(0x2526);
    // 2502h: interrupt 21h's handler
    bytes({0xb1, 0x21});
    call(0x2502);
    at({0x89, 0x1d}, kData + 0x04);
    at({0x8c, 0x05}, kData + 0x08);
    // 2504h then 2502h: 61h's set to DS:1234h, and read back
    bytes({0xb1, 0x61});
    at({0xba}, 0x1234);
    call(0x2504);
    bytes({0xb1, 0x61});
    call(0x2502);
    at({0x89, 0x1d}, kData + 0x0c);
    at({0x8c, 0x05}, kData + 0x10);
    // 2511h: DOS's version, from real mode
    at({0xba}, kRealBlock);
    call(0x2511);
    at({0xa3}, kData + 0x14);
    // 48h: two pages, a dword at the second's end, then 49h
    bytes({0xb4, 0x48});
    at({0xbb}, 2);
    bytes({0xcd, 0x21});
    at({0x66, 0xa3}, kData + 0x18);
    at({0x0f, 0x92, 0x05}, kData + 0x1a); // setc
    bytes({0x8e, 0xc0});                  // mov es, ax
    at({0x26, 0xc7, 0x05}, 0x1ffc);       // mov dword es:[1FFCh], ...
    imm32(0xabcd1234);
    bytes({0xb4, 0x49, 0xcd, 0x21});
    at({0x0f, 0x92, 0x05}, kData + 0x1b);
    // 34h, the first megabyte: COM1's port from the BIOS's data
    bytes({0x66, 0xb8, 0x37, 0x00, 0x8e, 0xe0}); // mov ax, 37h; mov fs, ax
    at({0x64, 0xa1}, 0x400);                     // mov eax, fs:[400h]
    at({0xa3}, kData + 0x20);
    // 2517h: the DOS buffer
    call(0x2517);
    at({0x89, 0x1d}, kData + 0x24);
    at({0x89, 0x0d}, kData + 0x28);
    at({0x89, 0x15}, kData + 0x2c);
    at({0x8c, 0x05}, kData + 0x30);
    // 250Ch: the hardware interrupts' vectors
    call(0x250c);
    at({0x66, 0xa3}, kData + 0x34);
    // 250Eh: interrupt 11h's own handler, its address from the real-mode table
    at({0x64, 0x8b, 0x1d}, 0x11 * 4); // mov ebx, fs:[44h]
    bytes({0x31, 0xc9});              // xor ecx, ecx
    call(0x250e);
    at({0x66, 0xa3}, kData + 0x38);
    // 2510h to code that isn't a vector's, and a call Phar Lap hasn't: both refused
    at({0xbb}, 0x12345678);
    at({0xba}, kCallBlock);
    call(0x2510);
    at({0x0f, 0x92, 0x05}, kData + 0x3a);
    call(0x2599);
    at({0x0f, 0x92, 0x05}, kData + 0x3b);
    bytes({0xc6, 0x05}); // mov byte [3Ch], 1: done
    imm32(kData + 0x3c);
    code.push_back(1);
    bytes({0xeb, 0xfe});

    Bytes image(kImageBytes, 0);
    std::copy(code.begin(), code.end(), image.begin());
    put16(image, kRealBlock, 0x21);
    put32(image, kRealBlock + 0x0a, 0x3000);
    return image;
}

dos::Machine::Settings settings(const Folder &f) {
    dos::Machine::Settings s;
    s.memoryBytes = 16u << 20;
    s.instructionsPerSecond = 10000000;
    s.drives['C'] = f.root / "c";
    s.writes = f.root / "writes";
    s.program = "C:\\GAME.EXE";
    return s;
}

void testProgram(const stdfs::path &tmp) {
    const Folder f(tmp / "pharlap");
    const Bytes image = program();
    P3File file;
    file.stored = pack(image);
    file.packed = true;
    file.memoryBytes = kImageBytes;
    file.esp = kImageBytes;
    file.stub = true;
    CHECK(file.stored.size() < image.size() / 2);
    f.put("c/GAME.EXE", p3(file));
    dos::Machine m(settings(f));
    std::vector<std::string> refused;
    m.dos().onUnsupported = [&](uint8_t ah, uint8_t al) {
        refused.push_back(std::to_string(ah) + ":" + std::to_string(al));
    };
    CHECK(!m.load());
    CHECK(!m.run(pc::kClockRate / 20));
    CHECK(!m.ended());
    Cpu &cpu = m.cpu();
    const uint32_t base = m.objects()[0];
    const auto read16 = [&](uint32_t at) { return cpu.read16(base + at); };
    const auto read32 = [&](uint32_t at) { return cpu.read32(base + at); };
    CHECK(cpu.read8(base + kData + 0x3c) == 1);
    // Its image unpacked, at the start of the block, which CS and DS cover.
    for (uint32_t i = 0; i < 0x40; ++i)
        CHECK(cpu.read8(base + i) == image[i]);
    const uint16_t ds = read16(kData + 0x00);
    const uint16_t cs = read16(kData + 0x02);
    CHECK(m.dpmi().descriptor(ds) && m.dpmi().descriptor(ds)->base == base);
    CHECK(m.dpmi().descriptor(cs) && m.dpmi().descriptor(cs)->base == base);
    // 2526h: its selectors and the first megabyte's, and TNT's version.
    CHECK(read16(kConfiguration + 0x100) == cs && read16(kConfiguration + 0x102) == ds);
    CHECK(read16(kConfiguration + 0x108) == 0x37 && read32(kConfiguration + 0x0c) == 6);
    // 2502h: the host's handler for interrupt 21h; 2504h's set and read back.
    CHECK(read16(kData + 0x08) == dos::Dpmi::kCode);
    CHECK(read32(kData + 0x0c) == 0x1234 && read16(kData + 0x10) == ds);
    // 2511h: DOS's version, in EAX and the block.
    const uint32_t version = uint32_t(m.dos().versionMinor << 8 | m.dos().versionMajor);
    CHECK(read32(kData + 0x14) == version && read32(kRealBlock + 0x0a) == version);
    // 48h's segment, written at its end, and freed.
    const uint16_t segment = read16(kData + 0x18);
    CHECK(segment != 0 && cpu.read8(base + kData + 0x1a) == 0 && cpu.read8(base + kData + 0x1b) == 0);
    CHECK(m.dpmi().descriptor(segment) == nullptr);
    // 37h: the first megabyte, from 0.
    CHECK(read32(kData + 0x20) == cpu.read32(0x400));
    // 2517h: the buffer, in DOS memory, as both addresses have it.
    const uint16_t buffer = read16(kData + 0x30);
    const dos::Dpmi::Descriptor *b = m.dpmi().descriptor(buffer);
    CHECK(b && b->base < 0xa0000 && read32(kData + 0x24) == 0);
    CHECK(read32(kData + 0x28) == (b->base >> 4) << 16 && read32(kData + 0x2c) == dos::PharLap::kBufferBytes);
    // 250Ch: IRQ 0's vector in AL, IRQ 8's in AH.
    CHECK(read16(kData + 0x34) == 0x7008);
    // 250Eh: interrupt 11h's answer, the BIOS's equipment word.
    CHECK(read16(kData + 0x38) == cpu.read16(0x410));
    // Refused: 2510h to real-mode code, and 2599h.
    CHECK(cpu.read8(base + kData + 0x3a) == 1 && cpu.read8(base + kData + 0x3b) == 1);
    CHECK((refused == std::vector<std::string>{"37:16", "37:153"}));
    CHECK(m.whyNotSaved() == "it's a Phar Lap program");
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.dos_pharlap",
                                        {
                                            {"the P3 format", [](const stdfs::path &) { testFormat(); }},
                                            {"a Phar Lap program", testProgram},
                                        });
