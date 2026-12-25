// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A module's thread-local storage, its TLS callbacks, DllMain's thread
// notifications, the TLS functions and the last error
// (docs/common/x86/windows.md#the-threads-block-and-static-tls), on small
// PE images made here. The default loader, Loader{}, which the engine
// tests' records rest on, is pinned first; then NT's and 95's.
//
//   reluva-tests common.unit.windows_tls

#include "common/pe.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/windows_version.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

using x86::Cpu;
using Loader = x86::Win32Process::Loader;
using Module = x86::Win32Process::Module;

constexpr const char *kKernel = "KERNEL32.dll";
constexpr uint32_t kIndexWord = 0x5555; // the TLS index's word as the file has it
constexpr uint32_t kMainThread = 0x104;
constexpr uint32_t kSomeError = 0x1234;

// The images' parts, by RVA.
constexpr uint32_t kText = 0x1000;
constexpr uint32_t kEntry = kText;            // jumps to the entry's native
constexpr uint32_t kBlockCode = kText + 0x10; // returns the running thread's block of the module
constexpr uint32_t kValueCode = kText + 0x30; // returns the dword at that block's +4
constexpr uint32_t kData = 0x2000;            // the index's word
constexpr uint32_t kCallbackList = kData + 0x10;
constexpr uint32_t kTemplate = 0x3000;
constexpr uint32_t kDirectory = 0x4000;
constexpr uint32_t kRelocations = 0x5000;
constexpr uint32_t kImageSize = 0x6000;
constexpr uint32_t kBase = 0x800000;
constexpr uint32_t kAlign16 = 0x00500000; // IMAGE_SCN_ALIGN_16BYTES
constexpr uint32_t kAlign64 = 0x00700000;

/** What an image made here has. */
struct Image {
    bool dll = true;
    bool plus = false; // PE32+, for the parser alone
    uint64_t base = kBase;
    bool tls = true; // a TLS directory
    std::vector<uint8_t> data{0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88};
    uint32_t zeroFill = 8;
    uint32_t characteristics = kAlign16;
    std::vector<uint64_t> callbacks;
    uint32_t entry = 0; // the native its entry point jumps to; none if 0
};

// Five sections of 0x200 bytes each, at RVAs 0x1000 to 0x5000: code, the
// index and the callbacks' list, the template, the directory, and the
// relocations of the directory's VAs and of the code's index address.
std::vector<uint8_t> build(const Image &m) {
    std::vector<uint8_t> f(0xe00, 0);
    auto put16 = [&](size_t at, uint32_t v) {
        f[at] = uint8_t(v);
        f[at + 1] = uint8_t(v >> 8);
    };
    auto put32 = [&](size_t at, uint32_t v) {
        put16(at, v & 0xffff);
        put16(at + 2, v >> 16);
    };
    auto put64 = [&](size_t at, uint64_t v) {
        put32(at, uint32_t(v));
        put32(at + 4, uint32_t(v >> 32));
    };
    auto putVa = [&](size_t at, uint64_t v) { m.plus ? put64(at, v) : put32(at, uint32_t(v)); };
    f[0] = 'M';
    f[1] = 'Z';
    put32(0x3c, 0x80);
    put32(0x80, 0x00004550);
    put16(0x84, m.plus ? 0x8664 : 0x14c);
    put16(0x86, 5);
    const uint32_t optionalSize = m.plus ? 240 : 224;
    put16(0x94, optionalSize);
    put16(0x96, m.dll ? 0x2102 : 0x0102);
    const size_t opt = 0x98;
    put16(opt, m.plus ? 0x20b : 0x10b);
    put32(opt + 16, m.entry ? kEntry : 0);
    if (m.plus)
        put64(opt + 24, m.base);
    else
        put32(opt + 28, uint32_t(m.base));
    put32(opt + 32, 0x1000);
    put32(opt + 36, 0x200);
    put32(opt + 56, kImageSize);
    put32(opt + 60, 0x400);
    put16(opt + 68, 2);
    const size_t dirs = opt + (m.plus ? 112 : 96);
    put32(dirs - 4, 16);
    put32(dirs + 5 * 8, kRelocations);
    put32(dirs + 5 * 8 + 4, 28);
    if (m.tls) {
        put32(dirs + 9 * 8, kDirectory);
        put32(dirs + 9 * 8 + 4, m.plus ? 40 : 24);
    }
    const struct {
        const char *name;
        uint32_t rva;
        uint32_t characteristics;
    } sections[5] = {{".text", kText, 0x60000020},
                     {".data", kData, 0xc0000040},
                     {".tls", kTemplate, 0xc0000040},
                     {".rdata", kDirectory, 0x40000040},
                     {".reloc", kRelocations, 0x42000040}};
    for (size_t i = 0; i < 5; ++i) {
        const size_t s = opt + optionalSize + 40 * i;
        for (size_t k = 0; sections[i].name[k]; ++k)
            f[s + k] = uint8_t(sections[i].name[k]);
        put32(s + 8, 0x200);
        put32(s + 12, sections[i].rva);
        put32(s + 16, 0x200);
        put32(s + 20, uint32_t(0x400 + 0x200 * i));
        put32(s + 36, sections[i].characteristics);
    }
    auto file = [](uint32_t rva) { return size_t(0x400 + 0x200 * ((rva - kText) >> 12) + (rva & 0xfff)); };
    const uint32_t base = uint32_t(m.base);
    // mov eax, entry; jmp eax
    f[file(kEntry)] = 0xb8;
    put32(file(kEntry) + 1, m.entry);
    f[file(kEntry) + 5] = 0xff;
    f[file(kEntry) + 6] = 0xe0;
    // mov eax, fs:[0x2c]; mov ecx, [index]; mov eax, [eax+ecx*4]; ret, and
    // the same reading the dword at +4: the specification's steps 4 to 6.
    for (const uint32_t at : {kBlockCode, kValueCode}) {
        const std::vector<uint8_t> code{0x64, 0xa1, 0x2c, 0, 0, 0, 0x8b, 0x0d, 0, 0, 0, 0, 0x8b, 0x04, 0x88};
        for (size_t k = 0; k < code.size(); ++k)
            f[file(at) + k] = code[k];
        put32(file(at) + 8, base + kData);
        const std::vector<uint8_t> end =
            at == kValueCode ? std::vector<uint8_t>{0x8b, 0x40, 0x04, 0xc3} : std::vector<uint8_t>{0xc3};
        for (size_t k = 0; k < end.size(); ++k)
            f[file(at) + 15 + k] = end[k];
    }
    put32(file(kData), kIndexWord);
    for (size_t k = 0; k < m.callbacks.size(); ++k)
        putVa(file(kCallbackList) + (m.plus ? 8 : 4) * k, m.callbacks[k]);
    for (size_t k = 0; k < m.data.size(); ++k)
        f[file(kTemplate) + k] = m.data[k];
    const size_t d = file(kDirectory);
    const size_t word = m.plus ? 8 : 4;
    putVa(d, m.base + kTemplate);
    putVa(d + word, m.base + kTemplate + m.data.size());
    putVa(d + 2 * word, m.base + kData);
    putVa(d + 3 * word, m.base + kCallbackList);
    put32(d + 4 * word, m.zeroFill);
    put32(d + 4 * word + 4, m.characteristics);
    // Two blocks of HIGHLOW relocations: the code's page, the directory's.
    const size_t r = file(kRelocations);
    put32(r, kText);
    put32(r + 4, 12);
    put16(r + 8, 0x3000 | (kBlockCode + 8 - kText));
    put16(r + 10, 0x3000 | (kValueCode + 8 - kText));
    put32(r + 12, kDirectory);
    put32(r + 16, 16);
    for (uint32_t k = 0; k < 4; ++k)
        put16(r + 20 + 2 * k, 0x3000 | (4 * k));
    return f;
}

std::string hex(uint32_t v) {
    char s[16];
    std::snprintf(s, sizeof s, "%x", v);
    return s;
}

// A process, the natives its images call, and what they say.
struct Machine {
    Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    std::vector<std::string> log;

    uint32_t native(std::function<uint32_t(Cpu &)> fn, uint32_t pop) {
        return cpu.addNative("test", [fn = std::move(fn), pop](Cpu &c) {
            c.reg[Cpu::EAX] = fn(c);
            return pop;
        });
    }
    // The thread running, by the id in its block.
    static uint32_t thread(Cpu &c) { return c.read32(c.fsBase + 0x24); }
    // A TLS callback or DllMain (stdcall, three arguments) that logs
    // "name module reason reserved @thread", in hex.
    uint32_t logs(const std::string &name, uint32_t result = 1) {
        return native(
            [this, name, result](Cpu &c) {
                log.push_back(name + " " + hex(c.arg(0)) + " " + hex(c.arg(1)) + " " + hex(c.arg(2)) + " @" +
                              hex(thread(c)));
                return result;
            },
            12);
    }
    std::string said() {
        std::string all;
        for (const std::string &s : log)
            all += (all.empty() ? "" : ", ") + s;
        log.clear();
        return all;
    }
    const Module *load(const std::string &name, const Image &image) {
        const Module *m = nullptr;
        const Error e = process.load(name, build(image), m);
        if (e)
            std::fprintf(stderr, "%s\n", e.message.c_str());
        CHECK(!e && m);
        return m;
    }
    uint32_t call(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(process.provides(kKernel, name));
        const Error e = cpu.call(process.provided(kKernel, name), args, r);
        if (e)
            std::fprintf(stderr, "%s: %s\n", name, e.message.c_str());
        CHECK(!e);
        return r;
    }
    // From a native, on its thread.
    uint32_t call(Cpu &c, const char *name, const std::vector<uint32_t> &args) const {
        uint32_t r = 0;
        CHECK(!c.call(process.provided(kKernel, name), args, r));
        return r;
    }
    uint32_t run(uint32_t address) {
        uint32_t r = 0;
        const Error e = cpu.call(address, {}, r);
        if (e)
            std::fprintf(stderr, "%s\n", e.message.c_str());
        CHECK(!e);
        return r;
    }
    // The block a thread's TLS array gives for an index.
    uint32_t block(uint32_t tib, uint32_t index) const { return cpu.read32(cpu.read32(tib + 0x2c) + 4 * index); }
    // A temporary DLL LoadLibraryA finds by its name (any case).
    std::map<std::string, std::filesystem::path> onDisks;
    std::filesystem::path onDisk(const std::string &name, const Image &image) {
        const std::filesystem::path file = std::filesystem::temp_directory_path() / ("reluva-windows-tls-" + name);
        std::ofstream out(file, std::ios::binary);
        const std::vector<uint8_t> bytes = build(image);
        out.write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
        onDisks[lower(name)] = file;
        process.mapPath = [this](const std::string &path, bool) -> std::optional<std::filesystem::path> {
            const auto it = onDisks.find(lower(path.substr(path.rfind('\\') + 1)));
            if (it == onDisks.end())
                return std::nullopt;
            return it->second;
        };
        return file;
    }
    static std::string lower(std::string s) {
        for (char &ch : s)
            ch = char(ch >= 'A' && ch <= 'Z' ? ch - 'A' + 'a' : ch);
        return s;
    }
    // Code at a block of its own: mov eax, [0x10]; ret 12, a DllMain or
    // TLS callback that faults.
    uint32_t faults() {
        const uint32_t at = process.memory().alloc(16);
        const std::vector<uint8_t> code{0xa1, 0x10, 0, 0, 0, 0xc2, 12, 0};
        for (uint32_t k = 0; k < code.size(); ++k)
            cpu.write8(at + k, code[k]);
        return at;
    }
    uint32_t text(const std::string &s) {
        const uint32_t at = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(at, s, uint32_t(s.size() + 1));
        return at;
    }
};

std::vector<uint8_t> bytes(Cpu &cpu, uint32_t at, uint32_t n) {
    return {cpu.memory().begin() + at, cpu.memory().begin() + at + n};
}

// The directory as the file has it, in both forms; none without one, or
// cut short.
void testParse() {
    Image image;
    image.callbacks = {kBase + 0x1100, kBase + 0x1104};
    PeImage pe;
    CHECK(!parsePe(build(image), pe));
    CHECK(pe.hasTls && pe.tls && pe.otherDirectories.empty());
    if (pe.tls) {
        const PeImage::Tls &t = *pe.tls;
        CHECK(t.directoryRva == kDirectory && t.start == kBase + kTemplate && t.end == kBase + kTemplate + 8);
        CHECK(t.index == kBase + kData && t.callbacks == kBase + kCallbackList);
        CHECK(t.zeroFill == 8 && t.characteristics == kAlign16 && t.alignment() == 16);
        CHECK(t.callbackList == image.callbacks);
    }
    image.tls = false;
    CHECK(!parsePe(build(image), pe) && !pe.hasTls && !pe.tls);
    std::vector<uint8_t> cut = build(Image{});
    cut.resize(0xa00 + 16);
    CHECK(!parsePe(cut, pe) && pe.hasTls && !pe.tls);

    Image plus;
    plus.plus = true;
    plus.base = 0x140000000ull;
    plus.callbacks = {0x140001100ull};
    plus.zeroFill = 0x20;
    plus.characteristics = 0x00e00000;
    CHECK(!parsePe(build(plus), pe) && pe.pe32Plus && pe.tls);
    if (pe.tls) {
        const PeImage::Tls &t = *pe.tls;
        CHECK(t.start == 0x140003000ull && t.end == 0x140003008ull && t.index == 0x140002000ull);
        CHECK(t.callbacks == 0x140002010ull && t.callbackList == plus.callbacks);
        CHECK(t.zeroFill == 0x20 && t.alignment() == 8192);
    }
    PeImage::Tls none;
    CHECK(none.alignment() == 0);
    none.characteristics = 0x00100000;
    CHECK(none.alignment() == 1);
    none.characteristics = 0x00f00000;
    CHECK(none.alignment() == 0);
}

// Reluva's loader, as the records were made with: the directory is read
// and nothing done with it.
void testLegacyLoad() {
    Machine m;
    CHECK(m.process.loader() == Loader{});
    Image image;
    image.callbacks = {m.logs("callback")};
    image.entry = m.logs("DllMain");
    const Module *dll = m.load("a.dll", image);
    if (!dll)
        return;
    CHECK(m.cpu.read32(dll->base + kData) == kIndexWord);
    CHECK(m.cpu.read32(m.cpu.fsBase + 0x2c) == 0);
    CHECK(!m.process.attach(*dll));
    CHECK(m.said() == "DllMain " + hex(dll->base) + " 1 0 @104");
    // Its next block where it would be without the directory.
    Machine plain;
    Image without = image;
    without.tls = false;
    plain.logs("callback");
    plain.logs("DllMain");
    without.callbacks = {};
    plain.load("a.dll", without);
    CHECK(m.process.memory().alloc(16) == plain.process.memory().alloc(16));

    // An EXE's callbacks aren't called either.
    Machine e;
    Image exe;
    exe.dll = false;
    exe.base = 0x900000;
    exe.callbacks = {e.logs("callback")};
    exe.entry = e.native([](Cpu &) { return 3u; }, 0);
    const Module *program = e.load("b.exe", exe);
    uint32_t code = 0;
    CHECK(program && !e.process.start(*program, code) && code == 3 && e.said().empty());
}

// The thread blocks' TLS array: none on the main thread, and the TlsAlloc
// slots on host threads; none on threads that take turns.
void testLegacyBlocks() {
    Machine turns;
    uint32_t turnArray = 1;
    const uint32_t turnStart = turns.native(
        [&turnArray](Cpu &c) {
            turnArray = c.read32(c.fsBase + 0x2c);
            return 0u;
        },
        0);
    turns.process.startThread(turnStart, 0);
    turns.process.runThreads();
    CHECK(turnArray == 0);

    Machine m;
    const uint32_t tib = m.cpu.fsBase;
    m.process.useHostThreads();
    CHECK(m.cpu.read32(tib + 0x2c) == tib + 0xe10);
    uint32_t seen[2]{};
    const uint32_t start = m.native(
        [&seen](Cpu &c) {
            seen[0] = c.fsBase;
            seen[1] = c.read32(c.fsBase + 0x2c);
            return 0u;
        },
        4);
    Module program;
    program.entry = m.native(
        [&](Cpu &c) {
            const uint32_t thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
            m.call(c, "WaitForSingleObject", {thread, 5000});
            return 0u;
        },
        0);
    uint32_t code = 1;
    CHECK(!m.process.run(program, code) && code == 0);
    CHECK(seen[0] && seen[0] != tib && seen[1] == seen[0] + 0xe10);
}

// DllMain hears of no thread, DisableThreadLibraryCalls says yes to
// anything, the last error is the process's, and an index's slots keep
// their values when it's given again.
void testLegacyThreads() {
    Machine m;
    m.process.useHostThreads();
    Image image;
    image.entry = m.logs("DllMain");
    const Module *dll = m.load("a.dll", image);
    if (!dll)
        return;
    CHECK(!m.process.attach(*dll));
    m.said();
    CHECK(m.call("DisableThreadLibraryCalls", {0x1234}) == 1 && m.call("DisableThreadLibraryCalls", {dll->base}) == 1);
    CHECK(m.call("TlsAlloc", {}) == 0 && m.call("TlsAlloc", {}) == 1);
    m.call("SetLastError", {kSomeError});
    CHECK(m.call("TlsGetValue", {64}) == 0 && m.process.lastError() == kSomeError);
    CHECK(m.call("TlsSetValue", {64, 1}) == 0);
    for (uint32_t i = 2; i < 64; ++i)
        CHECK(m.call("TlsAlloc", {}) == i);
    CHECK(m.call("TlsAlloc", {}) == 0xffffffffu && m.process.lastError() == kSomeError);
    CHECK(m.call("TlsFree", {1}) == 1 && m.call("TlsFree", {1}) == 1 && m.call("TlsFree", {64}) == 0);

    const uint32_t first = m.call("CreateEventA", {0, 0, 0, 0});
    const uint32_t second = m.call("CreateEventA", {0, 0, 0, 0});
    uint32_t threadSaw[2]{};
    const uint32_t start = m.native(
        [&](Cpu &c) {
            m.call(c, "TlsSetValue", {0, 0x22});
            m.call(c, "SetLastError", {9});
            m.call(c, "SetEvent", {first});
            m.call(c, "WaitForSingleObject", {second, 5000});
            threadSaw[0] = m.call(c, "GetLastError", {});
            threadSaw[1] = m.call(c, "TlsGetValue", {0});
            return 0u;
        },
        4);
    uint32_t mainSaw[2]{};
    Module program;
    program.entry = m.native(
        [&](Cpu &c) {
            m.call(c, "TlsSetValue", {0, 0x11});
            m.call(c, "SetLastError", {5});
            const uint32_t thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
            m.call(c, "WaitForSingleObject", {first, 5000});
            mainSaw[0] = m.call(c, "GetLastError", {});
            m.call(c, "TlsFree", {0});
            CHECK(m.call(c, "TlsAlloc", {}) == 0);
            mainSaw[1] = m.call(c, "TlsGetValue", {0});
            m.call(c, "SetEvent", {second});
            m.call(c, "WaitForSingleObject", {thread, 5000});
            return 0u;
        },
        0);
    uint32_t code = 1;
    CHECK(!m.process.run(program, code) && code == 0);
    CHECK(m.said().empty());
    CHECK(mainSaw[0] == 9 && mainSaw[1] == 0x11);
    CHECK(threadSaw[0] == 0 && threadSaw[1] == 0x22); // TlsGetValue's success cleared the error
}

// The loader is chosen before the first module: setLoader and a version
// say which, adding nothing; after, neither changes it.
void testChoosing() {
    auto probe = [](Machine &m) { return m.process.provide("PROBE.dll", "Probe", [](Cpu &) { return 0u; }); };
    Machine plain;
    const uint32_t free = plain.process.memory().freeBytes();
    const uint32_t next = probe(plain);
    for (const Loader &loader : {Loader{}, x86::Win32Process::ntLoader(), x86::Win32Process::windows9xLoader()}) {
        Machine m;
        CHECK(m.process.setLoader(loader) && m.process.loader() == loader);
        CHECK(m.process.memory().freeBytes() == free && probe(m) == next);
        CHECK(m.cpu.memory() == plain.cpu.memory());
    }
    const x86::WindowsVersion *xp = x86::findWindowsVersion("xp");
    const x86::WindowsVersion *nt4 = x86::findWindowsVersion("nt4sp6");
    const x86::WindowsVersion *me = x86::findWindowsVersion("me");
    CHECK(xp && nt4 && me);
    if (!xp || !nt4 || !me)
        return;
    Machine v;
    v.process.setWindowsVersion(xp);
    CHECK(v.process.loader() == x86::Win32Process::ntLoader() && v.process.loader().tlsIndexes == 1088);
    v.process.setWindowsVersion(nt4);
    Loader four = x86::Win32Process::ntLoader();
    four.tlsIndexes = 64;
    CHECK(v.process.loader() == four);
    v.process.setWindowsVersion(me);
    CHECK(v.process.loader() == x86::Win32Process::windows9xLoader());
    v.process.setWindowsVersion(nullptr);
    CHECK(v.process.loader() == Loader{});
    CHECK(v.process.memory().freeBytes() == free && probe(v) == next && v.cpu.memory() == plain.cpu.memory());

    // Host threads first: the main block's TLS array goes, and comes back.
    Machine h;
    h.process.useHostThreads();
    const uint32_t tib = h.cpu.fsBase;
    CHECK(h.process.setLoader(x86::Win32Process::ntLoader()) && h.cpu.read32(tib + 0x2c) == 0);
    CHECK(h.process.setLoader(Loader{}) && h.cpu.read32(tib + 0x2c) == tib + 0xe10);

    // Once a module is loaded, the loader stays as it was.
    Machine after;
    after.load("a.dll", Image{});
    CHECK(!after.process.setLoader(x86::Win32Process::ntLoader()) && after.process.loader() == Loader{});
    after.process.setWindowsVersion(xp);
    CHECK(after.process.windowsVersion() == xp && after.process.loader() == Loader{});
    Machine nt;
    nt.process.setWindowsVersion(xp);
    nt.load("a.dll", Image{});
    nt.process.setWindowsVersion(nullptr);
    CHECK(nt.process.windowsVersion() == nullptr && nt.process.loader() == x86::Win32Process::ntLoader());
}

// NT's static TLS: indexes in load order, each thread's blocks from the
// templates, and the specification's access sequence, in the interpreter,
// through the cache and in the Jit's code.
void testStaticTls(bool cached, bool made) {
    Machine m;
    m.cpu.cacheOn = cached;
    m.cpu.jitOn = made;
    CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
    const uint32_t tib = m.cpu.fsBase;
    const Module *a = m.load("a.dll", Image{});
    Image second;
    second.base = 0xa00000;
    second.data = {0xaa, 0xbb, 0xcc, 0xdd};
    second.zeroFill = 60;
    second.characteristics = kAlign64;
    const Module *b = m.load("b.dll", second);
    if (!a || !b)
        return;
    CHECK(m.cpu.read32(a->base + kData) == 0 && m.cpu.read32(b->base + kData) == 1);
    const uint32_t blockA = m.block(tib, 0);
    const uint32_t blockB = m.block(tib, 1);
    CHECK(blockA && blockA % 16 == 0 && blockB && blockB % 64 == 0);
    CHECK(bytes(m.cpu, blockA, 16) ==
          std::vector<uint8_t>({0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0, 0, 0, 0, 0, 0, 0, 0}));
    std::vector<uint8_t> expected(64, 0);
    expected[0] = 0xaa, expected[1] = 0xbb, expected[2] = 0xcc, expected[3] = 0xdd;
    CHECK(bytes(m.cpu, blockB, 64) == expected);
    for (int pass = 0; pass < 3; ++pass) {
        CHECK(m.run(a->base + kBlockCode) == blockA && m.run(b->base + kBlockCode) == blockB);
        CHECK(m.run(a->base + kValueCode) == 0x88776655u && m.run(b->base + kValueCode) == 0);
    }

    // A thread that takes turns has its own, copied from the template as
    // it is when the thread is made.
    m.cpu.write32(blockA + 4, 0x1234);
    m.cpu.write8(a->base + kTemplate + 4, 0x99);
    uint32_t turn[3]{};
    const uint32_t turnStart = m.native(
        [&](Cpu &c) {
            turn[0] = Machine::thread(c);
            CHECK(!c.call(a->base + kBlockCode, {}, turn[1]) && !c.call(a->base + kValueCode, {}, turn[2]));
            c.write32(turn[1] + 4, 0x5678);
            return 0u;
        },
        0);
    m.process.startThread(turnStart, 0);
    m.process.runThreads();
    CHECK(turn[0] == kMainThread + 4 && turn[1] && turn[1] != blockA && turn[2] == 0x88776699u);
    CHECK(m.run(a->base + kValueCode) == 0x1234 && m.cpu.read32(turn[1] + 4) == 0x5678);
}

// The same on host threads: one each, copied from the template as it is
// when the thread is made; and a module loaded elsewhere than it asks.
void testHostThreadTls() {
    Machine m;
    CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
    m.process.useHostThreads();
    const uint32_t tib = m.cpu.fsBase;
    CHECK(m.cpu.read32(tib + 0x2c) == 0);
    CHECK(m.process.memory().claim(kBase, kImageSize));
    const Module *a = m.load("a.dll", Image{});
    if (!a)
        return;
    CHECK(a->base != kBase && a->image.tls && a->image.tls->directoryRva == kDirectory);
    CHECK(m.cpu.read32(a->base + kDirectory) == a->base + kTemplate);
    CHECK(m.cpu.read32(a->base + kData) == 0 && m.cpu.read32(tib + 0x2c) != 0);
    const uint32_t mine = m.run(a->base + kBlockCode);
    CHECK(mine == m.block(tib, 0) && m.run(a->base + kValueCode) == 0x88776655u);
    m.cpu.write32(mine + 4, 0x1234);
    m.cpu.write8(a->base + kTemplate + 4, 0x99);
    uint32_t seen[3]{};
    const uint32_t start = m.native(
        [&](Cpu &c) {
            seen[0] = Machine::thread(c);
            CHECK(!c.call(a->base + kBlockCode, {}, seen[1]) && !c.call(a->base + kValueCode, {}, seen[2]));
            c.write32(seen[1] + 4, 0x5678);
            return 0u;
        },
        4);
    Module program;
    program.entry = m.native(
        [&](Cpu &c) {
            const uint32_t thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
            m.call(c, "WaitForSingleObject", {thread, 5000});
            return 0u;
        },
        0);
    uint32_t code = 1;
    CHECK(!m.process.run(program, code) && code == 0);
    CHECK(seen[0] == kMainThread + 4 && seen[1] && seen[1] != mine && seen[2] == 0x88776699u);
    CHECK(m.run(a->base + kValueCode) == 0x1234);
}

// The TLS callbacks and DllMain: at the process's start, and in each
// thread at its start and end, but for TerminateThread.
void testCallbacks() {
    for (const char *ending : {"return", "ExitThread", "TerminateThread"}) {
        Machine m;
        CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
        m.process.useHostThreads();
        Image dll;
        dll.callbacks = {m.logs("callbackA")};
        dll.entry = m.logs("DllMain");
        const Module *a = m.load("a.dll", dll);
        if (!a)
            return;
        CHECK(!m.process.attach(*a));
        const std::string how = ending;
        const uint32_t start = m.native(
            [&](Cpu &c) {
                m.log.push_back("start @" + hex(Machine::thread(c)));
                if (how == "ExitThread")
                    m.call(c, "ExitThread", {5});
                if (how == "TerminateThread")
                    m.call(c, "TerminateThread", {0xfffffffeu, 6});
                return 0u;
            },
            4);
        Image exe;
        exe.dll = false;
        exe.base = 0x900000;
        exe.callbacks = {m.logs("callbackB")};
        exe.entry = m.native(
            [&](Cpu &c) {
                m.log.push_back("entry @" + hex(Machine::thread(c)));
                const uint32_t thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
                m.call(c, "WaitForSingleObject", {thread, 5000});
                return 0u;
            },
            0);
        const Module *b = m.load("b.exe", exe);
        uint32_t code = 1;
        CHECK(b && !m.process.run(*b, code) && code == 0);
        if (!b)
            return;
        const std::string ha = hex(a->base) + " ";
        const std::string hb = hex(b->base) + " ";
        std::string expected = "callbackA " + ha + "1 0 @104, DllMain " + ha + "1 1 @104, callbackB " + hb +
                               "1 0 @104, entry @104, callbackA " + ha + "2 0 @108, DllMain " + ha +
                               "2 0 @108, callbackB " + hb + "2 0 @108, start @108";
        if (how != "TerminateThread")
            expected += ", callbackB " + hb + "3 0 @108, DllMain " + ha + "3 0 @108, callbackA " + ha + "3 0 @108";
        CHECK(m.said() == expected);
    }

    // A callback that adds one is followed by it; one that faults fails
    // the start-up, naming it, before DllMain.
    Machine m;
    CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
    const uint32_t second = m.logs("second");
    const uint32_t first = m.native(
        [&](Cpu &c) {
            m.log.push_back("first");
            c.write32(c.arg(0) + kCallbackList + 4, second);
            return 0u;
        },
        12);
    Image dll;
    dll.callbacks = {first};
    dll.entry = m.logs("DllMain");
    const Module *a = m.load("a.dll", dll);
    CHECK(a && !m.process.attach(*a));
    if (!a)
        return;
    CHECK(m.said() == "first, second " + hex(a->base) + " 1 0 @104, DllMain " + hex(a->base) + " 1 1 @104");
    const uint32_t faults = m.process.memory().alloc(16);
    const std::vector<uint8_t> code{0xa1, 0x10, 0, 0, 0, 0xc2, 12, 0}; // mov eax, [0x10]; ret 12
    for (uint32_t k = 0; k < code.size(); ++k)
        m.cpu.write8(faults + k, code[k]);
    Image bad;
    bad.base = 0xa00000;
    bad.callbacks = {faults};
    bad.entry = m.logs("DllMain");
    const Module *c = m.load("c.dll", bad);
    if (!c)
        return;
    const Error e = m.process.attach(*c);
    CHECK(e && e.message.find("TLS callback at 0x" + std::string(8 - hex(faults).size(), '0') + hex(faults)) !=
                   std::string::npos);
    CHECK(m.said().empty());
}

// DllMain's thread notifications, stopped by DisableThreadLibraryCalls
// but where a module has static TLS; and lpvReserved, by how a DLL was
// loaded. A DLL LoadLibraryA loads has blocks on the threads running.
void testNotifications() {
    Machine m;
    CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
    m.process.useHostThreads();
    uint32_t disabled[3]{};
    auto dllMain = [&](const std::string &name, int which) {
        return m.native(
            [&m, &disabled, name, which](Cpu &c) {
                m.log.push_back(name + " " + hex(c.arg(1)) + " " + hex(c.arg(2)));
                if (c.arg(1) == 1)
                    disabled[which] = m.call(c, "DisableThreadLibraryCalls", {c.arg(0)});
                return 1u;
            },
            12);
    };
    Image withTls;
    withTls.entry = dllMain("a", 0);
    const Module *a = m.load("a.dll", withTls);
    Image without;
    without.base = 0xa00000;
    without.tls = false;
    without.entry = dllMain("b", 1);
    const Module *b = m.load("b.dll", without);
    if (!a || !b)
        return;
    CHECK(!m.process.attach(*a) && !m.process.attach(*b));
    CHECK(disabled[0] == 0 && disabled[1] == 1);
    CHECK(m.call("DisableThreadLibraryCalls", {0x1234}) == 0);
    m.said();

    // A thread running when c.dll is loaded: c's blocks are made for it,
    // and DllMain hears of its end, not its start.
    Image late;
    late.base = 0xc00000;
    late.entry = dllMain("c", 2);
    const std::filesystem::path file = m.onDisk("c.dll", late);
    const uint32_t loaded = m.call("CreateEventA", {0, 0, 0, 0});
    const uint32_t name = m.process.memory().alloc(16);
    m.cpu.writeString(name, "c.dll", 16);
    uint32_t threadBlock = 0;
    uint32_t threadValue = 0;
    uint32_t lateBase = 0;
    const uint32_t start = m.native(
        [&](Cpu &c) {
            m.call(c, "WaitForSingleObject", {loaded, 5000});
            CHECK(!c.call(lateBase + kBlockCode, {}, threadBlock) && !c.call(lateBase + kValueCode, {}, threadValue));
            return 0u;
        },
        4);
    Module program;
    program.entry = m.native(
        [&](Cpu &c) {
            const uint32_t thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
            m.call(c, "Sleep", {1});
            lateBase = m.call(c, "LoadLibraryA", {name});
            m.call(c, "SetEvent", {loaded});
            m.call(c, "WaitForSingleObject", {thread, 5000});
            return 0u;
        },
        0);
    uint32_t code = 1;
    CHECK(!m.process.run(program, code) && code == 0);
    std::filesystem::remove(file);
    CHECK(lateBase == 0xc00000 && m.cpu.read32(lateBase + kData) == 1);
    CHECK(threadBlock && threadValue == 0x88776655u &&
          bytes(m.cpu, threadBlock, 8) == bytes(m.cpu, lateBase + kTemplate, 8));
    // a's thread start and end (its DisableThreadLibraryCalls failed), c's
    // start-up with lpvReserved null and the thread's end; b's none.
    CHECK(m.said() == "a 2 0, c 1 0, c 3 0, a 3 0");
    CHECK(disabled[2] == 0);
}

// NT 5's TlsAlloc: 1088 indexes, those from 64 in TlsExpansionSlots; an
// index given again reads 0 in every thread; and each thread its own last
// error, on threads that take turns too.
void testIndexesAndErrors() {
    Machine m;
    CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
    m.process.useHostThreads();
    const uint32_t tib = m.cpu.fsBase;
    for (uint32_t i = 0; i < 1088; ++i)
        if (m.call("TlsAlloc", {}) != i) {
            CHECK(false);
            break;
        }
    CHECK(m.call("TlsAlloc", {}) == 0xffffffffu && m.process.lastError() == 259);
    CHECK(m.cpu.read32(tib + 0xf94) == 0);
    m.call("SetLastError", {kSomeError});
    CHECK(m.call("TlsGetValue", {64}) == 0 && m.process.lastError() == 0);
    CHECK(m.call("TlsSetValue", {64, 7}) == 1 && m.call("TlsSetValue", {1087, 8}) == 1);
    const uint32_t expansion = m.cpu.read32(tib + 0xf94);
    CHECK(expansion && m.cpu.read32(expansion) == 7 && m.cpu.read32(expansion + 4 * 1023) == 8);
    CHECK(m.call("TlsGetValue", {64}) == 7 && m.call("TlsGetValue", {1087}) == 8);
    CHECK(m.call("TlsGetValue", {1088}) == 0 && m.process.lastError() == 87);
    CHECK(m.call("TlsSetValue", {1088, 1}) == 0 && m.process.lastError() == 87);
    CHECK(m.call("TlsFree", {64}) == 1 && m.call("TlsFree", {64}) == 0 && m.process.lastError() == 87);
    CHECK(m.call("TlsAlloc", {}) == 64 && m.call("TlsGetValue", {64}) == 0);
    m.call("TlsSetValue", {0, 0x33});
    m.call("TlsFree", {0});

    const uint32_t first = m.call("CreateEventA", {0, 0, 0, 0});
    const uint32_t second = m.call("CreateEventA", {0, 0, 0, 0});
    uint32_t threadSaw[2]{};
    const uint32_t start = m.native(
        [&](Cpu &c) {
            m.call(c, "TlsSetValue", {0, 0x22});
            m.call(c, "SetLastError", {9});
            m.call(c, "SetEvent", {first});
            m.call(c, "WaitForSingleObject", {second, 5000});
            threadSaw[0] = m.call(c, "GetLastError", {});
            threadSaw[1] = m.call(c, "TlsGetValue", {0});
            return 0u;
        },
        4);
    uint32_t mainSaw[2]{};
    Module program;
    program.entry = m.native(
        [&](Cpu &c) {
            CHECK(m.call(c, "TlsAlloc", {}) == 0);
            m.call(c, "TlsSetValue", {0, 0x11});
            m.call(c, "SetLastError", {5});
            const uint32_t thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
            m.call(c, "WaitForSingleObject", {first, 5000});
            mainSaw[0] = m.call(c, "GetLastError", {});
            m.call(c, "TlsFree", {0});
            CHECK(m.call(c, "TlsAlloc", {}) == 0);
            mainSaw[1] = m.call(c, "TlsGetValue", {0});
            m.call(c, "SetEvent", {second});
            m.call(c, "WaitForSingleObject", {thread, 5000});
            return 0u;
        },
        0);
    uint32_t code = 1;
    CHECK(!m.process.run(program, code) && code == 0);
    CHECK(mainSaw[0] == 5 && mainSaw[1] == 0);
    CHECK(threadSaw[0] == 9 && threadSaw[1] == 0);

    Machine turns;
    CHECK(turns.process.setLoader(x86::Win32Process::ntLoader()));
    turns.process.setLastError(5);
    uint32_t turnSaw = 0;
    const uint32_t turnStart = turns.native(
        [&](Cpu &) {
            turnSaw = turns.process.lastError();
            turns.process.setLastError(9);
            return 0u;
        },
        0);
    turns.process.startThread(turnStart, 0);
    turns.process.runThreads();
    CHECK(turnSaw == 0 && turns.process.lastError() == 5);
}

// Windows 95 to Me's: static TLS for what's loaded before the program
// runs, not for what LoadLibraryA loads; no callbacks, nor DllMain told of
// threads.
void testWindows9x() {
    Machine m;
    const x86::WindowsVersion *me = x86::findWindowsVersion("me");
    CHECK(me);
    m.process.setWindowsVersion(me);
    m.process.useHostThreads();
    const uint32_t tib = m.cpu.fsBase;
    Image image;
    image.callbacks = {m.logs("callback")};
    image.entry = m.logs("DllMain");
    const Module *a = m.load("a.dll", image);
    if (!a)
        return;
    CHECK(!m.process.attach(*a));
    CHECK(m.cpu.read32(a->base + kData) == 0 && m.run(a->base + kBlockCode) == m.block(tib, 0));
    Image late;
    late.base = 0xc00000;
    const std::filesystem::path file = m.onDisk("late9x.dll", late);
    const uint32_t name = m.text("late9x.dll");
    const uint32_t start = m.native([](Cpu &) { return 0u; }, 4);
    uint32_t lateBase = 0;
    Module program;
    program.entry = m.native(
        [&](Cpu &c) {
            lateBase = m.call(c, "LoadLibraryA", {name});
            const uint32_t thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
            m.call(c, "WaitForSingleObject", {thread, 5000});
            return 0u;
        },
        0);
    uint32_t code = 1;
    CHECK(!m.process.run(program, code) && code == 0);
    std::filesystem::remove(file);
    CHECK(lateBase == 0xc00000 && m.cpu.read32(lateBase + kData) == kIndexWord);
    CHECK(m.said() == "DllMain " + hex(a->base) + " 1 0 @104");
}

// A thread ended part way through its notifications, by the process's end
// or by TerminateThread, ends quietly: the run doesn't fail.
void testEndedInNotification() {
    for (const bool terminated : {false, true}) {
        Machine m;
        CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
        m.process.useHostThreads();
        const uint32_t inside = m.call("CreateEventA", {0, 0, 0, 0});
        // In its start's notification (TerminateThread's) or its end's (the
        // process's): it says so, then waits, and its wait fails.
        const uint32_t reason = terminated ? 2 : 3;
        Image dll;
        dll.entry = m.native(
            [&m, inside, reason](Cpu &c) {
                if (c.arg(1) == reason) {
                    m.call(c, "SetEvent", {inside});
                    uint32_t ignored = 0;
                    (void)c.call(m.process.provided(kKernel, "Sleep"), {5000}, ignored);
                }
                return 1u;
            },
            12);
        const Module *a = m.load("a.dll", dll);
        if (!a)
            return;
        CHECK(!m.process.attach(*a));
        bool ran = false;
        const uint32_t start = m.native(
            [&ran](Cpu &) {
                ran = true;
                return 0u;
            },
            4);
        Module program;
        program.entry = m.native(
            [&](Cpu &c) {
                const uint32_t thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
                m.call(c, "WaitForSingleObject", {inside, 5000});
                if (terminated) {
                    m.call(c, "TerminateThread", {thread, 9});
                    m.call(c, "WaitForSingleObject", {thread, 5000});
                }
                return 7u;
            },
            0);
        uint32_t code = 0;
        const Error e = m.process.run(program, code);
        if (e)
            std::fprintf(stderr, "%s\n", e.message.c_str());
        CHECK(!e && code == 7);
        CHECK(ran == !terminated);
    }
}

// A thread waiting for the loader, which another holds in a DllMain, and
// terminated meanwhile, never runs its function.
void testTerminatedWaiting() {
    Machine m;
    CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
    m.process.useHostThreads();
    Image first;
    first.entry = m.logs("a");
    const Module *a = m.load("a.dll", first);
    if (!a)
        return;
    CHECK(!m.process.attach(*a));
    m.said();
    uint32_t thread = 0;
    Image late;
    late.base = 0xc00000;
    late.entry = m.native(
        [&](Cpu &c) {
            if (c.arg(1) == 1) {
                m.call(c, "Sleep", {20}); // the thread waits for the loader meanwhile
                m.call(c, "TerminateThread", {thread, 9});
            }
            return 1u;
        },
        12);
    const std::filesystem::path file = m.onDisk("waits.dll", late);
    bool ran = false;
    const uint32_t start = m.native(
        [&ran](Cpu &) {
            ran = true;
            return 0u;
        },
        4);
    const uint32_t name = m.text("waits.dll");
    Module program;
    program.entry = m.native(
        [&](Cpu &c) {
            thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
            CHECK(m.call(c, "LoadLibraryA", {name}) == 0xc00000);
            CHECK(m.call(c, "WaitForSingleObject", {thread, 5000}) == 0);
            return 7u;
        },
        0);
    uint32_t code = 0;
    CHECK(!m.process.run(program, code) && code == 7);
    std::filesystem::remove(file);
    CHECK(!ran && m.said().empty());
}

// lpvReserved is each load's own, though another thread's LoadLibraryA
// waits for the loader meanwhile.
void testReservedEach() {
    Machine m;
    CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
    m.process.useHostThreads();
    const uint32_t running = m.call("CreateEventA", {0, 0, 0, 0});
    const uint32_t go = m.call("CreateEventA", {0, 0, 0, 0});
    Image first;
    first.entry = m.native(
        [&](Cpu &c) {
            m.log.push_back("a " + hex(c.arg(1)) + " " + hex(c.arg(2)));
            if (c.arg(1) == 1) {
                m.call(c, "SetEvent", {go});
                m.call(c, "Sleep", {20}); // the other thread's load waits meanwhile
            }
            return 1u;
        },
        12);
    Image second;
    second.base = 0xc00000;
    second.entry = m.logs("b");
    const std::filesystem::path fileA = m.onDisk("reserved-a.dll", first);
    const std::filesystem::path fileB = m.onDisk("reserved-b.dll", second);
    const uint32_t nameA = m.text("reserved-a.dll");
    const uint32_t nameB = m.text("reserved-b.dll");
    const uint32_t start = m.native(
        [&](Cpu &c) {
            m.call(c, "SetEvent", {running});
            m.call(c, "WaitForSingleObject", {go, 5000});
            CHECK(m.call(c, "LoadLibraryA", {nameB}) == 0xc00000);
            return 0u;
        },
        4);
    Module program;
    program.entry = m.native(
        [&](Cpu &c) {
            const uint32_t thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
            m.call(c, "WaitForSingleObject", {running, 5000});
            CHECK(m.call(c, "LoadLibraryA", {nameA}) == kBase);
            m.call(c, "WaitForSingleObject", {thread, 5000});
            return 0u;
        },
        0);
    uint32_t code = 1;
    CHECK(!m.process.run(program, code) && code == 0);
    std::filesystem::remove(fileA);
    std::filesystem::remove(fileB);
    const std::string said = m.said();
    CHECK(said.find("a 1 0") != std::string::npos);
    CHECK(said.find("b c00000 1 0 @108") != std::string::npos);
}

// A fault in a DllMain or TLS callback of a DLL LoadLibraryA loads goes on
// out of LoadLibraryA, as the program's own: caught further out, as a
// handler of the program's would, it leaves the loader free, so another
// thread starts.
void testFaultPassedOn() {
    for (const bool callback : {false, true}) {
        Machine m;
        CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
        m.process.useHostThreads();
        Image first;
        first.entry = m.logs("a");
        const Module *a = m.load("a.dll", first);
        if (!a)
            return;
        CHECK(!m.process.attach(*a));
        m.said();
        Image bad;
        bad.base = 0xc00000;
        if (callback) {
            bad.callbacks = {m.faults()};
            bad.entry = m.logs("bad");
        } else {
            bad.entry = m.faults();
        }
        const std::filesystem::path file = m.onDisk("faults.dll", bad);
        const uint32_t name = m.text("faults.dll");
        bool ran = false;
        const uint32_t start = m.native(
            [&ran](Cpu &) {
                ran = true;
                return 0u;
            },
            4);
        bool passedOn = false;
        uint32_t waited = 1;
        Module program;
        program.entry = m.native(
            [&](Cpu &c) {
                try {
                    uint32_t loaded = 0;
                    (void)c.call(m.process.provided(kKernel, "LoadLibraryA"), {name}, loaded);
                } catch (...) {
                    passedOn = true;
                }
                const uint32_t thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
                waited = m.call(c, "WaitForSingleObject", {thread, 2000});
                return 0u;
            },
            0);
        uint32_t code = 1;
        CHECK(!m.process.run(program, code) && code == 0);
        std::filesystem::remove(file);
        CHECK(passedOn && waited == 0 && ran);
        CHECK(m.said() == "a " + hex(a->base) + " 2 0 @108, a " + hex(a->base) + " 3 0 @108");
    }
}

// The EXE's callbacks for the process's start hold the loader: a thread a
// DllMain made before is told of its start only after them.
void testExeCallbacksHold() {
    Machine m;
    CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
    m.process.useHostThreads();
    const uint32_t start = m.native(
        [&m](Cpu &) {
            m.log.push_back("start");
            return 0u;
        },
        4);
    uint32_t thread = 0;
    Image dll;
    dll.entry = m.native(
        [&](Cpu &c) {
            m.log.push_back("a " + hex(c.arg(1)));
            if (c.arg(1) == 1)
                thread = m.call(c, "CreateThread", {0, 0, start, 0, 0, 0});
            return 1u;
        },
        12);
    const Module *a = m.load("a.dll", dll);
    if (!a)
        return;
    CHECK(!m.process.attach(*a) && thread);
    Image exe;
    exe.dll = false;
    exe.base = 0x900000;
    exe.callbacks = {m.native(
        [&](Cpu &c) {
            m.log.push_back("exe " + hex(c.arg(1)));
            if (c.arg(1) == 1) {
                m.call(c, "Sleep", {20}); // the thread waits for the loader meanwhile
                m.log.push_back("exe 1 done");
            }
            return 0u;
        },
        12)};
    exe.entry = m.native(
        [&](Cpu &c) {
            m.log.push_back("entry");
            m.call(c, "WaitForSingleObject", {thread, 5000});
            return 0u;
        },
        0);
    const Module *b = m.load("b.exe", exe);
    uint32_t code = 1;
    CHECK(b && !m.process.run(*b, code) && code == 0);
    CHECK(m.said() == "a 1, exe 1, exe 1 done, entry, a 2, exe 2, start, exe 3, a 3");
}

// A Sleep in a notification of a thread that takes turns returns at once:
// the thread goes on to its function, every module told.
void testTurnSleep() {
    Machine m;
    CHECK(m.process.setLoader(x86::Win32Process::ntLoader()));
    Image first;
    first.entry = m.native(
        [&](Cpu &c) {
            if (c.arg(1) != 1) {
                m.call(c, "Sleep", {50});
                m.log.push_back("a " + hex(c.arg(1)));
            }
            return 1u;
        },
        12);
    Image second;
    second.base = 0xa00000;
    second.tls = false;
    second.entry = m.native(
        [&](Cpu &c) {
            if (c.arg(1) != 1)
                m.log.push_back("b " + hex(c.arg(1)));
            return 1u;
        },
        12);
    const Module *a = m.load("a.dll", first);
    const Module *b = m.load("b.dll", second);
    if (!a || !b)
        return;
    CHECK(!m.process.attach(*a) && !m.process.attach(*b));
    std::string output;
    m.process.output = [&output](const std::string &s) { output += s; };
    // Its function: says it started, calls Sleep(0), then notes it woke;
    // guest code, so its Sleep gives way.
    bool slept = false;
    const uint32_t said = m.native(
        [&m](Cpu &) {
            m.log.push_back("start");
            return 0u;
        },
        0);
    const uint32_t woke = m.native(
        [&slept](Cpu &) {
            slept = true;
            return 0u;
        },
        0);
    const uint32_t start = m.process.memory().alloc(32);
    std::vector<uint8_t> code;
    auto call = [&code](uint32_t to) { // mov eax, to; call eax
        code.push_back(0xb8);
        for (int k = 0; k < 4; ++k)
            code.push_back(uint8_t(to >> (8 * k)));
        code.insert(code.end(), {0xff, 0xd0});
    };
    call(said);
    code.insert(code.end(), {0x6a, 0x00}); // push 0
    call(m.process.provided(kKernel, "Sleep"));
    call(woke);
    code.push_back(0xc3);
    for (uint32_t k = 0; k < code.size(); ++k)
        m.cpu.write8(start + k, code[k]);
    m.process.startThread(start, 0);
    m.process.runThreads();
    CHECK(m.said() == "a 2, b 2, start" && !slept);
    m.process.runThreads();
    CHECK(m.said() == "b 3, a 3" && slept);
    CHECK(output.empty() && m.process.threadsRunning() == 0);
}

// A TLS directory past the image's end, though its section has data in
// the file, is no directory: the load fails under static TLS, and without
// it no callback is read from what follows the image.
void testDirectoryOutside() {
    for (const bool staticTls : {true, false}) {
        Machine m;
        Loader loader;
        loader.staticTls = staticTls;
        loader.tlsCallbacks = true;
        CHECK(m.process.setLoader(loader));
        std::vector<uint8_t> file = build(Image{});
        file[0x98 + 56] = 0x00, file[0x98 + 57] = 0x40; // SizeOfImage 0x4000: the directory at its end
        // What follows the image looks like a directory, with a callback.
        const uint32_t after = kBase + kDirectory;
        const uint32_t list = after + 0x100;
        m.cpu.write32(after, kBase + kTemplate);
        m.cpu.write32(after + 4, kBase + kTemplate + 8);
        m.cpu.write32(after + 8, kBase + kData);
        m.cpu.write32(after + 12, list);
        m.cpu.write32(list, m.logs("callback"));
        const Module *out = nullptr;
        const Error e = m.process.load("a.dll", file, out);
        if (staticTls) {
            CHECK(e && e.message.find("isn't in its image") != std::string::npos && !out);
            continue;
        }
        CHECK(!e && out && out->size == 0x4000);
        if (out)
            CHECK(!m.process.attach(*out));
        CHECK(m.said().empty());
    }
}

} // namespace

static const test::Suite
    kSuite("common.unit.windows_tls",
           {{"parse", [](const std::filesystem::path &) { testParse(); }},
            {"legacy load", [](const std::filesystem::path &) { testLegacyLoad(); }},
            {"legacy blocks", [](const std::filesystem::path &) { testLegacyBlocks(); }},
            {"legacy threads", [](const std::filesystem::path &) { testLegacyThreads(); }},
            {"choosing", [](const std::filesystem::path &) { testChoosing(); }},
            {"static tls", [](const std::filesystem::path &) { testStaticTls(true, true); }},
            {"static tls, no jit", [](const std::filesystem::path &) { testStaticTls(true, false); }},
            {"static tls, no cache", [](const std::filesystem::path &) { testStaticTls(false, false); }},
            {"host threads", [](const std::filesystem::path &) { testHostThreadTls(); }},
            {"callbacks", [](const std::filesystem::path &) { testCallbacks(); }},
            {"notifications", [](const std::filesystem::path &) { testNotifications(); }},
            {"indexes and errors", [](const std::filesystem::path &) { testIndexesAndErrors(); }},
            {"windows 9x", [](const std::filesystem::path &) { testWindows9x(); }},
            {"ended in a notification", [](const std::filesystem::path &) { testEndedInNotification(); }},
            {"terminated waiting", [](const std::filesystem::path &) { testTerminatedWaiting(); }},
            {"reserved, each load's", [](const std::filesystem::path &) { testReservedEach(); }},
            {"fault passed on", [](const std::filesystem::path &) { testFaultPassedOn(); }},
            {"exe callbacks hold the loader", [](const std::filesystem::path &) { testExeCallbacksHold(); }},
            {"sleep in a turn's notification", [](const std::filesystem::path &) { testTurnSleep(); }},
            {"directory outside the image", [](const std::filesystem::path &) { testDirectoryOutside(); }}});
