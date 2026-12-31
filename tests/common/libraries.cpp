// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The libraries a program in the x86 emulator loads itself: found again by
// their paths (LoadLibraryA, GetModuleHandleA), one that refuses to start,
// and one mapped only to be read (LoadLibraryExA).
//
//   reluva-tests common.unit.libraries

#include "common/pe.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "tests/common/data/x86_testdll.h"
#include "tests/support/test.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace reluva;

namespace {

namespace stdfs = std::filesystem;

constexpr uint32_t kDontResolve = 1; // DONT_RESOLVE_DLL_REFERENCES
constexpr uint32_t kAsDataFile = 2;  // LOAD_LIBRARY_AS_DATAFILE
constexpr uint32_t kAlteredPath = 8; // LOAD_WITH_ALTERED_SEARCH_PATH
constexpr uint32_t kModuleNotFound = 126;

std::vector<uint8_t> testDll() {
    return {std::begin(kX86TestDll), std::end(kX86TestDll)};
}

// The test DLL with a DllMain that says no: xor eax, eax; ret 12.
std::vector<uint8_t> refusingDll() {
    std::vector<uint8_t> file = testDll();
    PeImage pe;
    CHECK(!parsePe(file, pe));
    const uint8_t code[] = {0x31, 0xc0, 0xc2, 0x0c, 0x00};
    for (const PeImage::Section &s : pe.sections)
        if (pe.entryPoint >= s.virtualAddress && pe.entryPoint - s.virtualAddress < s.rawSize)
            std::copy(std::begin(code), std::end(code),
                      file.begin() + std::ptrdiff_t(s.rawOffset + pe.entryPoint - s.virtualAddress));
    return file;
}

void write(const stdfs::path &path, const std::vector<uint8_t> &bytes) {
    stdfs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
}

// A program in C:\Game, whose files are `root`'s.
struct Program {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};

    explicit Program(const stdfs::path &root) {
        x86::Win32Process::Drive c;
        c.root = root;
        process.addDrive(c);
        process.setProgram("game.exe", "C:\\Game\\");
        process.provideXpCalls();
    }
    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("KERNEL32.dll", name), args, r));
        return r;
    }
    uint32_t text(const std::string &s) {
        const uint32_t a = process.memory().alloc(uint32_t(s.size()) + 1);
        cpu.writeString(a, s, uint32_t(s.size()) + 1);
        return a;
    }
    uint32_t load(const std::string &name) { return call("LoadLibraryA", {text(name)}); }
    uint32_t handle(const std::string &name) { return call("GetModuleHandleA", {text(name)}); }
    uint32_t map(const std::string &name, uint32_t flags) { return call("LoadLibraryExA", {text(name), 0, flags}); }
    // What the test DLL's DllMain kept, if it ran: GetVersion's answer.
    uint32_t attached(uint32_t library) {
        uint32_t r = 0;
        const uint32_t function = call("GetProcAddress", {library, text("testdll_attached")});
        CHECK(function != 0);
        CHECK(!cpu.call(function, {}, r));
        return r;
    }
};

// However it's asked for, a library is loaded once; another folder's of the
// same name is another library.
void testPaths(const stdfs::path &root) {
    write(root / "Game" / "Rules.dll", testDll());
    write(root / "Game" / "Extra" / "Rules.dll", testDll());
    Program p(root);
    const uint32_t rules = p.load("C:\\Game\\rules.dll");
    CHECK(rules != 0 && p.attached(rules) != 0);
    CHECK(p.load("C:\\Game\\RULES.DLL") == rules && p.load("rules.dll") == rules && p.load("rules") == rules);
    CHECK(p.load("C:\\Game\\Extra\\..\\Rules") == rules);
    CHECK(p.handle("C:\\Game\\Rules.dll") == rules && p.handle("Rules.dll") == rules);
    CHECK(p.handle("C:\\Game\\Extra\\Rules.dll") == 0);
    const uint32_t extra = p.load("C:\\Game\\Extra\\Rules.dll");
    CHECK(extra != 0 && extra != rules);
    CHECK(p.load("C:\\Game\\Extra\\Rules.dll") == extra && p.load("rules.dll") == rules);

    // One the engine loaded is in the program's folder.
    const x86::Win32Process::Module *own = nullptr;
    CHECK(!p.process.load("sound.dll", testDll(), own) && own);
    CHECK(own && p.load("C:\\Game\\Sound.dll") == own->base && p.handle("C:\\Sound.dll") == 0);
}

// A library that refuses to start isn't there, the next time it's asked for either.
void testRefused(const stdfs::path &root) {
    write(root / "Game" / "Refuses.dll", refusingDll());
    Program p(root);
    CHECK(p.load("Refuses.dll") == 0 && p.handle("Refuses.dll") == 0);
    CHECK(p.load("C:\\Game\\Refuses.dll") == 0 && p.handle("C:\\Game\\Refuses.dll") == 0);
}

// Mapped only to be read, a library isn't started, takes no imports, and
// isn't one of the program's: loading it is still to do.
void testReadOnly(const stdfs::path &root) {
    write(root / "Game" / "Texts.dll", testDll());
    Program p(root);
    int told = 0;
    p.process.moduleLoaded = [&](const x86::Win32Process::Module &) { ++told; };
    const uint32_t texts = p.map("Texts.dll", kAsDataFile | kAlteredPath);
    CHECK(texts != 0 && p.attached(texts) == 0 && told == 0);
    CHECK(p.map("C:\\Game\\Texts.dll", kAsDataFile) == texts && p.map("texts", kDontResolve) == texts);
    CHECK(p.handle("Texts.dll") == 0);
    const uint32_t loaded = p.load("Texts.dll");
    CHECK(loaded != 0 && loaded != texts && p.attached(loaded) != 0 && told == 1);
    CHECK(p.handle("Texts.dll") == loaded);
    // Once it's loaded, that one is read.
    CHECK(p.map("Texts.dll", kAsDataFile) == loaded);
    CHECK(p.map("None.dll", kAsDataFile) == 0 && p.process.lastError() == kModuleNotFound);
}

const test::Suite kSuite("common.unit.libraries", {
                                                      {"paths", testPaths},
                                                      {"refused", testRefused},
                                                      {"read only", testReadOnly},
                                                  });

} // namespace
