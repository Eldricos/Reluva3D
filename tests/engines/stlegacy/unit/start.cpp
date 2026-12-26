// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy's unit tests: the probe of the program's start
// (reluva-tool stlegacy start), on a Legacy.exe and a NetworkManager.dll
// made up here, in machine code assembled by hand.

#include "engines/stlegacy/host/game_process.h"
#include "engines/stlegacy/host/start_probe.h"

#include "common/pe.h"
#include "common/stream.h"

#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

using namespace reluva;
using namespace reluva::stlegacy;

namespace {

using Imports = std::vector<std::pair<std::string, std::vector<test::PeImport>>>;

constexpr uint32_t kProgramBase = 0x400000;
constexpr uint32_t kNetworkBase = 0x10000000;
constexpr uint32_t kData = 0x800; // where a section's data starts, after its code
// std::string's constructor from a C string, as MSVCP71.dll exports it.
const std::string kFromText = "??0?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@QAE@PBD@Z";
// A function nothing stands in for: the Miles Sound System's, which the
// game's binkw32.dll would load.
const std::string kUnboundDll = "mss32.dll";
const std::string kUnbound = "_AIL_startup@0";

// The few instructions these programs need, and their data.
class Asm {
public:
    explicit Asm(uint32_t base) : _base(base) {}
    // The address of the next instruction.
    uint32_t here() const { return _base + 0x1000 + uint32_t(_code.size()); }
    void push(uint32_t v) {
        _code.push_back(0x68);
        word(v);
    }
    void pushAt(uint32_t address) { // push dword [address]
        bytes({0xff, 0x35});
        word(address);
    }
    void pushEax() { _code.push_back(0x50); }
    void call(uint32_t iat) { // call [iat]
        bytes({0xff, 0x15});
        word(iat);
    }
    void movEax(uint32_t v) {
        _code.push_back(0xb8);
        word(v);
    }
    void movEcx(uint32_t v) {
        _code.push_back(0xb9);
        word(v);
    }
    void movEaxEcx() { bytes({0x89, 0xc8}); }
    void dropArgs(uint8_t bytes) { this->bytes({0x83, 0xc4, bytes}); } // add esp, n
    void ret(uint16_t pop = 0) {
        if (pop)
            bytes({0xc2, uint8_t(pop), uint8_t(pop >> 8)});
        else
            _code.push_back(0xc3);
    }
    void spin() { bytes({0xeb, 0xfe}); } // jmp $
    void testEax() { bytes({0x85, 0xc0}); }
    void jumpIfZero(uint8_t ahead) { bytes({0x74, ahead}); }
    // Data: text with its NUL, and zeroed room.
    uint32_t text(const std::string &s) {
        const uint32_t at = dataAddress();
        _data.insert(_data.end(), s.begin(), s.end());
        _data.push_back(0);
        return at;
    }
    uint32_t room(size_t n) {
        const uint32_t at = dataAddress();
        _data.resize(_data.size() + n);
        return at;
    }
    std::vector<uint8_t> image() const {
        std::vector<uint8_t> out = _code;
        out.resize(kData);
        out.insert(out.end(), _data.begin(), _data.end());
        return out;
    }

private:
    uint32_t _base;
    std::vector<uint8_t> _code;
    std::vector<uint8_t> _data;
    uint32_t dataAddress() const { return _base + 0x1000 + kData + uint32_t(_data.size()); }
    void bytes(std::initializer_list<uint8_t> b) { _code.insert(_code.end(), b); }
    void word(uint32_t v) {
        for (int i = 0; i < 4; ++i)
            _code.push_back(uint8_t(v >> (8 * i)));
    }
};

// Where an import's address is (its slot in the import table), by name.
using Slots = std::function<uint32_t(const std::string &function)>;

// A DLL or program: its code as `write` assembles it at its entry,
// given where its imports' slots are. Built twice, the first time to
// find them, which the code's length doesn't move.
std::vector<uint8_t> assemble(uint32_t base, bool dll, const Imports &imports,
                              const std::function<void(Asm &, const Slots &)> &write,
                              const std::vector<std::pair<std::string, uint32_t>> &exports = {}) {
    test::TestPe pe;
    pe.base = base;
    pe.dll = dll;
    pe.entry = 0x1000;
    pe.imports = imports;
    pe.exports = exports;
    auto build = [&](const Slots &slots) {
        Asm a(base);
        write(a, slots);
        pe.code = a.image();
        return test::buildPe(pe);
    };
    PeImage image;
    parsePe(build([](const std::string &) { return 0u; }), image);
    std::map<std::string, uint32_t> slots;
    for (const PeImage::ImportedDll &d : image.imports)
        for (const PeImage::Import &f : d.functions)
            slots[f.name] = base + f.iatRva;
    return build([&slots](const std::string &f) { return slots.at(f); });
}

void put(const std::filesystem::path &file, const std::vector<uint8_t> &bytes) {
    std::filesystem::create_directories(file.parent_path());
    CHECK(writeFile(file, bytes));
}

// A NetworkManager.dll exporting one function (returning 0), whose
// start-up is `write`'s; by default, one that says yes.
void writeNetwork(const std::filesystem::path &dir, const Imports &imports = {},
                  const std::function<void(Asm &, const Slots &)> &write = {}) {
    put(dir / "NetworkManager.dll", assemble(kNetworkBase, true, imports,
                                             [&](Asm &a, const Slots &slots) {
                                                 if (write) {
                                                     write(a, slots);
                                                 } else {
                                                     a.movEax(1);
                                                     a.ret(12);
                                                 }
                                                 while (a.here() < kNetworkBase + 0x1000 + 0x100)
                                                     a.ret(); // the export, at 0x1100
                                                 a.movEax(0);
                                                 a.ret();
                                             },
                                             {{"MadeUp", 0x1100}}));
}

// A Legacy.exe importing NetworkManager.dll's function and those given,
// its entry `write`'s.
void writeProgram(const std::filesystem::path &dir, Imports imports,
                  const std::function<void(Asm &, const Slots &)> &write) {
    imports.insert(imports.begin(), {"NetworkManager.dll", {{"MadeUp"}}});
    put(dir / "Legacy.exe", assemble(kProgramBase, false, imports, write));
}

std::vector<std::string> folderFiles(const std::filesystem::path &dir) {
    std::vector<std::string> names;
    std::error_code ec;
    for (const auto &entry : std::filesystem::recursive_directory_iterator(dir, ec))
        names.push_back(entry.path().lexically_relative(dir).generic_string());
    std::stable_sort(names.begin(), names.end());
    return names;
}

bool has(const std::vector<std::string> &lines, const std::string &part) {
    return std::any_of(lines.begin(), lines.end(),
                       [&](const std::string &line) { return line.find(part) != std::string::npos; });
}

bool hasLine(const std::vector<std::string> &lines, const std::string &line) {
    return std::find(lines.begin(), lines.end(), line) != lines.end();
}

StartOptions optionsFor(const std::filesystem::path &tmp) {
    StartOptions options;
    options.saveDir = tmp / "save";
    return options;
}

// NetworkManager.dll's start-up calling what nothing stands in for: where,
// from where, and after how many instructions, Reluva's MSVCP71's
// start-up run before it.
void testStopInStartUp(const std::filesystem::path &tmp) {
    // The instructions before the DLL's start-up's first: its call is one.
    writeNetwork(tmp / "first", {{kUnboundDll, {{kUnbound}}}},
                 [&](Asm &a, const Slots &slots) { a.call(slots(kUnbound)); });
    writeProgram(tmp / "first", {}, [](Asm &a, const Slots &) { a.ret(); });
    const uint64_t before = probeStart(tmp / "first", optionsFor(tmp)).instructions - 1;

    const std::filesystem::path game = tmp / "game";
    uint32_t after = 0;
    writeNetwork(game, {{kUnboundDll, {{kUnbound}}}}, [&](Asm &a, const Slots &slots) {
        a.push(0);
        a.push(a.text("intro.bik"));
        a.call(slots(kUnbound));
        after = a.here();
        a.movEax(1);
        a.ret(12);
    });
    writeProgram(game, {}, [](Asm &a, const Slots &) { a.ret(); });
    const StartReport report = probeStart(game, optionsFor(tmp));
    CHECK(report.end == StartReport::End::kUnbound && report.reached());
    CHECK(report.release == "an unknown release");
    CHECK(report.stage == "NetworkManager.dll's start-up");
    CHECK(report.function == kUnboundDll + "!" + kUnbound && report.by.empty());
    CHECK(after == 0x10001010 && report.caller == after);
    CHECK(report.callerAt == "NetworkManager.dll+0x1010 (0x10001010)");
    CHECK(report.thread == 0x104 && before > 0 && report.instructions == before + 3);
    CHECK(report.modules.size() == 3);
    if (report.modules.size() == 3) {
        CHECK(report.modules[0].name == "MSVCP71.dll" && report.modules[0].reluvas && report.modules[0].file.empty());
        CHECK(report.modules[1].name == "NetworkManager.dll" && report.modules[1].base == kNetworkBase &&
              report.modules[1].file == "NetworkManager.dll" && !report.modules[1].reluvas);
        CHECK(report.modules[2].name == "Legacy.exe" && report.modules[2].base == kProgramBase &&
              report.modules[2].file == "Legacy.exe");
    }
    CHECK(report.standIns == 0 && report.calls.empty() && report.threadStates.empty() && report.imports.empty());
    const std::string text = describe(report);
    CHECK(text.find("Star Trek: Legacy, an unknown release\nmodules:\n  MSVCP71.dll at ") == 0);
    CHECK(text.find(" bytes: Reluva's own\n  NetworkManager.dll at 0x10000000, ") != std::string::npos);
    CHECK(text.find("\nstopped in NetworkManager.dll's start-up, after " + std::to_string(before + 3) +
                    " instructions, at a call nothing stands in for: " + kUnboundDll + "!" + kUnbound +
                    " from NetworkManager.dll+0x1010 (0x10001010), on thread 260\n") != std::string::npos);
    CHECK(text.find("\nstand-ins called: 0\n") != std::string::npos);
    CHECK(text.find("\nfiles opened: none\n") != std::string::npos);
    CHECK(text.find("\noutput: none\ngraphics: no device made\nthreads at that call: the main thread only\n") !=
          std::string::npos);
}

// The program's own start: the registry's language, My Documents, a file
// written and one not there, a library, a variable and a line for a
// debugger, then what nothing stands in for. What it writes is in the
// save folder, not the game's.
void testProgram(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeNetwork(game);
    uint32_t stop = 0;
    const Imports imports = {
        {"ADVAPI32.dll", {{"RegOpenKeyExA"}, {"RegQueryValueExA"}}},
        {"SHELL32.dll", {{"SHGetFolderPathA"}}},
        {"KERNEL32.dll",
         {{"CreateFileA"},
          {"CloseHandle"},
          {"GetFileAttributesA"},
          {"GetModuleHandleA"},
          {"SetEnvironmentVariableA"},
          {"OutputDebugStringA"}}},
        {"USER32.dll", {{"FindWindowA"}}},
        {kUnboundDll, {{kUnbound}}},
    };
    writeProgram(game, imports, [&](Asm &a, const Slots &slots) {
        const uint32_t key = a.room(4);
        const uint32_t value = a.room(16);
        const uint32_t size = a.room(4);
        const uint32_t path = a.room(260);
        a.push(key);
        a.push(1); // KEY_QUERY_VALUE
        a.push(0);
        a.push(a.text("Software\\Bethesda Softworks\\Legacy\\Settings"));
        a.push(0x80000002u); // HKEY_LOCAL_MACHINE
        a.call(slots("RegOpenKeyExA"));
        a.push(size);
        a.push(value);
        a.push(0);
        a.push(0);
        a.push(a.text("ProductLanguage"));
        a.pushAt(key);
        a.call(slots("RegQueryValueExA"));
        a.push(path);
        a.push(0);
        a.push(0);
        a.push(5); // CSIDL_PERSONAL
        a.push(0);
        a.call(slots("SHGetFolderPathA"));
        for (const auto &[name, write] :
             {std::pair<const char *, bool>{"C:\\x.txt", true}, {"C:\\Legacy.map", false}}) {
            a.push(0);
            a.push(0);
            a.push(write ? 2 : 3); // CREATE_ALWAYS, OPEN_EXISTING
            a.push(0);
            a.push(0);
            a.push(write ? 0x40000000u : 0x80000000u); // GENERIC_WRITE, GENERIC_READ
            a.push(a.text(name));
            a.call(slots("CreateFileA"));
            if (write) {
                a.pushEax();
                a.call(slots("CloseHandle"));
            }
        }
        a.push(a.text("hardcore"));
        a.call(slots("GetFileAttributesA"));
        a.push(0);
        a.push(a.text("LegacySplash"));
        a.call(slots("FindWindowA"));
        a.push(a.text("kernel32.dll"));
        a.call(slots("GetModuleHandleA"));
        a.push(a.text("C:\\AI"));
        a.push(a.text("PATH"));
        a.call(slots("SetEnvironmentVariableA"));
        a.push(a.text("NDEBUG defined.\n"));
        a.call(slots("OutputDebugStringA"));
        a.push(0);
        a.push(a.text("intro.bik"));
        a.call(slots(kUnbound));
        stop = a.here();
        a.ret();
    });
    const StartReport report = probeStart(game, optionsFor(tmp));
    CHECK(report.end == StartReport::End::kUnbound && report.stage == "Legacy.exe");
    CHECK(report.caller == stop && report.thread == 0x104 && report.callerAt.find("Legacy.exe+0x") == 0);
    CHECK(report.registry ==
          std::vector<std::string>({"read HKEY_LOCAL_MACHINE\\Software\\Bethesda Softworks\\Legacy\\Settings "
                                    "ProductLanguage"}));
    CHECK(report.files == std::vector<std::string>({"C:\\x.txt", "C:\\Legacy.map (not found)"}));
    CHECK(has(report.lookedFor, "SHGetFolderPathA(CSIDL 0x5) from Legacy.exe+0x"));
    CHECK(has(report.lookedFor, "GetFileAttributesA(\"hardcore\") from Legacy.exe+0x"));
    CHECK(has(report.windows, "FindWindowA(\"LegacySplash\", null) from Legacy.exe+0x"));
    CHECK(report.libraries.size() == 1 &&
          has(report.libraries, "GetModuleHandleA(\"kernel32.dll\") from Legacy.exe+0x"));
    CHECK(report.variables.size() == 1 &&
          has(report.variables, "SetEnvironmentVariableA(\"PATH\", \"C:\\AI\") from Legacy.exe+0x"));
    CHECK(report.output == std::vector<std::string>({"NDEBUG defined."}));
    CHECK(report.standIns == 11 && report.calls.size() == 10 && report.calls[0] == "ADVAPI32.dll!RegQueryValueExA");
    CHECK(report.threadStates.size() == 1 && has(report.threadStates, "thread 260 main: priority 0, running, "));
    CHECK(folderFiles(game) == std::vector<std::string>({"Legacy.exe", "NetworkManager.dll"}));
    CHECK(std::filesystem::is_regular_file(tmp / "save/x.txt"));
    CHECK(std::filesystem::is_directory(tmp / "save/My Documents"));
}

// A thread the program starts calling what nothing stands in for, while
// the program's waits for it.
void testThread(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeNetwork(game);
    uint32_t start = 0;
    const Imports imports = {
        {"KERNEL32.dll", {{"CreateThread"}, {"WaitForSingleObject"}}},
        {kUnboundDll, {{kUnbound}}},
    };
    writeProgram(game, imports, [&](Asm &a, const Slots &slots) {
        const uint32_t entry = a.here();
        a.push(0);
        a.push(0);
        a.push(0);
        a.push(entry + 0x40); // the thread's start, below
        a.push(0);
        a.push(0);
        a.call(slots("CreateThread"));
        a.push(0xffffffffu); // INFINITE
        a.pushEax();
        a.call(slots("WaitForSingleObject"));
        a.ret();
        while (a.here() < entry + 0x40)
            a.ret();
        start = a.here();
        a.push(0);
        a.push(a.text("intro.bik"));
        a.call(slots(kUnbound));
        a.ret(4);
    });
    const StartReport report = probeStart(game, optionsFor(tmp));
    CHECK(start == kProgramBase + 0x1040);
    CHECK(report.end == StartReport::End::kUnbound && report.stage == "Legacy.exe");
    CHECK(report.thread != 0x104 && report.caller == start + 16);
    CHECK(report.threads.size() == 1 && has(report.threads, "CreateThread(start Legacy.exe+0x1040 (0x00401040)) from"));
    CHECK(report.threadStates.size() == 2 && has(report.threadStates, "thread 260 main: priority 0, waiting, "));
}

// No network: WSAStartup says there's none, as the stop's function shows.
void testNoNetwork(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeNetwork(game);
    const Imports imports = {
        {"WS2_32.dll", {{"WSAStartup"}}},
        {"Check.dll", {{"Network"}, {"NoNetwork"}}},
    };
    writeProgram(game, imports, [](Asm &a, const Slots &slots) {
        a.push(a.room(400));
        a.push(0x202); // version 2.2
        a.call(slots("WSAStartup"));
        a.testEax();
        a.jumpIfZero(6);
        a.call(slots("NoNetwork"));
        a.call(slots("Network"));
    });
    const StartReport report = probeStart(game, optionsFor(tmp));
    CHECK(report.end == StartReport::End::kUnbound && report.function == "Check.dll!NoNetwork");
    CHECK(report.calls == std::vector<std::string>({"WS2_32.dll!WSAStartup"}));
}

// The limit on instructions, in a DLL's start-up and in the program's,
// past Reluva's MSVCP71's start-up.
void testLimit(const std::filesystem::path &tmp) {
    writeNetwork(tmp / "spins", {}, [](Asm &a, const Slots &) { a.spin(); });
    writeProgram(tmp / "spins", {}, [](Asm &a, const Slots &) { a.ret(); });
    StartOptions options = optionsFor(tmp);
    options.instructionLimit = 50000;
    StartReport report = probeStart(tmp / "spins", options);
    CHECK(report.end == StartReport::End::kLimit && report.reached());
    // The instructions run: the processor's count has the one it stopped at too.
    CHECK(report.stage == "NetworkManager.dll's start-up" && report.instructions == options.instructionLimit);
    CHECK(describe(report).find("\nstopped in NetworkManager.dll's start-up, after 50000 instructions, at the limit "
                                "on instructions\n") != std::string::npos);

    writeNetwork(tmp / "game");
    writeProgram(tmp / "game", {}, [](Asm &a, const Slots &) { a.spin(); });
    options.instructionLimit = 100000;
    report = probeStart(tmp / "game", options);
    CHECK(report.end == StartReport::End::kLimit && report.stage == "Legacy.exe" && report.instructions == 100000);
    options.instructionLimit = 0;
    options.seconds = 0.2;
    report = probeStart(tmp / "game", options);
    CHECK(report.end == StartReport::End::kTime && report.stage == "Legacy.exe" && report.instructions > 100000);
}

// The game's own DLLs, loaded first: msvcr71.dll and msvcp71.dll in place
// of Reluva's; the program ending the process itself; each module's
// imports by what binds them.
void testOwnDlls(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    put(game / "msvcr71.dll", assemble(0x20000000, true, {},
                                       [](Asm &a, const Slots &) {
                                           a.movEax(1);
                                           a.ret(12);
                                           a.movEax(0x1234); // malloc, at 0x1008
                                           a.ret();
                                       },
                                       {{"malloc", 0x1008}}));
    put(game / "msvcp71.dll", assemble(0x21000000, true, {},
                                       [](Asm &a, const Slots &) {
                                           a.movEax(1);
                                           a.ret(12);
                                           a.movEaxEcx(); // std::string's constructor, at 0x1008: returns this
                                           a.ret(4);
                                       },
                                       {{kFromText, 0x1008}}));
    writeNetwork(game, {{"MSVCR71.dll", {{"malloc"}}}, {"MSVCP71.dll", {{kFromText}}}}, [](Asm &a, const Slots &slots) {
        a.push(16);
        a.call(slots("malloc"));
        a.dropArgs(4);
        a.movEcx(a.room(0x1c)); // a std::string's size
        a.push(a.text("\\"));
        a.call(slots(kFromText));
        a.movEax(1);
        a.ret(12);
    });
    writeProgram(game, {{"KERNEL32.dll", {{"ExitProcess"}}}}, [](Asm &a, const Slots &slots) {
        a.push(7);
        a.call(slots("ExitProcess"));
    });
    StartOptions options = optionsFor(tmp);
    options.ownDlls = {"msvcr71.dll", "msvcp71.dll"};
    options.imports = true;
    StartReport report = probeStart(game, options);
    CHECK(report.end == StartReport::End::kExited && report.exitCode == 7 && report.reached());
    CHECK(report.modules.size() == 4);
    if (report.modules.size() == 4)
        CHECK(report.modules[0].file == "msvcr71.dll" && report.modules[1].file == "msvcp71.dll" &&
              report.modules[1].base == 0x21000000);
    // Given the other way round, each is still loaded after those it imports from.
    put(game / "msvcp71.dll", assemble(0x21000000, true, {{"MSVCR71.dll", {{"malloc"}}}},
                                       [](Asm &a, const Slots &) {
                                           a.movEax(1);
                                           a.ret(12);
                                           a.movEaxEcx();
                                           a.ret(4);
                                       },
                                       {{kFromText, 0x1008}}));
    options.ownDlls = {"msvcp71.dll", "msvcr71.dll"};
    report = probeStart(game, options);
    CHECK(report.end == StartReport::End::kExited && report.modules.size() == 4);
    if (report.modules.size() == 4)
        CHECK(report.modules[0].file == "msvcr71.dll" && report.modules[1].file == "msvcp71.dll");
    CHECK(!has(report.imports, "1 not stood in for"));
    options.ownDlls = {"msvcr71.dll", "msvcp71.dll"};
    CHECK(has(report.imports, "MSVCR71.dll: 1 imported, 0 not stood in for; the game's msvcr71.dll is loaded"));
    CHECK(has(report.imports, "MSVCP71.dll: 1 imported, 0 not stood in for; the game's msvcp71.dll is loaded"));
    CHECK(has(report.imports,
              "NetworkManager.dll: 1 imported, 0 not stood in for; the game's NetworkManager.dll is loaded"));
    CHECK(hasLine(report.imports, "  KERNEL32.dll: 1 imported, 0 not stood in for"));
    CHECK(describe(report).find("\nLegacy.exe ended the process after ") != std::string::npos);

    // The game's msvcr71.dll alone: Reluva's MSVCP71 is loaded after it,
    // and binds to it, so what this one lacks stops the string's
    // constructor.
    options.ownDlls = {"msvcr71.dll"};
    report = probeStart(game, options);
    CHECK(report.end == StartReport::End::kUnbound && report.function == "MSVCR71.dll!strlen" &&
          report.callerAt.find("MSVCP71.dll+0x") == 0 && report.modules.size() == 4);
    if (report.modules.size() == 4)
        CHECK(report.modules[0].file == "msvcr71.dll" && report.modules[1].reluvas);

    // Without them, Reluva's MSVCR71 and MSVCP71; each call told as it's
    // made.
    options.ownDlls.clear();
    std::vector<std::string> log;
    options.log = [&log](const std::string &line) { log.push_back(line); };
    report = probeStart(game, options);
    CHECK(has(log, "MSVCR71.dll!malloc from NetworkManager.dll+0x100b (0x1000100b)"));
    CHECK(report.end == StartReport::End::kExited && report.exitCode == 7 && report.modules.size() == 3);
    if (report.modules.size() == 3)
        CHECK(report.modules[0].name == "MSVCP71.dll" && report.modules[0].reluvas);
    CHECK(hasLine(report.imports, "  MSVCR71.dll: 1 imported, 0 not stood in for"));
    CHECK(hasLine(report.imports, "  MSVCP71.dll: 1 imported, 0 not stood in for; Reluva's own is loaded"));
}

// What can't be set up: no program, no save folder or one in the game's
// folder, a DLL Reluva stands in for or one always loaded given as the
// game's own.
// The program ending itself through the C runtime's exit, on Reluva's
// MSVCR71, which ends the run as an error: the program's end, not a fault.
void testExit(const std::filesystem::path &tmp) {
    writeNetwork(tmp / "exits", {}, [](Asm &a, const Slots &) {
        a.movEax(1);
        a.ret(12);
    });
    writeProgram(tmp / "exits", {{"MSVCR71.dll", {{"exit"}}}}, [](Asm &a, const Slots &slots) {
        a.push(3);
        a.call(slots("exit"));
    });
    const StartReport report = probeStart(tmp / "exits", optionsFor(tmp));
    CHECK(report.end == StartReport::End::kExited && report.exitCode == 3 && report.reached());
    CHECK(describe(report).find("\nLegacy.exe ended the process after ") != std::string::npos);
}

void testSetUp(const std::filesystem::path &tmp) {
    const std::filesystem::path game = tmp / "game";
    writeNetwork(game);
    StartOptions options = optionsFor(tmp);
    StartReport report = probeStart(game, options);
    CHECK(report.end == StartReport::End::kSetUp && !report.reached() && report.message.find("No Legacy.exe") == 0);
    CHECK(report.modules.size() == 2);
    CHECK(describe(report).find("\nnot started: No Legacy.exe in ") != std::string::npos);
    writeProgram(game, {}, [](Asm &a, const Slots &) {
        a.movEax(3);
        a.ret();
    });
    const std::pair<std::filesystem::path, const char *> saves[] = {
        {std::filesystem::path(), "No save folder"},
        {game, "The save folder is in the game's folder"},
        {game / "saves", "The save folder is in the game's folder"},
        {game / "saves" / ".." / ".." / "game", "The save folder is in the game's folder"},
    };
    for (const auto &[save, message] : saves) {
        options.saveDir = save;
        report = probeStart(game, options);
        CHECK(report.end == StartReport::End::kSetUp && report.modules.empty() && report.message.find(message) == 0);
    }
    CHECK(GameProcess::within(game, game / "x" / "..") && !GameProcess::within(game, tmp / "save") &&
          !GameProcess::within(game / "x", game));
    options.saveDir = tmp / "save";
    const std::pair<const char *, const char *> owns[] = {
        {"dsound.dll", "Reluva stands in for dsound.dll"},
        {"binkw32.dll", "Reluva stands in for binkw32.dll"},
        {"d3dx9_27.dll", "Reluva stands in for d3dx9_27.dll"},
        {"Legacy.exe", "Legacy.exe is always loaded"},
        {"networkmanager.dll", "networkmanager.dll is always loaded"},
    };
    for (const auto &[own, message] : owns) {
        options.ownDlls = {own};
        report = probeStart(game, options);
        CHECK(report.end == StartReport::End::kSetUp && report.message.find(message) == 0);
    }
    options.ownDlls = {kUnboundDll};
    report = probeStart(game, options);
    CHECK(report.end == StartReport::End::kSetUp && report.message.find("No " + kUnboundDll) == 0);
    CHECK(folderFiles(game) == std::vector<std::string>({"Legacy.exe", "NetworkManager.dll"}));

    // GameProcess on its own, as the game will be started: it ends at once.
    GameProcess process(game, tmp / "save", {});
    uint32_t exitCode = 1;
    CHECK(!process.load() && process.dlls().size() == 2 && process.program());
    CHECK(!process.start(exitCode) && exitCode == 3);
}

// The clock goes over from the instructions' count to the host's, carrying
// on from where it was.
void testClockFromNow(const std::filesystem::path &tmp) {
    GameProcess game(tmp / "game", tmp / "save", {});
    x86::Win32Process &process = game.process();
    CHECK(process.milliseconds() == 0);
    for (int i = 0; i < 5; ++i)
        process.idleTick();
    CHECK(process.milliseconds() == 5);
    game.hostClockFromNow();
    const uint32_t from = process.milliseconds();
    CHECK(from >= 5 && from < 1000);
    // Waiting moves it by the host's time, not a millisecond a tick.
    const auto began = std::chrono::steady_clock::now();
    process.idleTick();
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
    const auto waited =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - began).count();
    const uint32_t to = process.milliseconds();
    CHECK(to >= from + 30 && to <= from + uint32_t(waited) + 1);
}

// A frame's draws as describeDraws gives them, in the interface's 1600 by
// 1200 from a viewport of a 1024 by 768 back buffer.
void testDescribeDraws(const std::filesystem::path &) {
    x86::Direct3d9::Frame frame;
    const auto words = [](std::initializer_list<uint32_t> list) {
        std::vector<uint8_t> out;
        for (const uint32_t w : list)
            for (int i = 0; i < 4; ++i)
                out.push_back(uint8_t(w >> (8 * i)));
        return out;
    };
    const auto bits = [](float f) {
        uint32_t w = 0;
        std::memcpy(&w, &f, 4);
        return w;
    };
    frame.calls.push_back({"SetViewport", {0}, words({512, 0, 512, 384, 0, bits(1)}), ""});
    frame.calls.push_back({"ID3DXEffect::BeginPass", {0}, {}, "effect 26: RenderDiffuseTex.DiffuseTex"});
    // A quad over the viewport's left half, colour 0x80ff0000; 28 bytes a vertex.
    std::vector<uint8_t> quad;
    for (const auto &[x, y] : {std::pair{-1.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, -1.0f}, {-1.0f, -1.0f}}) {
        const std::vector<uint8_t> v = words({bits(x), bits(y), 0, bits(1), 0x80ff0000u, 0, 0});
        quad.insert(quad.end(), v.begin(), v.end());
    }
    frame.calls.push_back({"DrawPrimitiveUP", {6, 2, 0x1000, 28}, quad, ""});
    frame.calls.push_back({"DrawIndexedPrimitive", {4, 0, 0, 40, 0, 20}, {}, ""});
    CHECK(describeDraws(frame, 1024, 768) ==
          "0 DrawPrimitiveUP, 2 primitives: 800,0 to 1200,600, colour 80ff0000; effect 26: "
          "RenderDiffuseTex.DiffuseTex\n"
          "1 DrawIndexedPrimitive, 20 primitives; effect 26: RenderDiffuseTex.DiffuseTex\n");
}

} // namespace

static const reluva::test::Suite kSuite("stlegacy.unit.start", {
                                                                   {"stopped in a start-up", testStopInStartUp},
                                                                   {"the program's start", testProgram},
                                                                   {"a thread", testThread},
                                                                   {"no network", testNoNetwork},
                                                                   {"limits", testLimit},
                                                                   {"the game's own DLLs", testOwnDlls},
                                                                   {"exit", testExit},
                                                                   {"set-up", testSetUp},
                                                                   {"the clock from now", testClockFromNow},
                                                                   {"draws described", testDescribeDraws},
                                                               });
