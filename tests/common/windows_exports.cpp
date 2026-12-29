// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What GetProcAddress and LoadLibraryA find, and what imports bind to
// (docs/common/x86/windows.md#what-getprocaddress-finds): stand-ins given
// an address only when imported, stand-ins by ordinal, forwarded exports
// and their cycles, on small PE images made here. The default loader,
// Loader{}, which the engine tests' records rest on, is pinned first. Then
// the budget of native functions, and what a process with every library
// uses of it. Last, loadProgram: a program and the DLLs it needs, from its
// folder.
//
//   reluva-tests common.unit.windows_exports

#include "audio/mixer.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/glide/voodoo.h"
#include "graphics/glide/pipeline.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/winsock.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using namespace reluva;

namespace {

using x86::Cpu;
using Loader = x86::Win32Process::Loader;
using Module = x86::Win32Process::Module;

constexpr uint32_t kSomeError = 0x1234;
constexpr uint32_t kProcNotFound = 127;
constexpr uint32_t kModNotFound = 126;

// mov eax, 7; ret, and mov eax, 8; ret.
const std::vector<uint8_t> kCode{0xb8, 7, 0, 0, 0, 0xc3, 0, 0, 0xb8, 8, 0, 0, 0, 0xc3};
constexpr uint32_t kSeven = 0;
constexpr uint32_t kEight = 8;

// A DLL of that name: `exports` into kCode.
std::vector<uint8_t> dll(const std::string &name, const std::vector<test::TestPe::Export> &exports,
                         uint32_t base = 0x10000000) {
    test::TestPe pe;
    pe.base = base;
    pe.code = kCode;
    pe.exports = exports;
    pe.exportName = name;
    return test::writePe(pe);
}

// A process, under `loader`, with a DLL stood in for: ORD.dll's Named and
// its ordinal 7, which a program importing by ordinal finds as "#7".
struct Machine {
    Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};

    explicit Machine(const Loader &loader) {
        CHECK(process.setLoader(loader));
        process.provideStdcall("ORD.dll", "Named", 0, [](Cpu &) { return 1u; });
        process.provideStdcall("ORD.dll", "#7", 0, [](Cpu &) { return 7u; });
        process.provideWhenImported("LAZY.dll", "Later", [](Cpu &c) {
            c.reg[Cpu::EAX] = 0x1a7e;
            return 0u;
        });
    }
    const Module *load(const std::string &name, const std::vector<uint8_t> &bytes) {
        const Module *m = nullptr;
        const Error e = process.load(name, bytes, m);
        if (e)
            std::fprintf(stderr, "%s\n", e.message.c_str());
        CHECK(!e && m);
        return m;
    }
    // A program importing `functions` from `from`, and what each was bound to.
    std::vector<uint32_t> imports(const std::string &from, const std::vector<std::string> &functions) {
        test::TestPe pe;
        pe.dll = false;
        pe.base = 0x400000;
        pe.imports = {{from, functions}};
        const Module *program = load("game.exe", test::writePe(pe));
        std::vector<uint32_t> bound;
        if (program)
            for (const PeImage::Import &f : program->image.imports[0].functions)
                bound.push_back(cpu.read32(program->base + f.iatRva));
        return bound;
    }
    uint32_t kernel(const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(!cpu.call(process.provided("KERNEL32.dll", name), args, r));
        return r;
    }
    uint32_t text(const std::string &s) {
        const uint32_t at = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(at, s, uint32_t(s.size() + 1));
        return at;
    }
    uint32_t library(const std::string &name) { return kernel("LoadLibraryA", {text(name)}); }
    // GetProcAddress's answer, by name or by ordinal, and the last error (kSomeError before).
    std::pair<uint32_t, uint32_t> find(uint32_t handle, const std::string &name) {
        process.setLastError(kSomeError);
        const uint32_t r = kernel("GetProcAddress", {handle, text(name)});
        return {r, process.lastError()};
    }
    std::pair<uint32_t, uint32_t> find(uint32_t handle, uint32_t ordinal) {
        process.setLastError(kSomeError);
        const uint32_t r = kernel("GetProcAddress", {handle, ordinal});
        return {r, process.lastError()};
    }
    uint32_t run(uint32_t address) {
        uint32_t r = 0;
        const Error e = cpu.call(address, {}, r);
        if (e)
            std::fprintf(stderr, "%s\n", e.message.c_str());
        CHECK(!e);
        return r;
    }
    uint32_t probe() {
        return process.provide("PROBE.dll", "Probe", [](Cpu &) { return 0u; });
    }
};

Loader fullLookup() {
    Loader l;
    l.fullLookup = true;
    return l;
}

// BASE.dll exports Seven (1) and Eight (2); FWD.dll forwards to them by
// name and by ordinal, to stand-ins, and in cycles.
const std::vector<test::TestPe::Export> kBase = {{"Seven", 1, kSeven, ""}, {"Eight", 2, kEight, ""}};
const std::vector<test::TestPe::Export> kForwards = {
    {"ToSeven", 1, 0, "BASE.Seven"},
    {"ToEight", 2, 0, "BASE.#2"},
    {"", 3, 0, "BASE.Seven"}, // by ordinal alone
    {"ToKernel", 4, 0, "KERNEL32.GetCurrentProcessId"},
    {"ToOrdinal", 5, 0, "ORD.#7"},
    {"ToLater", 6, 0, "LAZY.Later"},
    {"ToVersion", 7, 0, "VERSION.VerLanguageNameA"},
    {"Self", 8, 0, "FWD.Self"},
    {"Ping", 9, 0, "FWD.Pong"},
    {"Pong", 10, 0, "FWD.Ping"},
    {"ToNothing", 11, 0, "BASE.Nothing"},
    {"ToBadOrdinal", 12, 0, "BASE.#x"},
    {"Own", 13, kEight, ""},
};

// The default loader answers as it always has: stand-ins only by name and
// once they have an address, forwarders not followed, VERSION.dll not
// found by name.
void testDefault() {
    Machine m{Loader{}};
    const uint32_t ord = m.library("ORD.dll");
    CHECK(ord != 0);
    CHECK(m.find(ord, "Named").first == m.process.provided("ORD.dll", "Named"));
    CHECK(m.find(ord, 7) == std::pair(0u, kProcNotFound));
    m.process.setLastError(kSomeError);
    CHECK(m.library("LAZY.dll") == 0 && m.process.lastError() == kModNotFound);
    CHECK(m.library("version.dll") == 0);
    const uint32_t probed = m.probe();
    const Module *base = m.load("BASE.dll", dll("BASE.dll", kBase));
    const Module *fwd = m.load("FWD.dll", dll("FWD.dll", kForwards, 0x20000000));
    CHECK(base && fwd);
    if (!base || !fwd)
        return;
    CHECK(m.find(fwd->base, "Own").first == fwd->base + 0x1000 + kEight);
    CHECK(m.find(fwd->base, "ToSeven") == std::pair(0u, kProcNotFound));
    CHECK(m.find(fwd->base, 3).first == 0);
    // Forwarded imports are missing, each taking the next native.
    const std::vector<uint32_t> bound = m.imports("FWD.dll", {"ToSeven", "ToKernel"});
    CHECK(bound.size() == 2 && bound[0] == probed + 16 && bound[1] == probed + 32);
    CHECK(m.process.missingImports() == std::vector<std::string>({"FWD.dll!ToSeven", "FWD.dll!ToKernel"}));
}

// What an import provided only when imported is found by: LoadLibraryA
// finds its DLL, and GetProcAddress gives it the next native address, the
// same each time and for a program importing it after.
void testWhenImported() {
    Machine m{fullLookup()};
    const uint32_t probed = m.probe();
    m.process.setLastError(kSomeError);
    const uint32_t lazy = m.library("lazy.dll");
    CHECK(lazy != 0 && m.process.lastError() == kSomeError);
    CHECK(m.kernel("GetModuleHandleA", {m.text("LAZY")}) == lazy);
    const uint32_t later = m.find(lazy, "Later").first;
    CHECK(later == probed + 16);
    CHECK(m.run(later) == 0x1a7e);
    CHECK(m.find(lazy, "Later").first == later);
    CHECK(m.find(lazy, "Sooner") == std::pair(0u, kProcNotFound));
    CHECK(m.imports("LAZY.dll", {"Later"}) == std::vector<uint32_t>{later});
    CHECK(m.probe() == probed + 32);

    // VERSION.dll's, by name, as Jinx at the Sphinx loads it.
    m.process.setLastError(kSomeError);
    const uint32_t version = m.library("version.dll");
    CHECK(version != 0 && m.process.lastError() == kSomeError);
    const uint32_t size = m.find(version, "GetFileVersionInfoSizeA").first;
    CHECK(size == probed + 48);
    const uint32_t handle = m.process.memory().alloc(4);
    m.cpu.write32(handle, kSomeError);
    m.process.setLastError(0);
    uint32_t r = 1;
    CHECK(!m.cpu.call(size, {m.text("C:\\NOSUCH.DLL"), handle}, r));
    CHECK(r == 0 && m.cpu.read32(handle) == 0 && m.process.lastError() != 0);
    const uint32_t name = m.find(version, "VerLanguageNameA").first;
    const uint32_t buffer = m.process.memory().alloc(64);
    CHECK(name && !m.cpu.call(name, {0x0409, buffer, 64}, r) && r == 23);
    CHECK(m.cpu.string(buffer) == "English (United States)");
    CHECK(m.find(version, "VerFindFileA") == std::pair(0u, kProcNotFound));
}

// A stand-in's ordinals, where it has them; and a missing import's stub,
// which an import binds to, isn't what GetProcAddress finds.
void testOrdinals() {
    Machine m{fullLookup()};
    const uint32_t ord = m.library("ORD.dll");
    CHECK(ord != 0);
    const uint32_t seventh = m.find(ord, 7).first;
    CHECK(seventh == m.process.provided("ORD.dll", "#7") && m.run(seventh) == 7);
    CHECK(m.find(ord, 8) == std::pair(0u, kProcNotFound));
    CHECK(m.find(ord, "Named").first == m.process.provided("ORD.dll", "Named"));
    const uint32_t kernel = m.kernel("GetModuleHandleA", {m.text("kernel32.dll")});
    CHECK(m.find(kernel, 1) == std::pair(0u, kProcNotFound));
    CHECK(m.find(kernel, "GetCurrentProcessId").first == m.process.provided("KERNEL32.dll", "GetCurrentProcessId"));
    const std::vector<uint32_t> bound = m.imports("ORD.dll", {"Nothing"});
    CHECK(bound.size() == 1 && bound[0] != 0);
    CHECK(m.process.missingImports() == std::vector<std::string>{"ORD.dll!Nothing"});
    CHECK(m.find(ord, "Nothing") == std::pair(0u, kProcNotFound));
}

// Forwarders, to a loaded module by name and by ordinal, to stand-ins
// (those given an address when imported among them), and in cycles, for
// GetProcAddress and for imports alike.
void testForwarders() {
    Machine m{fullLookup()};
    const Module *base = m.load("BASE.dll", dll("BASE.dll", kBase));
    const Module *fwd = m.load("FWD.dll", dll("FWD.dll", kForwards, 0x20000000));
    CHECK(base && fwd);
    if (!base || !fwd)
        return;
    const uint32_t seven = base->base + 0x1000 + kSeven;
    const uint32_t eight = base->base + 0x1000 + kEight;
    CHECK(m.find(fwd->base, "ToSeven").first == seven && m.run(seven) == 7);
    CHECK(m.find(fwd->base, "ToEight").first == eight && m.run(eight) == 8);
    CHECK(m.find(fwd->base, 3).first == seven);
    CHECK(m.find(fwd->base, 2).first == eight);
    CHECK(m.find(fwd->base, "Own").first == fwd->base + 0x1000 + kEight);
    const uint32_t pid = m.find(fwd->base, "ToKernel").first;
    CHECK(pid == m.process.provided("KERNEL32.dll", "GetCurrentProcessId") && m.run(pid) == 0x100);
    CHECK(m.find(fwd->base, "ToOrdinal").first == m.process.provided("ORD.dll", "#7"));
    const uint32_t probed = m.probe();
    const uint32_t later = m.find(fwd->base, "ToLater").first;
    CHECK(later == probed + 16 && m.run(later) == 0x1a7e);
    CHECK(m.find(fwd->base, "ToVersion").first == probed + 32);
    for (const char *none : {"Self", "Ping", "Pong", "ToNothing", "ToBadOrdinal"})
        CHECK(m.find(fwd->base, none) == std::pair(0u, kProcNotFound));
    CHECK(m.find(fwd->base, 14) == std::pair(0u, kProcNotFound));

    // Imports go the same way; those that lead nowhere are missing, by the
    // name the program gave.
    const std::vector<uint32_t> bound = m.imports("FWD.dll", {"ToSeven", "ToEight", "ToLater", "Ping", "Self"});
    CHECK(bound.size() == 5);
    if (bound.size() == 5)
        CHECK(bound[0] == seven && bound[1] == eight && bound[2] == later && bound[3] == probed + 48 &&
              bound[4] == probed + 64);
    CHECK(m.process.missingImports() == std::vector<std::string>({"FWD.dll!Ping", "FWD.dll!Self"}));
}

// The Windows versions' loaders look up in full; the default doesn't.
void testLoaders() {
    CHECK(!Loader{}.fullLookup);
    CHECK(x86::Win32Process::ntLoader().fullLookup);
    CHECK(x86::Win32Process::windows9xLoader().fullLookup);
}

// The natives past the budget all get one address, whose call stops the
// run naming them; those given before keep theirs.
void testBudget() {
    Cpu cpu{1u << 20, 4};
    cpu.setStack(0x80000);
    std::vector<uint32_t> given;
    for (int i = 0; i < 4; ++i)
        given.push_back(cpu.addNative("fits" + std::to_string(i), [](Cpu &c) {
            c.reg[Cpu::EAX] = 5;
            return 0u;
        }));
    CHECK(cpu.nativeCount() == 4 && cpu.maxNatives() == 4 && cpu.nativesRefused().empty());
    for (size_t i = 1; i < given.size(); ++i)
        CHECK(given[i] == given[0] + 16 * uint32_t(i));
    const uint32_t over = cpu.addNative("DSOUND.dll!TooMany", [](Cpu &) { return 0u; });
    const uint32_t again = cpu.addNative("DSOUND.dll!TooMany2", [](Cpu &) { return 0u; });
    CHECK(over != 0 && over == again && cpu.nativeName(over) == nullptr);
    CHECK(cpu.nativeCount() == 4);
    CHECK(cpu.nativesRefused() == std::vector<std::string>({"DSOUND.dll!TooMany", "DSOUND.dll!TooMany2"}));
    uint32_t r = 0;
    const Error e = cpu.call(over, {}, r);
    CHECK(e && e.message.find("no room") != std::string::npos &&
          e.message.find("one of 2 (the first DSOUND.dll!TooMany)") != std::string::npos &&
          e.message.find("room for 4") != std::string::npos);
    CHECK(!cpu.call(given[3], {}, r) && r == 5);
}

// A process as the hosts make one, with MSVCRT, the libraries' defaults and
// the XP era's calls, fits the usual budget with an eighth of it to spare;
// one with every library, the 2 runtimes of Visual C++ .NET and Winsock
// among them, fits kMostNatives with a fifth.
void testEveryLibrary() {
    {
        Cpu cpu{64u << 20};
        x86::Win32Process process{cpu};
        x86::addMsvcrt(process);
        audio::Mixer mixer{22050};
        x86::MediaLibraries::Machine usual;
        usual.waveMixer = &mixer;
        usual.midiMixer = &mixer;
        x86::MediaLibraries media{process, usual};
        process.provideXpCalls();
        CHECK(cpu.maxNatives() == Cpu::kUsualNatives && cpu.nativesRefused().empty());
        CHECK(cpu.nativeCount() <= Cpu::kUsualNatives - Cpu::kUsualNatives / 8);
    }
    Cpu cpu{64u << 20, Cpu::kMostNatives};
    x86::Win32Process process{cpu};
    x86::addMsvcrt(process);
    x86::addMsvcr70(process);
    x86::addMsvcr71(process);
    x86::Winsock winsock{process, nullptr};
    audio::Mixer mixer{22050};
    x86::MediaLibraries::Machine every;
    every.waveMixer = &mixer;
    every.midiMixer = &mixer;
    every.directMusicMixer = &mixer;
    every.directShowMixer = &mixer;
    every.directX8 = true;
    every.a3d = true;
    every.vertexBlending = true;
    every.mp3Codec = true;
    every.waveMapper = true;
    every.voodooOpenGl = true;
    every.voodoo = glide::voodoo2Board();
    every.displayModes.more = true;
    x86::MediaLibraries media{process, every};
    process.provideXpCalls();
    CHECK(cpu.nativesRefused().empty());
    CHECK(cpu.nativeCount() > Cpu::kUsualNatives);
    CHECK(cpu.nativeCount() <= Cpu::kMostNatives - Cpu::kMostNatives / 5);
}

// A program's folder on the host, as C:\\GAME\\ in the process.
struct ProgramFolder {
    std::filesystem::path root = std::filesystem::temp_directory_path() / "reluva-load-program";
    ProgramFolder() {
        std::filesystem::remove_all(root);
        std::filesystem::create_directories(root);
    }
    ~ProgramFolder() {
        std::error_code e;
        std::filesystem::remove_all(root, e);
    }
    void put(const std::string &name, const std::vector<uint8_t> &bytes) const {
        std::ofstream(root / name, std::ios::binary)
            .write(reinterpret_cast<const char *>(bytes.data()), std::streamsize(bytes.size()));
    }
    void serve(x86::Win32Process &process) const {
        process.mapPath = [root = root](const std::string &path, bool) -> std::optional<std::filesystem::path> {
            const std::string folder = "C:\\GAME\\";
            if (path.size() <= folder.size() || path.compare(0, folder.size(), folder) != 0)
                return std::nullopt;
            const std::filesystem::path file = root / path.substr(folder.size());
            if (!std::filesystem::exists(file))
                return std::nullopt;
            return file;
        };
    }
};

// game.exe imports Seven from FIRST.dll, a stand-in and a DLL that isn't
// there; FIRST.dll imports Eight from SECOND.dll, which asks for the
// program's place.
void testLoadProgram() {
    ProgramFolder folder;
    test::TestPe exe;
    exe.dll = false;
    exe.base = 0x400000;
    exe.imports = {{"FIRST.dll", {"Seven"}}, {"KERNEL32.dll", {"GetTickCount"}}, {"GONE.dll", {"Nothing"}}};
    folder.put("game.exe", test::writePe(exe));
    test::TestPe first;
    first.code = kCode;
    first.exports = {{"Seven", 1, kSeven, ""}};
    first.exportName = "FIRST.dll";
    first.imports = {{"SECOND.dll", {"Eight"}}};
    folder.put("FIRST.dll", test::writePe(first));
    folder.put("SECOND.dll", dll("SECOND.dll", {{"Eight", 1, kEight, ""}}, 0x400000));

    Cpu cpu{64u << 20}; // room for 0x400000 and the 12 MB kept for a program after it
    x86::Win32Process process{cpu, "host.exe", true};
    folder.serve(process);
    const Module *program = nullptr;
    const Error e = process.loadProgram("C:\\GAME\\game.exe", program);
    if (e)
        std::fprintf(stderr, "%s\n", e.message.c_str());
    CHECK(!e && program);
    if (!program)
        return;
    const std::vector<const Module *> loaded = process.modules();
    CHECK(loaded.size() == 3);
    CHECK(loaded[0]->name == "SECOND.dll" && loaded[1]->name == "FIRST.dll" && loaded[2] == program);
    CHECK(program->name == "game.exe" && program->base == 0x400000);
    CHECK(loaded[0]->base != 0x400000);
    const std::vector<PeImage::Import> &firstImports = loaded[1]->image.imports[0].functions;
    CHECK(cpu.read32(loaded[1]->base + firstImports[0].iatRva) == loaded[0]->base + 0x1000 + kEight);
    const std::vector<PeImage::Import> &programImports = program->image.imports[0].functions;
    CHECK(cpu.read32(program->base + programImports[0].iatRva) == loaded[1]->base + 0x2000 + kSeven);
    CHECK(process.missingImports() == std::vector<std::string>{"GONE.dll!Nothing"});
    uint32_t r = 0;
    CHECK(!cpu.call(cpu.read32(program->base + programImports[0].iatRva), {}, r) && r == 7);

    // LoadLibraryA with the path of a DLL loaded already, its extension
    // left off as UT2003's Core.dll leaves it, is that DLL, not a copy.
    const uint32_t name = process.memory().alloc(32);
    cpu.writeString(name, "c:\\game\\first", 32);
    CHECK(!cpu.call(process.provided("KERNEL32.dll", "LoadLibraryA"), {name}, r) && r == loaded[1]->base);
    CHECK(process.modules().size() == 3);
}

// The refusals: DLLs importing from each other in a loop, a program that
// isn't there, a process not made to load one.
void testLoadProgramRefused() {
    ProgramFolder folder;
    test::TestPe exe;
    exe.dll = false;
    exe.base = 0x400000;
    exe.imports = {{"PING.dll", {"Ping"}}};
    folder.put("game.exe", test::writePe(exe));
    test::TestPe ping;
    ping.imports = {{"PONG.dll", {"Pong"}}};
    folder.put("PING.dll", test::writePe(ping));
    test::TestPe pong;
    pong.base = 0x20000000;
    pong.imports = {{"ping.DLL", {"Ping"}}};
    folder.put("PONG.dll", test::writePe(pong));
    {
        Cpu cpu{64u << 20};
        x86::Win32Process process{cpu, "host.exe", true};
        folder.serve(process);
        const Module *program = nullptr;
        const Error e = process.loadProgram("C:\\GAME\\game.exe", program);
        CHECK(e && !program);
        CHECK(e.message.find("loop") != std::string::npos);
        CHECK(!process.loadProgram("C:\\GAME\\none.exe", program).message.empty() && !program);
    }
    Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    folder.serve(process);
    const Module *program = nullptr;
    CHECK(process.loadProgram("C:\\GAME\\game.exe", program) && !program);
    CHECK(process.modules().empty());
}

const test::Suite kSuite("common.unit.windows_exports",
                         {
                             {"default", [](const std::filesystem::path &) { testDefault(); }},
                             {"when imported", [](const std::filesystem::path &) { testWhenImported(); }},
                             {"ordinals", [](const std::filesystem::path &) { testOrdinals(); }},
                             {"forwarders", [](const std::filesystem::path &) { testForwarders(); }},
                             {"loaders", [](const std::filesystem::path &) { testLoaders(); }},
                             {"budget", [](const std::filesystem::path &) { testBudget(); }},
                             {"every library", [](const std::filesystem::path &) { testEveryLibrary(); }},
                             {"load program", [](const std::filesystem::path &) { testLoadProgram(); }},
                             {"load program refused", [](const std::filesystem::path &) { testLoadProgramRefused(); }},
                         });

} // namespace
