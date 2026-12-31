// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Windows 3.1's KERNEL for 16-bit programs: a program built here is started
// and ends itself; then its functions are called by themselves.
//
//   reluva-tests common.unit.win16

#include "emulation/x86/win16.h"
#include "tests/support/ne_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using x86::Cpu16;
using x86::FarPointer;
using x86::farPointer;
using x86::Win16Process;
namespace stdfs = std::filesystem;

// Calls InitTask, leaves what it gives in its data, and ends with code 7.
test::Bytes program(std::vector<test::TestResource> resources) {
    test::TestModule m;
    m.name = "TINY";
    m.flags = 2;
    m.autoData = 2;
    m.heap = 0x200;
    m.stack = 0x400;
    // call far InitTask; mov [0], cx; mov [2], bx; mov [4], es; mov ax, 4C07h; int 21h
    test::TestSegment code;
    code.data = {0x9a, 0xff, 0xff, 0,    0, 0x89, 0x0e, 0, 0,    0x89, 0x1e,
                 2,    0,    0x8c, 0x06, 4, 0,    0xb8, 7, 0x4c, 0xcd, 0x21};
    code.fixups = {{.source = 3, .target = 1, .offset = 1, .first = 1, .second = 91}};
    test::TestSegment data;
    data.data.resize(0x40);
    data.flags = 1;
    m.segments = {code, data};
    m.imports = {"KERNEL"};
    m.resources = std::move(resources);
    return test::buildNe(m);
}

struct Machine {
    Cpu16 cpu{0x100000};
    Win16Process process{cpu};
    stdfs::path folder;
    uint16_t scratch = 0; // a segment for strings and buffers

    explicit Machine(const stdfs::path &files, std::vector<test::TestResource> resources = {}) : folder(files) {
        std::error_code ec;
        stdfs::remove_all(folder, ec);
        stdfs::create_directories(folder / "SUB", ec);
        process.mapPath = [this](const std::string &path, bool forWriting) -> std::optional<stdfs::path> {
            if (path.starts_with("C:\\WINDOWS\\"))
                return folder / path.substr(11);
            if (!path.starts_with("C:\\GAME"))
                return std::nullopt;
            std::string rest = path.substr(7);
            std::ranges::replace(rest, '\\', '/');
            const stdfs::path host = folder.string() + rest;
            return forWriting || stdfs::exists(host) ? std::optional(host) : std::nullopt;
        };
        CHECK(!process.load(program(std::move(resources)), "c:\\game\\tiny.exe", "/x one"));
        scratch = process.memory().allocate(0x1000);
        // As a program that has started, for calls by themselves.
        const uint16_t data = process.program()->instance;
        CHECK(cpu.setSegment(Cpu16::SS, data) && cpu.setSegment(Cpu16::DS, data));
        cpu.set16(Cpu16::SP, process.program()->stackTop);
        process.localInit(data, process.program()->stackTop, uint16_t(process.memory().size(data)));
    }
    ~Machine() {
        std::error_code ec;
        stdfs::remove_all(folder, ec);
    }
    // A function's result, its arguments as words in the order they're pushed.
    uint32_t call(const char *name, const std::vector<uint16_t> &arguments) {
        uint32_t result = 0;
        const Error e = cpu.call(process.loader().procedure("KERNEL", name), arguments, result);
        if (e)
            std::printf("  %s: %s\n", name, e.message.c_str());
        CHECK(!e);
        return result;
    }
    uint16_t call16(const char *name, const std::vector<uint16_t> &arguments) {
        return uint16_t(call(name, arguments));
    }
    // A string in the scratch segment.
    uint16_t text(uint16_t at, const char *s) {
        std::memcpy(cpu.at(farPointer(scratch, at), uint32_t(std::strlen(s) + 1)), s, std::strlen(s) + 1);
        return at;
    }
    std::string string(uint16_t at) const { return cpu.string(farPointer(scratch, at)); }
    // A DOS call with DS the scratch segment: AX, or minus the error.
    int dos(uint16_t ax, uint16_t bx, uint16_t cx, uint16_t dx) {
        const uint16_t ds = cpu.segment(Cpu16::DS);
        cpu.set16(Cpu16::AX, ax);
        cpu.set16(Cpu16::BX, bx);
        cpu.set16(Cpu16::CX, cx);
        cpu.set16(Cpu16::DX, dx);
        cpu.setSegment(Cpu16::DS, scratch);
        cpu.flags &= ~uint32_t(Cpu16::CF);
        CHECK(cpu.interrupt(cpu, 0x21));
        cpu.setSegment(Cpu16::DS, ds);
        const int result = cpu.get16(Cpu16::AX);
        return cpu.flags & Cpu16::CF ? -result : result;
    }
};

stdfs::path folderFor(const char *test) {
    return stdfs::temp_directory_path() / (std::string("reluva-win16-") + test);
}

void testProgram() {
    Machine m(folderFor("program"));
    const Error e = m.process.run();
    CHECK(!e && m.process.exitCode() == 7);
    // The DMA controller's ports are Windows' own.
    m.cpu.portOut(m.cpu, 0, 1, 1);
    CHECK(!m.cpu.isStopping());
    const uint16_t data = m.process.program()->instance;
    // The stack starts after 40h bytes of data; the command line is in the PSP.
    CHECK(m.cpu.read16(farPointer(data, 0)) == 0x40);
    const uint16_t psp = m.cpu.read16(farPointer(data, 4));
    CHECK(m.cpu.string(farPointer(psp, m.cpu.read16(farPointer(data, 2)))) == "/x one");
    CHECK(m.cpu.read8(farPointer(psp, 0x80)) == 6);
    // The environment: its strings, a count, and the program's path.
    const uint16_t environment = m.cpu.read16(farPointer(psp, 0x2c));
    CHECK(m.cpu.string(farPointer(environment, 0)) == "PATH=C:\\WINDOWS");
    CHECK(m.cpu.read16(farPointer(environment, 17)) == 1);
    CHECK(m.cpu.string(farPointer(environment, 19)) == "C:\\GAME\\TINY.EXE");
    // What it calls that isn't there ends it, named.
    m.cpu.write16(farPointer(m.process.program()->selectors[0], 18), 0x7300);
    CHECK(m.process.run().message.find("DOS function 73h") != std::string::npos && !m.process.exitCode());
}

void testGlobal() {
    Machine m(folderFor("global"));
    const uint16_t h = m.call16("GlobalAlloc", {2, 1, 0x1000}); // 11000h bytes
    CHECK(h && m.call("GlobalSize", {h}) == 0x11000 && m.process.globalSize(h) == 0x11000);
    CHECK(m.call("GlobalLock", {h}) == farPointer(h, 0) && m.call("GlobalLock", {h}) &&
          m.call16("GlobalFlags", {h}) == 2);
    CHECK(m.call16("GlobalUnlock", {h}) == 1 && !m.call16("GlobalReAlloc", {h, 0, 0, 2}));
    CHECK(!m.call16("GlobalUnlock", {h}) && !m.call16("GlobalUnlock", {h}));
    m.cpu.write16(farPointer(h, 6), 0xabcd);
    const uint16_t smaller = m.call16("GlobalReAlloc", {h, 0, 0x20, 2});
    CHECK(smaller == h && m.cpu.read16(farPointer(h, 6)) == 0xabcd && m.call("GlobalSize", {h}) == 0x20);
    // Discarded, it has no address or size until it's given some again.
    CHECK(m.call16("GlobalReAlloc", {h, 0, 0, 0x0f02 | 0x80}) == h);
    CHECK(m.call16("GlobalReAlloc", {h, 0, 0, 2}) == h && !m.call("GlobalLock", {h}) && !m.call("GlobalSize", {h}));
    CHECK(m.call16("GlobalFlags", {h}) == 0x4f00);
    CHECK(m.call16("GlobalReAlloc", {h, 0, 0x40, 2}) == h && m.call("GlobalLock", {h}));
    CHECK(!m.call16("GlobalFree", {h}) && m.call16("GlobalFree", {h}) == h && !m.call16("GlobalFree", {0}));
    CHECK(!m.call("GlobalLock", {h}) && !m.call16("GlobalAlloc", {2, 0x7fff, 0}));
    CHECK(m.call("GlobalCompact", {0, 0}) > 0x80000 && m.call("GetFreeSpace", {0}) >= m.call("GlobalCompact", {0, 0}));
    CHECK(m.call16("LockSegment", {0xffff}) == m.process.program()->instance);
}

void testLocal() {
    Machine m(folderFor("local"));
    const uint16_t data = m.process.program()->instance;
    const uint16_t fixed = m.call16("LocalAlloc", {0, 10});
    CHECK(fixed == m.process.program()->stackTop && m.call16("LocalSize", {fixed}) == 12);
    CHECK(m.call16("LocalLock", {fixed}) == fixed);
    // A movable one's handle is where its address is.
    const uint16_t h = m.call16("LocalAlloc", {2, 0x40});
    const uint16_t at = m.call16("LocalLock", {h});
    CHECK(at && at != h && m.cpu.read16(farPointer(data, h)) == at && m.process.localAddress(data, h) == at);
    m.cpu.write16(farPointer(data, at), 0x55aa);
    // It can't grow past the next; it moves, and the handle stays.
    const uint16_t after = m.call16("LocalAlloc", {0, 4});
    CHECK(after > at && m.call16("LocalReAlloc", {h, 0x80, 2}) == h);
    const uint16_t now = m.call16("LocalLock", {h});
    CHECK(now != at && m.cpu.read16(farPointer(data, now)) == 0x55aa && m.call16("LocalSize", {h}) == 0x80);
    // A fixed one may not, unless it's told it may.
    CHECK(!m.call16("LocalReAlloc", {fixed, 0x100, 0}) && m.call16("LocalReAlloc", {fixed, 8, 0}) == fixed);
    const uint16_t moved = m.call16("LocalReAlloc", {fixed, 0x100, 2});
    CHECK(moved && moved != fixed);
    CHECK(m.call16("LocalUnlock", {h}) == 1 && !m.call16("LocalUnlock", {h}));
    // More than the heap has: the segment grows, at most to 64 KB.
    const uint32_t size = m.process.memory().size(data);
    const uint16_t large = m.call16("LocalAlloc", {0, 0x4000});
    CHECK(large && m.process.memory().size(data) > size && m.call16("LocalSize", {large}) == 0x4000);
    CHECK(!m.call16("LocalAlloc", {2, 0xc000}) && m.call16("LocalAlloc", {2, 0x100}));
    CHECK(!m.call16("LocalFree", {h}) && m.call16("LocalFree", {h}) == h && !m.process.localAddress(data, h));
    CHECK(!m.call16("LocalFree", {large}) && m.call16("LocalCompact", {0}) >= 0x4000);
    // One of a DLL's own, at its segment's end.
    CHECK(m.call16("LocalInit", {m.scratch, 0, 0x100}) == 1);
    CHECK(m.process.localAlloc(m.scratch, 16, 0) == 0xf00 && !m.process.localAlloc(0x1007, 16, 0));
}

void testFiles() {
    Machine m(folderFor("files"));
    const uint16_t s = m.scratch;
    m.text(0, "sub\\..\\new.dat");
    m.text(0x40, "hello, world");
    const uint16_t f = m.call16("_lcreat", {s, 0, 0});
    CHECK(f != 0xffff && m.call16("_lwrite", {f, s, 0x40, 12}) == 12);
    CHECK(stdfs::file_size(m.folder / "NEW.DAT") == 12); // before it's closed
    CHECK(m.call("_llseek", {f, 0, 7, 0}) == 7 && m.call16("_lread", {f, s, 0x80, 100}) == 5);
    CHECK(m.string(0x80) == "world" && !m.call16("_lclose", {f}) && m.call16("_lclose", {f}) == 0xffff);
    CHECK(stdfs::file_size(m.folder / "NEW.DAT") == 12);
    m.text(0, "C:/GAME/none.dat");
    CHECK(m.call16("_lopen", {s, 0, 0}) == 0xffff);

    // DOS's own, on the same file.
    m.text(0, "new.dat");
    const int h = m.dos(0x3d00, 0, 0, 0);
    CHECK(h > 4 && m.dos(0x4000, uint16_t(h), 1, 0x40) == -5); // only to read
    CHECK(m.dos(0x4202, uint16_t(h), 0xffff, 0xfffb) == 7 && m.cpu.get16(Cpu16::DX) == 0);
    CHECK(m.dos(0x3f00, uint16_t(h), 2, 0x90) == 2 && m.string(0x90) == "wo");
    CHECK(m.dos(0x4400, uint16_t(h), 0, 0) >= 0 && m.cpu.get16(Cpu16::DX) == 2);
    CHECK(m.dos(0x4400, 1, 0, 0) >= 0 && (m.cpu.get16(Cpu16::DX) & 0x80));
    CHECK(m.dos(0x3e00, uint16_t(h), 0, 0) >= 0 && m.dos(0x3e00, uint16_t(h), 0, 0) == -6);
    // KERNEL's way to them.
    m.cpu.set16(Cpu16::AX, 0x1900);
    CHECK((m.call16("DOS3Call", {}) & 0xff) == 2);
    // Writing nothing cuts it there.
    const auto w = uint16_t(m.dos(0x3d02, 0, 0, 0));
    CHECK(m.dos(0x4200, w, 0, 5) == 5 && m.dos(0x4000, w, 0, 0) == 0 && m.dos(0x3e00, w, 0, 0) >= 0);
    CHECK(stdfs::file_size(m.folder / "NEW.DAT") == 5);
    CHECK(m.dos(0x4300, 0, 0, 0) >= 0 && m.cpu.get16(Cpu16::CX) == 0x20);
    // Renamed and deleted.
    m.text(0x20, "sub\\old.dat");
    m.cpu.setSegment(Cpu16::ES, s);
    m.cpu.set16(Cpu16::DI, 0x20);
    CHECK(m.dos(0x5600, 0, 0, 0) >= 0 && m.dos(0x5600, 0, 0, 0) == -2 && stdfs::exists(m.folder / "SUB/OLD.DAT"));
    CHECK(m.dos(0x4100, 0, 0, 0x20) >= 0 && m.dos(0x4100, 0, 0, 0x20) == -2);

    // Folders and drives.
    m.text(0, "sub");
    m.cpu.set16(Cpu16::SI, 0x90);
    CHECK(m.dos(0x3b00, 0, 0, 0) >= 0 && m.dos(0x4700, 0, 0, 0) >= 0 && m.string(0x90) == "GAME\\SUB");
    CHECK(m.dos(0x3b00, 0, 0, 0) == -3 && m.process.fullPath("a.b") == "C:\\GAME\\SUB\\A.B");
    CHECK(m.process.fullPath("..\\..\\..") == "C:\\" && m.process.fullPath("d:x") == "D:\\X");
    CHECK((m.dos(0x1900, 0, 0, 0) & 0xff) == 2 && m.dos(0x0e00, 0, 0, 3) >= 0);
    CHECK((m.dos(0x1900, 0, 0, 0) & 0xff) == 3 && m.process.fullPath("x") == "D:\\X");
}

// DOS's search for files by a pattern.
void testSearches() {
    Machine m(folderFor("searches"));
    std::ofstream(m.folder / "B.CRP") << "beans";
    std::ofstream(m.folder / "a.crp") << "wheat and barley";
    for (const char *name : {"C.TXT", "D", "much too long.crp", "E.CRPS", ".CRP"})
        std::ofstream(m.folder / name) << "x";
    // 12:34:57 on the 6th of May 1995, which DOS has in steps of 2 seconds.
    const auto day = std::chrono::sys_days(std::chrono::year(1995) / 5 / 6);
    const auto written = day + std::chrono::hours(12) + std::chrono::minutes(34) + std::chrono::seconds(57);
    stdfs::last_write_time(m.folder / "a.crp",
                           stdfs::file_time_type::clock::now() + (written - std::chrono::system_clock::now()));

    const uint16_t s = m.scratch;
    m.dos(0x2f00, 0, 0, 0);
    CHECK(m.cpu.get16(Cpu16::BX) == 0x80); // until the program says where: over its command line
    m.dos(0x1a00, 0, 0, 0x100);
    m.dos(0x2f00, 0, 0, 0);
    CHECK(m.cpu.get16(Cpu16::BX) == 0x100 && m.cpu.segment(Cpu16::ES) == s);
    const auto name = [&m] { return m.string(0x100 + 30); };
    m.text(0, ".\\*.crp");
    CHECK(m.dos(0x4e00, 0, 0, 0) == 0 && name() == "A.CRP");
    CHECK(m.cpu.read8(farPointer(s, 0x115)) == 0x20 && m.cpu.read32(farPointer(s, 0x11a)) == 16);
    CHECK(m.cpu.read16(farPointer(s, 0x118)) == (15 << 9 | 5 << 5 | 6));
    CHECK(m.cpu.read16(farPointer(s, 0x116)) == (12 << 11 | 34 << 5 | 28));

    // Another search meanwhile, for folders too; each goes on by its own block.
    m.text(0x40, "*.");
    m.dos(0x1a00, 0, 0, 0x200);
    CHECK(m.dos(0x4e00, 0, 0x10, 0x40) == 0 && m.string(0x200 + 30) == "D");
    CHECK(m.dos(0x4f00, 0, 0, 0) == 0 && m.string(0x200 + 30) == "SUB" && m.cpu.read8(farPointer(s, 0x215)) == 0x10);
    CHECK(m.dos(0x4f00, 0, 0, 0) == -18);
    m.dos(0x1a00, 0, 0, 0x100);
    CHECK(m.dos(0x4f00, 0, 0, 0) == 0 && name() == "B.CRP" && m.dos(0x4f00, 0, 0, 0) == -18);
    m.text(0, "*.sav");
    CHECK(m.dos(0x4e00, 0, 0, 0) == -18);

    // The folder the program is in is there, though nothing here stands for the drive's own.
    const std::vector<Win16Process::Listed> root = m.process.list("C:\\*.*");
    CHECK(root.size() == 1 && root[0].name == "GAME" && root[0].isFolder);
}

void testProfile() {
    Machine m(folderFor("profile"));
    const uint16_t s = m.scratch;
    m.text(0, "Game");
    m.text(0x10, "Sound");
    m.text(0x20, "12");
    m.text(0x30, "other");
    CHECK(m.call16("GetProfileInt", {s, 0, s, 0x10, 5}) == 5 &&
          m.call16("WriteProfileString", {s, 0, s, 0x10, s, 0x20}));
    CHECK(m.call16("GetProfileInt", {s, 0, s, 0x10, 5}) == 12 && m.process.profileString("GAME", "sound") == "12");
    CHECK(m.call16("WriteProfileString", {s, 0x30, s, 0x10, s, 0}) &&
          m.call16("WriteProfileString", {s, 0, s, 0x30, s, 0}));
    std::ifstream in(m.folder / "WIN.INI", std::ios::binary);
    const std::string all{std::istreambuf_iterator<char>(in), {}};
    CHECK(all == "[Game]\r\nother=Game\r\nSound=12\r\n[other]\r\nSound=Game\r\n");
    // No string takes the key out, and no key the section.
    CHECK(m.call16("WriteProfileString", {s, 0, s, 0x30, 0, 0}) && m.process.profileString("Game", "other").empty());
    CHECK(m.call16("WriteProfileString", {s, 0, 0, 0, 0, 0}) && m.process.profileString("Game", "Sound").empty());
    CHECK(m.process.profileString("Other", "Sound") == "Game");
}

void testPrivateProfile() {
    Machine m(folderFor("private"));
    const uint16_t s = m.scratch;
    m.text(0, "Farm");
    m.text(0x10, "User Name");
    m.text(0x20, "\"Maxine \"");
    m.text(0x30, "FARM.INI");
    m.text(0x40, "Fields");
    m.text(0x50, "-3");
    m.text(0x60, "none");
    const auto get = [&](uint16_t key, uint16_t room) {
        return m.call16("GetPrivateProfileString",
                        {s, 0, key ? s : uint16_t(0), key, s, 0x60, s, 0x100, room, s, 0x30});
    };
    // Without a folder it's in Windows'.
    CHECK(get(0x10, 40) == 4 && m.string(0x100) == "none");
    CHECK(m.call16("WritePrivateProfileString", {s, 0, s, 0x40, s, 0x50, s, 0x30}) &&
          m.call16("WritePrivateProfileString", {s, 0, s, 0x10, s, 0x20, s, 0x30}));
    CHECK(stdfs::exists(m.folder / "FARM.INI") && !stdfs::exists(m.folder / "WIN.INI"));
    CHECK(m.call16("GetPrivateProfileInt", {s, 0, s, 0x40, 5, s, 0x30}) == 0xfffd &&
          m.call16("GetPrivateProfileInt", {s, 0, s, 0x60, 5, s, 0x30}) == 5);
    // Quotes go; it's cut to the room there is.
    CHECK(get(0x10, 40) == 7 && m.string(0x100) == "Maxine ");
    CHECK(get(0x10, 4) == 3 && m.string(0x100) == "Max" && get(0x10, 0) == 0);
    // With no key it's the keys, a NUL after each and one more.
    CHECK(get(0, 40) == 17 && m.string(0x100) == "User Name" && m.string(0x10a) == "Fields" && m.string(0x111).empty());
    CHECK(get(0, 8) == 6 && m.string(0x100) == "User N");
    CHECK(m.call16("WritePrivateProfileString", {s, 0, s, 0x10, 0, 0, s, 0x30}) && get(0x10, 40) == 4);
    CHECK(!m.call16("WritePrivateProfileString", {0, 0, 0, 0, 0, 0, s, 0x30}));
    // In a folder of its own, and a note isn't a key.
    m.text(0x30, "c:\\game\\my.ini");
    std::ofstream(m.folder / "MY.INI", std::ios::binary) << "[farm]\r\n;Fields=1\r\nFields = 8 \r\n";
    CHECK(m.call16("GetPrivateProfileInt", {s, 0, s, 0x40, 5, s, 0x30}) == 8);
}

void testResources() {
    Machine m(folderFor("resources"), {{10, 5, test::Bytes(0x20, 0x11)}, {10, 6, test::Bytes(0x20, 0x22)}});
    const uint16_t s = m.scratch;
    m.text(0, "#6");
    m.text(0x10, "#10");
    const uint16_t instance = m.process.program()->instance;
    const uint16_t first = m.call16("FindResource", {instance, 0, 5, 0, 10});
    const uint16_t second = m.call16("FindResource", {instance, s, 0, s, 0x10});
    CHECK(first && second && first != second && !m.call16("FindResource", {instance, 0, 7, 0, 10}));
    CHECK(m.call16("FindResource", {0, 0, 5, 0, 10}) == first); // the program's own
    const uint16_t h = m.call16("LoadResource", {instance, second});
    const FarPointer at = m.call("LockResource", {h});
    CHECK(h && at && m.cpu.read8(at) == 0x22 && m.call("GlobalSize", {h}) >= 0x20);
    // Loaded twice it's the same, until it's freed as often.
    CHECK(m.call16("LoadResource", {instance, second}) == h && m.call16("FreeResource", {h}) == 1);
    CHECK(m.call("LockResource", {h}) == at && !m.call16("FreeResource", {h}) && !m.call("LockResource", {h}));
    CHECK(m.call16("FreeResource", {h}) == 1 && !m.call16("LoadResource", {instance, 3}));
    CHECK(m.process.resource(instance, 10, 5) == test::Bytes(0x20, 0x11) && m.process.resource(instance, 9, 5).empty());
}

// Calls Catch with a buffer at DS:10; the first time SI is changed, words are
// left on the stack and it's thrown 7; then SI and AX are the result.
void testCatch() {
    Machine m(folderFor("catch"));
    const FarPointer toCatch = m.process.loader().procedure("KERNEL", "Catch");
    const FarPointer toThrow = m.process.loader().procedure("KERNEL", "Throw");
    const auto far = [](FarPointer p) {
        return test::Bytes{0x9a, uint8_t(p), uint8_t(p >> 8), uint8_t(p >> 16), uint8_t(p >> 24)};
    };
    test::Bytes code = {0xbe, 0x34, 0x12, 0x1e, 0x68, 0x10, 0}; // mov si, 1234h; push ds; push 10h
    const auto add = [&code](const test::Bytes &more) { code.insert(code.end(), more.begin(), more.end()); };
    add(far(toCatch));
    add({0x0b, 0xc0, 0x75, 18});                                       // or ax, ax; jnz to the end
    add({0xbe, 0, 0, 0x6a, 1, 0x6a, 2, 0x1e, 0x68, 0x10, 0, 0x6a, 7}); // mov si, 0; push 1, 2, ds, 10h, 7
    add(far(toThrow));
    add({0x8b, 0xd6, 0xcb}); // mov dx, si; retf
    const uint16_t segment = m.process.memory().allocate(uint32_t(code.size()), true);
    std::ranges::copy(code, m.cpu.memory().begin() + m.cpu.descriptor(segment).base);
    uint32_t result = 0;
    CHECK(!m.cpu.call(farPointer(segment, 0), {}, result) && result == 0x12340007);

    // From a window procedure to outside it, past Windows' own code.
    const uint16_t data = m.process.program()->instance;
    std::string message;
    const FarPointer windows = m.cpu.addNative("windows", [&](Cpu16 &cpu) {
        uint32_t ignored = 0;
        CHECK(!cpu.call(toCatch, {data, 0x10}, ignored));
        const FarPointer deeper = cpu.addNative("deeper", [&](Cpu16 &c) {
            message = c.call(toThrow, {data, 0x10, 7}, ignored).message;
            return uint16_t(0);
        });
        CHECK(!cpu.call(deeper, {}, ignored));
        return uint16_t(0);
    });
    CHECK(!m.cpu.call(windows, {}, result) && message.find("outside the window procedure") != std::string::npos);
}

void testModules() {
    Machine m(folderFor("modules"));
    const uint16_t s = m.scratch;
    m.process.provide("EXTRA", 7, "Twice", {4, 2},
                      [](const Win16Process::Arguments &a) { return a.dword(0) * a.word(1); });
    m.text(0, "C:\\WINDOWS\\SYSTEM\\extra.dll");
    m.text(0x30, "twice");
    const uint16_t extra = m.call16("LoadLibrary", {s, 0});
    CHECK(extra >= 32 && m.call16("LoadLibrary", {s, 0}) == extra);
    const FarPointer twice = m.call("GetProcAddress", {extra, s, 0x30});
    CHECK(twice && twice == m.call("GetProcAddress", {extra, 0, 7}) && !m.call("GetProcAddress", {extra, 0, 8}));
    uint32_t result = 0;
    CHECK(!m.cpu.call(twice, {1, 0x8000, 2}, result) && result == 0x30000);
    m.text(0, "none.dll");
    CHECK(m.call16("LoadLibrary", {s, 0}) == 2);
    CHECK(m.call16("GetModuleFileName", {m.process.program()->instance, s, 0x100, 100}) == 16);
    CHECK(m.string(0x100) == "C:\\GAME\\TINY.EXE" && m.call16("GetModuleFileName", {0, s, 0x100, 8}) == 7);
    CHECK(m.string(0x100) == "C:\\GAME" && m.call16("GetWindowsDirectory", {s, 0x100, 80}) == 10);
    CHECK((m.call("GetVersion", {}) & 0xffff) == 0x0a03);
    CHECK(m.call16("GetModuleHandle", {s, 0x30}) == 0 && m.call16("GetModuleHandle", {s, 0x100}) == 0);
    m.text(0, "Tiny");
    CHECK(m.call16("GetModuleHandle", {s, 0}) == m.process.program()->handle);
    CHECK(m.call16("GetModuleHandle", {0, m.process.program()->instance}) == m.process.program()->handle);
    m.text(0, "extra.dll");
    CHECK(m.call16("GetModuleHandle", {s, 0}) == extra);

    CHECK(m.call16("GetCurrentTask", {}) == m.process.task() && m.process.task());
    CHECK(m.call16("GetWinFlags", {}) == uint16_t(m.process.loader().procedure("KERNEL", "__WINFLAGS")));
    CHECK(!m.call16("SetErrorMode", {1}) && m.call16("SetErrorMode", {0}) == 1);

    m.text(0, "one ");
    CHECK(m.call("lstrcpy", {s, 0x200, s, 0}) == farPointer(s, 0x200) && m.call("lstrcat", {s, 0x200, s, 0x30}));
    CHECK(m.string(0x200) == "one twice" && m.call16("lstrlen", {s, 0x200}) == 9);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.win16",
                                        {
                                            {"program", [](const stdfs::path &) { testProgram(); }},
                                            {"global", [](const stdfs::path &) { testGlobal(); }},
                                            {"local", [](const stdfs::path &) { testLocal(); }},
                                            {"files", [](const stdfs::path &) { testFiles(); }},
                                            {"searches", [](const stdfs::path &) { testSearches(); }},
                                            {"profile", [](const stdfs::path &) { testProfile(); }},
                                            {"private", [](const stdfs::path &) { testPrivateProfile(); }},
                                            {"resources", [](const stdfs::path &) { testResources(); }},
                                            {"catch", [](const stdfs::path &) { testCatch(); }},
                                            {"modules", [](const stdfs::path &) { testModules(); }},
                                        });
