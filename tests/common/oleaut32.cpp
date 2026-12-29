// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// OLE Automation among the XP-era calls in the x86 emulator, called as a
// program would: BSTRs, VARIANTs and safe arrays, by name and by ordinal;
// ole32's stream over a global block; OleLoadPicture's IPicture.
//
//   reluva-tests common.unit.oleaut32

#include "emulation/x86/com.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"
#include "image/image.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr const char *kAuto = "OLEAUT32.dll";
constexpr const char *kOle = "ole32.dll";
constexpr const char *kGdi = "GDI32.dll";
constexpr const char *kIPicture = "{7bf80980-bf32-101a-8bbb-00aa00300cab}";
constexpr const char *kIPictureDisp = "{7bf80981-bf32-101a-8bbb-00aa00300cab}";
constexpr const char *kIStream = "{0000000c-0000-0000-c000-000000000046}";

// VARTYPEs.
constexpr uint16_t kI2 = 2;
constexpr uint16_t kI4 = 3;
constexpr uint16_t kR8 = 5;
constexpr uint16_t kBstr = 8;
constexpr uint16_t kBool = 11;
constexpr uint16_t kVariant = 12;
constexpr uint16_t kUi1 = 17;

// What the program imports, as the stand-ins are given only to programs that import them.
const std::vector<std::string> kAutomation = {"SysAllocString",
                                              "SysAllocStringLen",
                                              "SysAllocStringByteLen",
                                              "SysReAllocString",
                                              "SysReAllocStringLen",
                                              "SysFreeString",
                                              "SysStringLen",
                                              "SysStringByteLen",
                                              "VariantInit",
                                              "VariantClear",
                                              "VariantCopy",
                                              "VariantChangeType",
                                              "VariantChangeTypeEx",
                                              "SafeArrayCreate",
                                              "SafeArrayCreateVector",
                                              "SafeArrayDestroy",
                                              "SafeArrayGetDim",
                                              "SafeArrayGetElemsize",
                                              "SafeArrayGetUBound",
                                              "SafeArrayGetLBound",
                                              "SafeArrayAccessData",
                                              "SafeArrayUnaccessData",
                                              "SafeArrayPutElement",
                                              "SafeArrayGetElement",
                                              "SafeArrayCopy",
                                              "SafeArrayPtrOfIndex",
                                              "LoadTypeLib",
                                              "OleLoadPicture",
                                              "OleLoadPicturePath",
                                              "#2",
                                              "#418"};
const std::vector<std::string> kStreams = {"CreateStreamOnHGlobal", "GetHGlobalFromStream"};

struct Harness {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    std::map<std::string, uint32_t> imported; // "DLL!name": what the loader bound
    Harness() {
        process.provideXpCalls();
        test::TestPe pe;
        pe.dll = false;
        pe.base = 0x400000;
        pe.imports = {{kAuto, kAutomation}, {kOle, kStreams}};
        const x86::Win32Process::Module *program = nullptr;
        CHECK(!process.load("game.exe", test::writePe(pe), program) && program);
        for (size_t i = 0; program && i < program->image.imports.size(); ++i)
            for (const auto &f : program->image.imports[i].functions)
                imported[pe.imports[i].first + "!" + f.name] = cpu.read32(program->base + f.iatRva);
    }
    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        const auto it = imported.find(std::string(dll) + "!" + name);
        const uint32_t at = it != imported.end() ? it->second : process.provided(dll, name);
        CHECK(at != 0);
        CHECK(!cpu.call(at, args, r));
        return r;
    }
    // A method of an interface pointer, by its place in the vtable.
    uint32_t method(uint32_t object, uint32_t index, std::vector<uint32_t> args) {
        args.insert(args.begin(), object);
        uint32_t r = 0;
        CHECK(!cpu.call(cpu.read32(cpu.read32(object) + 4 * index), args, r));
        return r;
    }
    uint32_t block(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0);
        return a;
    }
    uint32_t wide(const std::string &s) {
        const uint32_t a = block(uint32_t(2 * s.size() + 2));
        x86::writeWide(cpu, a, s, uint32_t(s.size() + 1));
        return a;
    }
    uint32_t guid(const std::string &text) {
        const uint32_t a = block(16);
        x86::ComHost::writeGuid(cpu, a, text);
        return a;
    }
    uint32_t bytes(const std::vector<uint8_t> &v) {
        const uint32_t a = block(uint32_t(v.size()));
        for (size_t i = 0; i < v.size(); ++i)
            cpu.write8(a + uint32_t(i), v[i]);
        return a;
    }
    std::string wideAt(uint32_t a) const { return x86::wideString(cpu, a); }
};

// A BMP of 2 by 2 pixels, 24 bits, bottom row first: red, green over blue, white.
std::vector<uint8_t> smallBmp() {
    std::vector<uint8_t> b(54 + 16, 0);
    const auto set32 = [&](size_t at, uint32_t v) {
        for (int i = 0; i < 4; ++i)
            b[at + size_t(i)] = uint8_t(v >> (8 * i));
    };
    b[0] = 'B';
    b[1] = 'M';
    set32(2, uint32_t(b.size()));
    set32(10, 54);
    set32(14, 40);
    set32(18, 2);
    set32(22, 2);
    b[26] = 1;
    b[28] = 24;
    const uint8_t rows[2][6] = {{255, 0, 0, 255, 255, 255}, {0, 0, 255, 0, 255, 0}}; // BGR, bottom row first
    for (int y = 0; y < 2; ++y)
        std::memcpy(&b[54 + size_t(y) * 8], rows[y], 6);
    return b;
}

// BSTRs: their length before them, their NUL after, by name and ordinal.
void testStrings() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t text = h.call(kAuto, "SysAllocString", {h.wide("hello")});
    CHECK(text && h.wideAt(text) == "hello" && cpu.read32(text - 4) == 10 && cpu.read16(text + 10) == 0);
    CHECK(h.call(kAuto, "SysStringLen", {text}) == 5 && h.call(kAuto, "SysStringByteLen", {text}) == 10);
    // By ordinal, as programs mostly import them; none before a program does.
    x86::Cpu other{4u << 20};
    x86::Win32Process none{other};
    none.provideXpCalls();
    CHECK(!none.provides(kAuto, "SysAllocString") && none.importable(kAuto, "#2"));
    CHECK(h.wideAt(h.call(kAuto, "#2", {h.wide("by number")})) == "by number");
    CHECK(h.imported["OLEAUT32.dll!#418"] != 0);
    const uint32_t cut = h.call(kAuto, "SysAllocStringLen", {h.wide("abcdef"), 3});
    CHECK(h.wideAt(cut) == "abc" && h.call(kAuto, "SysStringLen", {cut}) == 3);
    const uint32_t raw = h.call(kAuto, "SysAllocStringByteLen", {h.wide("xy"), 3});
    CHECK(h.call(kAuto, "SysStringByteLen", {raw}) == 3 && h.call(kAuto, "SysStringLen", {raw}) == 1);
    const uint32_t holder = h.block(4);
    cpu.write32(holder, text);
    CHECK(h.call(kAuto, "SysReAllocString", {holder, h.wide("again")}) == 1 && h.wideAt(cpu.read32(holder)) == "again");
    CHECK(h.call(kAuto, "SysReAllocStringLen", {holder, h.wide("twice"), 3}) == 1 &&
          h.wideAt(cpu.read32(holder)) == "twi");
    h.call(kAuto, "SysFreeString", {cpu.read32(holder)});
    h.call(kAuto, "SysFreeString", {0});
    CHECK(h.call(kAuto, "SysAllocString", {0}) == 0 && h.call(kAuto, "SysStringLen", {0}) == 0);
}

// VARIANTs: copied with their text, cleared, and changed between numbers,
// booleans and text; overflows and text that isn't a number refused.
void testVariants() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t a = h.block(16);
    const uint32_t b = h.block(16);
    cpu.write16(a, 0xffff);
    h.call(kAuto, "VariantInit", {a});
    CHECK(cpu.read16(a) == 0);
    cpu.write16(a, kBstr);
    cpu.write32(a + 8, h.call(kAuto, "SysAllocString", {h.wide("12.5")}));
    CHECK(h.call(kAuto, "VariantCopy", {b, a}) == 0 && cpu.read16(b) == kBstr);
    CHECK(cpu.read32(b + 8) != cpu.read32(a + 8) && h.wideAt(cpu.read32(b + 8)) == "12.5");
    // 12.5 rounds to the even 12; the change is made in place.
    CHECK(h.call(kAuto, "VariantChangeType", {b, b, 0, kI4}) == 0 && cpu.read16(b) == kI4 && cpu.read32(b + 8) == 12);
    CHECK(h.call(kAuto, "VariantChangeType", {b, a, 0, kR8}) == 0);
    double real = 0;
    const uint64_t bits = uint64_t(cpu.read32(b + 12)) << 32 | cpu.read32(b + 8);
    std::memcpy(&real, &bits, 8);
    CHECK(real == 12.5);
    CHECK(h.call(kAuto, "VariantChangeType", {b, b, 0, kBstr}) == 0 && h.wideAt(cpu.read32(b + 8)) == "12.5");
    cpu.write16(b, kI4);
    cpu.write32(b + 8, 300);
    CHECK(h.call(kAuto, "VariantChangeType", {a, b, 0, kUi1}) == 0x8002000au && cpu.read16(a) == kBstr);
    CHECK(h.call(kAuto, "VariantChangeType", {a, b, 0, kI2}) == 0 && cpu.read16(a) == kI2 && cpu.read16(a + 8) == 300);
    cpu.write32(b + 8, 0);
    CHECK(h.call(kAuto, "VariantChangeType", {a, b, 0, kBool}) == 0 && cpu.read16(a + 8) == 0);
    cpu.write16(b, kBool);
    cpu.write16(b + 8, 0xffff);
    CHECK(h.call(kAuto, "VariantChangeType", {a, b, 0, kBstr}) == 0 && h.wideAt(cpu.read32(a + 8)) == "-1");
    CHECK(h.call(kAuto, "VariantChangeTypeEx", {a, b, 0x409, 2, kBstr}) == 0 && h.wideAt(cpu.read32(a + 8)) == "True");
    cpu.write16(b, kBstr);
    cpu.write32(b + 8, h.call(kAuto, "SysAllocString", {h.wide("many")}));
    CHECK(h.call(kAuto, "VariantChangeType", {a, b, 0, kI4}) == 0x80020005u);
    CHECK(h.call(kAuto, "VariantClear", {a}) == 0 && cpu.read16(a) == 0);
    cpu.write16(a, 0x77);
    CHECK(h.call(kAuto, "VariantClear", {a}) == 0x80020008u);
}

// Safe arrays: bounds kept and asked for, elements put and got by their
// indexes, BSTRs copied, locks counted.
void testArrays() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t bounds = h.block(16);
    cpu.write32(bounds, 3); // the left dimension: 3 from 1
    cpu.write32(bounds + 4, 1);
    cpu.write32(bounds + 8, 2); // the right: 2 from 0
    const uint32_t array = h.call(kAuto, "SafeArrayCreate", {kI4, 2, bounds});
    CHECK(array && h.call(kAuto, "SafeArrayGetDim", {array}) == 2 &&
          h.call(kAuto, "SafeArrayGetElemsize", {array}) == 4);
    const uint32_t bound = h.block(4);
    CHECK(h.call(kAuto, "SafeArrayGetUBound", {array, 1, bound}) == 0 && cpu.read32(bound) == 3);
    CHECK(h.call(kAuto, "SafeArrayGetLBound", {array, 2, bound}) == 0 && cpu.read32(bound) == 0);
    CHECK(h.call(kAuto, "SafeArrayGetUBound", {array, 3, bound}) == 0x8002000bu);
    const uint32_t indexes = h.block(8);
    const uint32_t value = h.block(4);
    cpu.write32(indexes, 1);     // the right dimension's
    cpu.write32(indexes + 4, 3); // the left one's
    cpu.write32(value, 42);
    CHECK(h.call(kAuto, "SafeArrayPutElement", {array, indexes, value}) == 0);
    const uint32_t data = h.block(4);
    CHECK(h.call(kAuto, "SafeArrayAccessData", {array, data}) == 0);
    // The right dimension counts fastest: element (1, 3-1) is the 2 * 2 + 1st.
    CHECK(cpu.read32(cpu.read32(data) + 4 * 5) == 42);
    CHECK(h.call(kAuto, "SafeArrayDestroy", {array}) == 0x8002000du);
    CHECK(h.call(kAuto, "SafeArrayUnaccessData", {array}) == 0);
    cpu.write32(indexes + 4, 4);
    CHECK(h.call(kAuto, "SafeArrayGetElement", {array, indexes, value}) == 0x8002000bu);
    CHECK(h.call(kAuto, "SafeArrayDestroy", {array}) == 0);

    const uint32_t texts = h.call(kAuto, "SafeArrayCreateVector", {kBstr, 5, 2});
    cpu.write32(indexes, 6);
    const uint32_t word = h.call(kAuto, "SysAllocString", {h.wide("kept")});
    CHECK(h.call(kAuto, "SafeArrayPutElement", {texts, indexes, word}) == 0);
    h.call(kAuto, "SysFreeString", {word});
    CHECK(h.call(kAuto, "SafeArrayGetElement", {texts, indexes, value}) == 0 && h.wideAt(cpu.read32(value)) == "kept");
    const uint32_t copy = h.block(4);
    CHECK(h.call(kAuto, "SafeArrayCopy", {texts, copy}) == 0 && cpu.read32(copy) != texts);
    CHECK(h.call(kAuto, "SafeArrayDestroy", {texts}) == 0);
    const uint32_t at = h.block(4);
    CHECK(h.call(kAuto, "SafeArrayPtrOfIndex", {cpu.read32(copy), indexes, at}) == 0);
    CHECK(h.wideAt(cpu.read32(cpu.read32(at))) == "kept");
    // An array in a variant goes with it.
    const uint32_t v = h.block(16);
    cpu.write16(v, 0x2000 | kVariant);
    cpu.write32(v + 8, h.call(kAuto, "SafeArrayCreateVector", {kVariant, 0, 3}));
    CHECK(h.call(kAuto, "VariantClear", {v}) == 0);
    CHECK(h.call(kAuto, "SafeArrayCreateVector", {0x77, 0, 1}) == 0);
    CHECK(h.call(kAuto, "LoadTypeLib", {h.wide("game.tlb"), value}) == 0x80029c4au && cpu.read32(value) == 0);
}

// A stream on a global block: written, read back, sought, its block given.
void testStreams() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    const uint32_t out = h.block(4);
    CHECK(h.call(kOle, "CreateStreamOnHGlobal", {0, 1, out}) == 0);
    const uint32_t stream = cpu.read32(out);
    const uint32_t done = h.block(4);
    CHECK(h.method(stream, 4, {h.bytes({1, 2, 3, 4, 5}), 5, done}) == 0 && cpu.read32(done) == 5);
    const uint32_t place = h.block(8);
    CHECK(h.method(stream, 5, {1, 0, 0, place}) == 0 && cpu.read32(place) == 1); // STREAM_SEEK_SET
    const uint32_t got = h.block(8);
    CHECK(h.method(stream, 3, {got, 8, done}) == 1 && cpu.read32(done) == 4 && cpu.read8(got) == 2);
    const uint32_t stat = h.block(72);
    CHECK(h.method(stream, 12, {stat, 1}) == 0 && cpu.read32(stat + 4) == 2 && cpu.read32(stat + 8) == 5);
    const uint32_t global = h.block(4);
    CHECK(h.call(kOle, "GetHGlobalFromStream", {stream, global}) == 0 && cpu.read8(cpu.read32(global) + 4) == 5);
    const uint32_t other = h.block(4);
    CHECK(h.method(stream, 0, {h.guid(kIStream), other}) == 0 && cpu.read32(other) == stream);
    CHECK(h.method(stream, 2, {}) == 1 && h.method(stream, 2, {}) == 0);

    const uint32_t given = h.call("KERNEL32.dll", "GlobalAlloc", {0, 3});
    cpu.write8(given, 'a');
    CHECK(h.call(kOle, "CreateStreamOnHGlobal", {given, 0, out}) == 0);
    // The stream is the block's size, as GlobalSize gives it.
    const uint32_t size = h.call("KERNEL32.dll", "GlobalSize", {given});
    const uint32_t room = h.block(256);
    CHECK(size >= 3 && size < 256);
    CHECK(h.method(cpu.read32(out), 3, {room, 256, done}) == 1 && cpu.read32(done) == size && cpu.read8(room) == 'a');
}

// OleLoadPicture: a BMP read through the stream, its size in HIMETRIC,
// its bitmap, and drawn whole the right way up; a file that isn't a
// picture refused; OleLoadPicturePath from a file.
void testPictures(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    image::Image wide;
    wide.w = 3;
    wide.h = 1;
    wide.rgba = {10, 20, 30, 255, 40, 50, 60, 255, 70, 80, 90, 255};
    const std::vector<uint8_t> png = image::encodePng(wide);
    std::ofstream(tmp / "wide.png", std::ios::binary)
        .write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    Harness h;
    x86::Cpu &cpu = h.cpu;
    x86::Win32Process::Drive drive;
    drive.root = tmp;
    h.process.addDrive(drive);
    const std::vector<uint8_t> bmp = smallBmp();
    const uint32_t global = h.call("KERNEL32.dll", "GlobalAlloc", {0, uint32_t(bmp.size())});
    for (size_t i = 0; i < bmp.size(); ++i)
        cpu.write8(global + uint32_t(i), bmp[i]);
    const uint32_t out = h.block(4);
    CHECK(h.call(kOle, "CreateStreamOnHGlobal", {global, 1, out}) == 0);
    const uint32_t stream = cpu.read32(out);
    const uint32_t picture = h.block(4);
    CHECK(h.call(kAuto, "OleLoadPicture", {stream, uint32_t(bmp.size()), 0, h.guid(kIPicture), picture}) == 0);
    const uint32_t p = cpu.read32(picture);
    const uint32_t value = h.block(4);
    CHECK(p && h.method(p, 5, {value}) == 0 && cpu.read16(value) == 1);
    CHECK(h.method(p, 6, {value}) == 0 && cpu.read32(value) == 53); // 2 pixels at 96 to the inch
    CHECK(h.method(p, 7, {value}) == 0 && cpu.read32(value) == 53);
    CHECK(h.method(p, 3, {value}) == 0 && cpu.read32(value) != 0);
    const uint32_t bitmap = cpu.read32(value);
    const uint32_t info = h.block(24);
    CHECK(h.call(kGdi, "GetObjectA", {bitmap, 24, info}) != 0 && cpu.read32(info + 4) == 2);

    // Drawn into a DIB section of 4 by 4, at 1, 1.
    const uint32_t header = h.block(40);
    cpu.write32(header, 40);
    cpu.write32(header + 4, 4);
    cpu.write32(header + 8, uint32_t(-4));
    cpu.write16(header + 12, 1);
    cpu.write16(header + 14, 32);
    const uint32_t bits = h.block(4);
    const uint32_t target = h.call(kGdi, "CreateDIBSection", {0, header, 0, bits, 0, 0});
    const uint32_t dc = h.call(kGdi, "CreateCompatibleDC", {0});
    h.call(kGdi, "SelectObject", {dc, target});
    CHECK(h.method(p, 8, {dc, 1, 1, 2, 2, 0, 53, 53, uint32_t(-53), 0}) == 0);
    const auto pixel = [&](uint32_t x, uint32_t y) {
        return cpu.read32(cpu.read32(bits) + 4 * (y * 4 + x)) & 0xffffff;
    };
    CHECK(pixel(1, 1) == 0xff0000 && pixel(2, 1) == 0x00ff00 && pixel(1, 2) == 0x0000ff && pixel(2, 2) == 0xffffff);
    CHECK(pixel(0, 0) == 0 && pixel(3, 3) == 0);

    const uint32_t disp = h.block(4);
    CHECK(h.method(p, 0, {h.guid(kIPictureDisp), disp}) == 0 && cpu.read32(disp) != p);
    CHECK(h.method(cpu.read32(disp), 3, {value}) == 0x80004001u);
    h.method(cpu.read32(disp), 2, {});
    CHECK(h.method(p, 2, {}) == 0);

    const uint32_t junk = h.call(kOle, "CreateStreamOnHGlobal", {0, 1, out});
    CHECK(junk == 0);
    h.method(cpu.read32(out), 4, {h.bytes({1, 2, 3}), 3, 0});
    h.method(cpu.read32(out), 5, {0, 0, 0, 0});
    CHECK(h.call(kAuto, "OleLoadPicture", {cpu.read32(out), 0, 0, h.guid(kIPicture), picture}) == 0x800a01e1u);
    CHECK(cpu.read32(picture) == 0);

    CHECK(h.call(kAuto, "OleLoadPicturePath", {h.wide("file:///C:/wide.png"), 0, 0, 0, h.guid(kIPicture), picture}) ==
          0);
    CHECK(h.method(cpu.read32(picture), 6, {value}) == 0 && cpu.read32(value) == 79); // 3 pixels
    CHECK(h.call(kAuto, "OleLoadPicturePath", {h.wide("C:\\none.png"), 0, 0, 0, h.guid(kIPicture), picture}) ==
          0x800c0005u);
}

const test::Suite kSuite("common.unit.oleaut32",
                         {
                             {"strings", [](const std::filesystem::path &) { testStrings(); }},
                             {"variants", [](const std::filesystem::path &) { testVariants(); }},
                             {"arrays", [](const std::filesystem::path &) { testArrays(); }},
                             {"streams", [](const std::filesystem::path &) { testStreams(); }},
                             {"pictures", [](const std::filesystem::path &tmp) { testPictures(tmp / "oleaut32"); }},
                         });

} // namespace
