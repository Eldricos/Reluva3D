// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The calls Win32Process::provideXpCalls adds to the Windows a program
// sees in the x86 emulator: the UTF-16 forms, the version, files and INI
// files, the registry, windows, the display and the keyboard, paths,
// overlapped I/O and asynchronous procedure calls, waitable timers, timer
// queues, completion ports, fibers, activation contexts, COM servers,
// TrueType text, programs started, and raw input.
//
//   reluva-tests common.unit.windows_xp

#include "common/text.h"
#include "emulation/x86/com.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/manifest.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"
#include "tests/support/pe_writer.h"
#include "tests/support/test.h"

#include <cstdint>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <set>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;

namespace {

constexpr const char *kKernel = "KERNEL32.dll";
constexpr const char *kUser = "USER32.dll";
constexpr const char *kPaths = "SHLWAPI.dll";
constexpr uint32_t kNone = 0xffffffffu;

// A process with a way to call its stand-ins and put strings in its memory.
// One given an address only when imported is called through a DLL that
// imports it, as a program would.
struct Harness {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    int importers = 0;
    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        if (!process.provides(dll, name) && process.importable(dll, name)) {
            test::TestPe pe;
            pe.imports = {{dll, {name}}};
            const x86::Win32Process::Module *importer = nullptr;
            CHECK(!process.load("IMPORTS" + std::to_string(importers++) + ".dll", test::writePe(pe), importer));
        }
        CHECK(process.provides(dll, name));
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    uint32_t block(uint32_t size) {
        const uint32_t a = process.memory().alloc(size);
        for (uint32_t i = 0; i < size; ++i)
            cpu.write8(a + i, 0);
        return a;
    }
    uint32_t text(const std::string &s) {
        const uint32_t a = block(uint32_t(s.size() + 1));
        cpu.writeString(a, s, uint32_t(s.size() + 1));
        return a;
    }
    uint32_t wide(const std::string &s) {
        const uint32_t a = block(uint32_t(2 * s.size() + 2));
        x86::writeWide(cpu, a, s, uint32_t(s.size() + 1));
        return a;
    }
    std::string wideAt(uint32_t address) const { return x86::wideString(cpu, address); }
    uint64_t read64(uint32_t address) const { return uint64_t(cpu.read32(address + 4)) << 32 | cpu.read32(address); }
};

// What was there stays as it was: the calls are added only when asked for,
// and none in the place of another.
void testAdding() {
    Harness h;
    CHECK(!h.process.provides(kKernel, "CreateFileW") && !h.process.provides(kUser, "MonitorFromPoint"));
    h.process.provideStdcall(kKernel, "IsDebuggerPresent", 0, [](x86::Cpu &) { return 7u; });
    const uint32_t before = h.process.provided(kKernel, "CreateFileA");
    h.process.provideXpCalls();
    CHECK(h.process.provided(kKernel, "CreateFileA") == before);
    CHECK(h.call(kKernel, "IsDebuggerPresent", {}) == 7);
    // Windows XP hasn't fibers' local storage, which a C runtime asks for by name.
    CHECK(!h.process.provides(kKernel, "FlsAlloc"));
}

void testProcess() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.provideXpCalls();
    h.process.setCommandLine("game.exe -windowed");
    CHECK(h.wideAt(h.call(kKernel, "GetCommandLineW", {})) == "game.exe -windowed");

    const uint32_t version = h.block(284);
    cpu.write32(version, 284);
    CHECK(h.call(kKernel, "GetVersionExW", {version}) == 1 && cpu.read32(version + 4) == 5 &&
          cpu.read32(version + 8) == 1 && cpu.read32(version + 12) == 2600 && cpu.read8(version + 282) == 1);
    // Windows 5.0 or later, and not 5.2: the major versions being equal, the minor ones decide.
    const uint32_t wanted = h.block(156);
    cpu.write32(wanted + 4, 5);
    uint32_t mask = h.call(kKernel, "VerSetConditionMask", {0, 0, 2, 3});
    uint32_t high = cpu.reg[x86::Cpu::EDX];
    mask = h.call(kKernel, "VerSetConditionMask", {mask, high, 1, 3});
    high = cpu.reg[x86::Cpu::EDX];
    CHECK(h.call(kKernel, "VerifyVersionInfoA", {wanted, 3, mask, high}) == 1);
    cpu.write32(wanted + 8, 2);
    CHECK(h.call(kKernel, "VerifyVersionInfoA", {wanted, 3, mask, high}) == 0);
    CHECK(h.call(kKernel, "GetLastError", {}) == 1150);
    // 4.9 is earlier, though its minor version is higher.
    cpu.write32(wanted + 4, 4);
    cpu.write32(wanted + 8, 9);
    CHECK(h.call(kKernel, "VerifyVersionInfoA", {wanted, 3, mask, high}) == 1);

    // The working set Windows gives a process by default, 50 and 345 pages.
    const uint32_t sizes = h.block(8);
    CHECK(h.call(kKernel, "GetProcessWorkingSetSize", {kNone, sizes, sizes + 4}) == 1);
    CHECK(cpu.read32(sizes) == 50 * 4096 && cpu.read32(sizes + 4) == 345 * 4096);
    CHECK(h.call(kKernel, "GetProcessWorkingSetSize", {0x1234, sizes, sizes + 4}) == 0);
    CHECK(h.call(kKernel, "SetProcessWorkingSetSize", {kNone, 1u << 20, 8u << 20}) == 1);

    // The atoms' UTF-16 forms share the table, ignoring case.
    const uint32_t atom = h.call(kKernel, "GlobalAddAtomW", {h.wide("UnrealAtom")});
    CHECK(atom >= 0xc000 && h.call(kKernel, "GlobalFindAtomA", {h.text("unrealatom")}) == atom);
    CHECK(h.call(kKernel, "GlobalFindAtomW", {h.wide("UNREALATOM")}) == atom);
    CHECK(h.call(kKernel, "GlobalAddAtomW", {h.wide("#123")}) == 123);

    const uint32_t memory = h.block(64);
    CHECK(h.call(kKernel, "GlobalMemoryStatusEx", {memory}) == 0);
    cpu.write32(memory, 64);
    CHECK(h.call(kKernel, "GlobalMemoryStatusEx", {memory}) == 1 && h.read64(memory + 8) == 256u << 20);

    const uint32_t word = h.block(8);
    cpu.write32(word, 5);
    CHECK(h.call(kKernel, "InterlockedCompareExchange", {word, 9, 4}) == 5 && cpu.read32(word) == 5);
    CHECK(h.call(kKernel, "InterlockedCompareExchange", {word, 9, 5}) == 5 && cpu.read32(word) == 9);
    CHECK(h.call(kKernel, "InterlockedExchangeAdd", {word, 3}) == 9 && cpu.read32(word) == 12);

    // A list, last in first out.
    const uint32_t list = h.block(8);
    const uint32_t first = h.block(8);
    const uint32_t second = h.block(8);
    h.call(kKernel, "InitializeSListHead", {list});
    CHECK(h.call(kKernel, "InterlockedPushEntrySList", {list, first}) == 0);
    CHECK(h.call(kKernel, "InterlockedPushEntrySList", {list, second}) == first);
    CHECK(h.call(kKernel, "QueryDepthSList", {list}) == 2);
    CHECK(h.call(kKernel, "InterlockedPopEntrySList", {list}) == second);
    CHECK(h.call(kKernel, "InterlockedFlushSList", {list}) == first);
    CHECK(h.call(kKernel, "InterlockedPopEntrySList", {list}) == 0);

    // One processor.
    CHECK(h.call(kKernel, "GetProcessAffinityMask", {kNone, word, word + 4}) == 1 && cpu.read32(word) == 1);
    CHECK(h.call(kKernel, "SetThreadAffinityMask", {0xfffffffe, 1}) == 1);
    CHECK(h.call(kKernel, "SetThreadAffinityMask", {0xfffffffe, 2}) == 0);
    CHECK(h.call(kKernel, "GetPriorityClass", {kNone}) == 0x20);
    h.call(kKernel, "SetPriorityClass", {kNone, 0x80});
    CHECK(h.call(kKernel, "GetPriorityClass", {kNone}) == 0x80);
    CHECK(h.call(kKernel, "DecodePointer", {h.call(kKernel, "EncodePointer", {0x1234})}) == 0x1234);
    CHECK(h.call(kKernel, "GetModuleHandleW", {h.wide("kernel32")}) ==
          h.call(kKernel, "GetModuleHandleA", {h.text("kernel32")}));
}

void testText() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.provideXpCalls();
    CHECK(text::fromWindows1252(0x92) == 0x2019 && text::toWindows1252(0x2019) == 0x92);

    const uint32_t out = h.block(2048);
    CHECK(h.call(kKernel, "lstrcpyW", {out, h.wide("Jedi")}) == out);
    h.call(kKernel, "lstrcatW", {out, h.wide(" Knight")});
    CHECK(h.wideAt(out) == "Jedi Knight" && h.call(kKernel, "lstrlenW", {out}) == 11);
    h.call(kKernel, "lstrcpynW", {out, h.wide("Knight"), 4});
    CHECK(h.wideAt(out) == "Kni");
    CHECK(h.call(kKernel, "lstrcmpiW", {h.wide("abc"), h.wide("ABC")}) == 0);
    CHECK(int32_t(h.call(kKernel, "lstrcmpW", {h.wide("abc"), h.wide("abd")})) < 0);

    CHECK(h.call(kUser, "wsprintfW",
                 {out, h.wide("%s %S %d%% %c %02x"), h.wide("wide"), h.text("narrow"), 50, 'z', 10}) == 20);
    CHECK(h.wideAt(out) == "wide narrow 50% z 0a");
    const uint32_t name = h.text("Sm\xe9g 1");
    CHECK(h.call(kUser, "CharUpperA", {name}) == name && cpu.string(name) == "SM\xc9G 1");
    CHECK(h.call(kUser, "CharLowerW", {'Q'}) == 'q');
    CHECK(h.call(kUser, "CharNextA", {name}) == name + 1 && h.call(kUser, "CharPrevW", {out, out + 4}) == out + 2);

    CHECK(h.call(kKernel, "FormatMessageW", {0x1000, 0, 5, 0, out, 64, 0}) == 19 &&
          h.wideAt(out) == "Access is denied.\r\n");
    CHECK(h.call(kKernel, "FormatMessageW", {0x1000, 0, 5, 0, out, 19, 0}) == 0);
    CHECK(h.call(kKernel, "GetUserDefaultLangID", {}) == 0x409);
    std::string locale;
    const uint32_t callback = cpu.addNative("locale", [&](x86::Cpu &c) {
        locale = c.string(c.arg(0));
        c.reg[x86::Cpu::EAX] = 1;
        return 4u;
    });
    CHECK(h.call(kKernel, "EnumSystemLocalesA", {callback, 1}) == 1 && locale == "00000409");

    const uint32_t id = h.block(16);
    const std::string guid = "{00112233-4455-6677-8899-AABBCCDDEEFF}";
    CHECK(h.call("ole32.dll", "CLSIDFromString", {h.wide(guid), id}) == 0 && cpu.read32(id) == 0x00112233 &&
          cpu.read16(id + 4) == 0x4455 && cpu.read8(id + 8) == 0x88 && cpu.read8(id + 15) == 0xff);
    CHECK(h.call("ole32.dll", "StringFromGUID2", {id, out, 39}) == 39 && h.wideAt(out) == guid);
    CHECK(h.call("ole32.dll", "CLSIDFromString", {h.wide("{0011}"), id}) == 0x800401f3u);

    const uint32_t size = h.block(4);
    cpu.write32(size, 3);
    CHECK(h.call("ADVAPI32.dll", "GetUserNameA", {out, size}) == 0 && cpu.read32(size) == 5);
    CHECK(h.call("ADVAPI32.dll", "GetUserNameW", {out, size}) == 1 && h.wideAt(out) == "User");
    cpu.write32(size, 32);
    CHECK(h.call(kKernel, "GetComputerNameW", {out, size}) == 1 && h.wideAt(out) == "RELUVA" && cpu.read32(size) == 6);
}

// Files through both kinds of stand-ins: an engine's mapPath, and drives.
void testFiles(const std::filesystem::path &tmp, bool drives) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    std::ofstream(tmp / "a.txt", std::ios::binary) << "contents";
    Harness h;
    x86::Cpu &cpu = h.cpu;
    if (drives) {
        x86::Win32Process::Drive c;
        c.root = tmp;
        h.process.addDrive(c);
    } else {
        h.process.mapPath = [&](const std::string &path, bool) -> std::optional<std::filesystem::path> {
            const size_t slash = path.rfind('\\');
            return tmp / path.substr(slash + 1);
        };
    }
    h.process.setCurrentFolder("C:\\");
    h.process.provideXpCalls();

    const uint32_t file = h.call(kKernel, "CreateFileW", {h.wide("C:\\a.txt"), 0x80000000u, 0, 0, 3, 0, 0});
    CHECK(file != kNone);
    const uint32_t out = h.block(1024);
    CHECK(h.call(kKernel, "GetFileSizeEx", {file, out}) == 1 && h.read64(out) == 8);
    CHECK(h.call(kKernel, "SetFilePointerEx", {file, uint32_t(-3), kNone, out, 2}) == 1 && h.read64(out) == 5);
    CHECK(h.call(kKernel, "ReadFile", {file, out, 8, out + 16, 0}) == 1 && cpu.string(out) == "nts");
    h.call(kKernel, "CloseHandle", {file});

    CHECK(h.call(kKernel, "CopyFileW", {h.wide("C:\\a.txt"), h.wide("C:\\b.txt"), 1}) == 1);
    CHECK(std::filesystem::file_size(tmp / "b.txt") == 8);
    CHECK(h.call(kKernel, "CopyFileA", {h.text("C:\\a.txt"), h.text("C:\\b.txt"), 1}) == 0 &&
          h.process.lastError() == 80);
    CHECK(h.call(kKernel, "MoveFileExA", {h.text("C:\\b.txt"), h.text("C:\\a.txt"), 0}) == 0);
    CHECK(h.call(kKernel, "MoveFileExA", {h.text("C:\\b.txt"), h.text("C:\\a.txt"), 1}) == 1);
    CHECK(!std::filesystem::exists(tmp / "b.txt") && std::filesystem::exists(tmp / "a.txt"));
    // Copied or moved onto itself, a file keeps what it holds.
    CHECK(h.call(kKernel, "CopyFileA", {h.text("C:\\a.txt"), h.text("a.TXT"), 0}) == 0 && h.process.lastError() == 32);
    h.call(kKernel, "MoveFileExA", {h.text("C:\\a.txt"), h.text("C:\\a.txt"), 1});
    CHECK(std::filesystem::file_size(tmp / "a.txt") == 8);

    const uint32_t found = h.block(592);
    const uint32_t search = h.call(kKernel, "FindFirstFileW", {h.wide("C:\\*.txt"), found});
    CHECK(search != kNone && h.wideAt(found + 44) == "a.txt" && cpu.read32(found + 32) == 8);
    CHECK(h.call(kKernel, "FindNextFileW", {search, found}) == 0);
    h.call(kKernel, "FindClose", {search});
    CHECK(h.call(kKernel, "GetFileAttributesExW", {h.wide("C:\\a.txt"), 0, out}) == 1 && cpu.read32(out + 32) == 8);
    CHECK(h.call(kKernel, "GetFileAttributesExA", {h.text("C:\\none"), 0, out}) == 0);

    // A name of its own, for a file that's made; or as numbered, not made.
    CHECK(h.call(kKernel, "GetTempFileNameA", {h.text("C:\\"), h.text("save"), 0x1f, out}) == 0x1f &&
          cpu.string(out) == "C:\\sav1F.TMP" && !std::filesystem::exists(tmp / "sav1F.TMP"));
    CHECK(h.call(kKernel, "GetTempFileNameW", {h.wide("C:"), h.wide("x"), 0, out}) != 0);
    CHECK(std::filesystem::exists(tmp / h.wideAt(out).substr(3)));

    // An INI file made, changed, read and emptied.
    const auto write = [&](const char *section, const char *key, const char *value) {
        return h.call(kKernel, "WritePrivateProfileStringA",
                      {h.text(section), key ? h.text(key) : 0, value ? h.text(value) : 0, h.text("C:\\g.ini")});
    };
    const auto number = [&](const char *section, const char *key) {
        return h.call(kKernel, "GetPrivateProfileIntW", {h.wide(section), h.wide(key), 9, h.wide("C:\\g.ini")});
    };
    CHECK(write("Video", "Width", "800") == 1 && write("Sound", "Volume", "-5") == 1);
    CHECK(write("video", "width", "1024") == 1 && write("Video", "Bits", "32") == 1);
    CHECK(number("Video", "Width") == 1024 && number("Video", "Bits") == 32);
    CHECK(int32_t(number("Sound", "Volume")) == -5 && number("Sound", "Missing") == 9);
    CHECK(write("Video", "Bits", nullptr) == 1 && number("Video", "Bits") == 9);
    CHECK(write("Video", nullptr, nullptr) == 1);
    std::ifstream ini(tmp / "g.ini", std::ios::binary);
    CHECK(std::string(std::istreambuf_iterator<char>(ini), {}) == "[Sound]\r\nVolume=-5\r\n");
    CHECK(h.call(kKernel, "GetPrivateProfileStringW", {0, 0, 0, out, 64, h.wide("C:\\g.ini")}) >= 5 &&
          h.wideAt(out) == "Sound" && cpu.read16(out + 12) == 0);

    // Times.
    const uint32_t time = h.block(16);
    const uint32_t fields[8] = {2001, 9, 0, 19, 12, 34, 56, 7};
    for (uint32_t i = 0; i < 8; ++i)
        cpu.write16(time + 2 * i, uint16_t(fields[i]));
    CHECK(h.call(kKernel, "SystemTimeToFileTime", {time, out}) == 1);
    CHECK(h.read64(out) == 1000902896ull * 10000000 + 116444736000000000ull + 70000);
    CHECK(h.call(kKernel, "FileTimeToLocalFileTime", {out, out + 8}) == 1);
    CHECK(h.call(kKernel, "LocalFileTimeToFileTime", {out + 8, out + 16}) == 1);
    CHECK(h.read64(out + 16) == h.read64(out));
    cpu.write16(time + 2, 13);
    CHECK(h.call(kKernel, "SystemTimeToFileTime", {time, out}) == 0);
    h.call(kKernel, "GetSystemTimeAsFileTime", {out});
    CHECK(h.read64(out) > 1000902896ull * 10000000 + 116444736000000000ull);

    CHECK(h.call(kPaths, "PathFileExistsA", {h.text("C:\\a.txt")}) == 1);
    CHECK(h.call(kPaths, "PathFileExistsW", {h.wide("C:\\none.txt")}) == 0);
    CHECK(h.call("SHELL32.dll", "SHGetSpecialFolderPathA", {0, out, 5, 1}) == 1);
    CHECK(cpu.string(out).find("My Documents") != std::string::npos);
    // A notification-area icon is taken (NIM_ADD 0 to NIM_SETVERSION 4) and never shown.
    CHECK(h.call("SHELL32.dll", "Shell_NotifyIconW", {0, out}) == 1);
    CHECK(h.call("SHELL32.dll", "Shell_NotifyIconA", {5, out}) == 0);
    if (!drives) {
        CHECK(!h.process.provides(kKernel, "GetFullPathNameW")); // as there's no GetFullPathNameA
        return;
    }
    CHECK(h.call(kKernel, "GetFullPathNameW", {h.wide("x\\..\\a.txt"), 64, out, out + 256}) == 8);
    CHECK(h.wideAt(out) == "C:\\a.txt" && cpu.read32(out + 256) == out + 6);
    CHECK(h.call(kKernel, "GetFullPathNameW", {h.wide("a.txt"), 8, out, 0}) == 9);
    CHECK(h.call(kKernel, "GetDiskFreeSpaceExW", {h.wide("C:\\game"), out, out + 8, out + 16}) == 1);
    CHECK(h.read64(out) == 1ull << 30 && h.read64(out + 8) == 2ull << 30);
    CHECK(h.call("SHELL32.dll", "SHGetFolderPathW", {0, 0x8005, 0, 0, out}) == 0 &&
          h.wideAt(out) == "C:\\My Documents");
    CHECK(h.call(kKernel, "GetTempPathW", {4, out}) == 17); // the room it needs
}

void testRegistry() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.provideXpCalls();
    const char *a = "ADVAPI32.dll";
    const uint32_t handle = h.block(4);
    const uint32_t out = h.block(512);
    CHECK(h.call(a, "RegCreateKeyExW", {0x80000002u, h.wide("Software\\Game"), 0, 0, 0, 0, 0, handle, 0}) == 0);
    const uint32_t key = cpu.read32(handle);
    CHECK(h.call(a, "RegSetValueExW", {key, h.wide("Path"), 0, 1, h.wide("C:\\Game"), 16}) == 0);
    // Kept as the narrow calls write it, for them and the engine to read.
    const auto kept = h.process.registryValue("HKEY_LOCAL_MACHINE\\Software\\Game", "Path");
    CHECK(kept && std::string(kept->begin(), kept->end()) == std::string("C:\\Game") + '\0');
    const uint32_t size = h.block(4);
    const uint32_t type = h.block(4);
    CHECK(h.call(a, "RegQueryValueExW", {key, h.wide("path"), 0, type, 0, size}) == 0 && cpu.read32(size) == 16);
    CHECK(h.call(a, "RegQueryValueExW", {key, h.wide("path"), 0, type, out, size}) == 0 &&
          h.wideAt(out) == "C:\\Game" && cpu.read32(type) == 1);
    cpu.write32(size, 15);
    CHECK(h.call(a, "RegQueryValueExW", {key, h.wide("path"), 0, 0, out, size}) == 234 && cpu.read32(size) == 16);
    // A number's bytes stay as they are.
    cpu.write32(out, 0x01020304);
    CHECK(h.call(a, "RegSetValueExW", {key, h.wide("Level"), 0, 4, out, 4}) == 0);
    cpu.write32(size, 4);
    CHECK(h.call(a, "RegQueryValueExW", {key, h.wide("Level"), 0, 0, out + 8, size}) == 0 &&
          cpu.read32(out + 8) == 0x01020304);
    cpu.write32(size, 64);
    CHECK(h.call(a, "RegEnumValueW", {key, 1, out, size, 0, type, 0, 0}) == 0 && h.wideAt(out) == "Level" &&
          cpu.read32(size) == 5 && cpu.read32(type) == 4);

    // The keys under a key, not those under them.
    h.process.setRegistryString("HKEY_LOCAL_MACHINE\\Software\\Game\\One\\Deep", "x", "y");
    h.process.setRegistryString("HKEY_LOCAL_MACHINE\\Software\\Game\\Three", "x", "y");
    cpu.write32(size, 6);
    CHECK(h.call(a, "RegEnumKeyExA", {key, 1, out, size, 0, 0, 0, 0}) == 0 && cpu.string(out) == "Three" &&
          cpu.read32(size) == 5);
    CHECK(h.call(a, "RegEnumKeyExA", {key, 1, out, size, 0, 0, 0, 0}) == 234);
    CHECK(h.call(a, "RegEnumKeyW", {key, 0, out, 32}) == 0 && h.wideAt(out) == "One");
    CHECK(h.call(a, "RegEnumKeyW", {key, 2, out, 32}) == 259);
    CHECK(h.call(a, "RegQueryInfoKeyA", {key, 0, 0, 0, out, out + 4, 0, out + 8, out + 12, out + 16, 0, 0}) == 0);
    CHECK(cpu.read32(out) == 2 && cpu.read32(out + 4) == 5 && cpu.read32(out + 8) == 2 && cpu.read32(out + 12) == 5 &&
          cpu.read32(out + 16) == 8);
    CHECK(h.call(a, "RegDeleteValueW", {key, h.wide("LEVEL")}) == 0);
    CHECK(h.call(a, "RegDeleteValueA", {key, h.text("Level")}) == 2);
}

void testWindows() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.provideXpCalls();
    const uint32_t defaultProc = h.process.provided(kUser, "DefWindowProcW");
    const uint32_t cls = h.block(48);
    cpu.write32(cls, 48);
    cpu.write32(cls + 8, defaultProc);
    cpu.write32(cls + 28, 0x1234); // its cursor
    cpu.write32(cls + 40, h.wide("GameClass"));
    CHECK(h.call(kUser, "RegisterClassExW", {cls}) != 0);
    const uint32_t w =
        h.call(kUser, "CreateWindowExW", {0, h.wide("gameclass"), h.wide("The Game"), 0, 10, 20, 300, 200, 0, 0, 0, 0});
    CHECK(w != 0 && h.process.window(w)->title == "The Game");

    const uint32_t out = h.block(1024);
    CHECK(h.call(kUser, "GetClassNameW", {w, out, 64}) == 9 && h.wideAt(out) == "gameclass");
    CHECK(h.call(kUser, "FindWindowW", {0, h.wide("The Game")}) == w);
    CHECK(h.call(kUser, "SendMessageW", {w, 0x0c, 0, h.wide("Pok\xe9mon")}) == 1);
    CHECK(h.process.window(w)->title == "Pok\xe9mon");
    CHECK(h.call(kUser, "SendMessageW", {w, 0x0d, 5, out}) == 4 && h.wideAt(out) == "Pok\xe9");
    CHECK(h.call(kUser, "SendMessageTimeoutW", {w, 0x0e, 0, 0, 0, 100, out}) == 1 && cpu.read32(out) == 7);
    CHECK(h.call(kUser, "SetClassLongA", {w, uint32_t(-12), 0x5678}) == 0x1234);
    CHECK(h.call(kUser, "GetClassLongW", {w, uint32_t(-12)}) == 0x5678);
    h.call(kUser, "PostMessageW", {w, 0x400, 1, 2});
    CHECK(h.call(kUser, "PeekMessageW", {out, w, 0x400, 0x400, 1}) == 1 && cpu.read32(out + 8) == 1);

    int seen = 0;
    const uint32_t callback = cpu.addNative("window", [&](x86::Cpu &c) {
        seen += c.arg(0) == w && c.arg(1) == 77;
        c.reg[x86::Cpu::EAX] = 1;
        return 8u;
    });
    CHECK(h.call(kUser, "EnumWindows", {callback, 77}) == 1 && seen == 1);

    const uint32_t place = h.block(44);
    cpu.write32(place, 44);
    cpu.write32(place + 8, 1);
    const uint32_t corners[] = {5, 6, 105, 206};
    for (uint32_t i = 0; i < 4; ++i)
        cpu.write32(place + 28 + 4 * i, corners[i]);
    CHECK(h.call(kUser, "SetWindowPlacement", {w, place}) == 1 && h.process.window(w)->visible);
    CHECK(h.process.window(w)->x == 5 && h.process.window(w)->height == 200);
    CHECK(h.call(kUser, "MonitorFromWindow", {w, 0}) != 0);

    // FindWindowEx: the top-level windows in order, from the one after the
    // second argument; a child under its parent alone.
    const uint32_t second =
        h.call(kUser, "CreateWindowExW", {0, h.wide("GameClass"), h.wide("Log"), 0, 0, 0, 10, 10, 0, 0, 0, 0});
    const uint32_t child = h.call(kUser, "CreateWindowExA",
                                  {0, h.text("GameClass"), h.text("Log"), 0x40000000, 0, 0, 5, 5, second, 0, 0, 0});
    CHECK(h.call(kUser, "FindWindowExA", {0, 0, h.text("GAMECLASS"), 0}) == w);
    CHECK(h.call(kUser, "FindWindowExA", {0, w, h.text("gameclass"), 0}) == second);
    CHECK(h.call(kUser, "FindWindowExW", {0, 0, 0, h.wide("Log")}) == second);
    CHECK(h.call(kUser, "FindWindowExA", {0, second, h.text("gameclass"), 0}) == 0);
    CHECK(h.call(kUser, "FindWindowExW", {second, 0, h.wide("GameClass"), 0}) == child);
    CHECK(h.call(kUser, "FindWindowExA", {0xfffffffd, 0, 0, 0}) == 0); // HWND_MESSAGE
    h.call(kUser, "DestroyWindow", {second});

    // GetClassInfoEx: the class's fields after the size the caller sets, the
    // name asked for in the W form; the common controls' and RICHEDIT
    // there as COMCTL32 and RICHED32 would leave them, from DefWindowProc.
    const uint32_t info = h.block(48);
    CHECK(h.call(kUser, "GetClassInfoExW", {0, h.wide("GameClass"), info}) == 1);
    CHECK(cpu.read32(info + 8) == defaultProc && cpu.read32(info + 28) == 0x5678);
    CHECK(h.wideAt(cpu.read32(info + 40)) == "GameClass" && cpu.read32(info + 44) == 0);
    const uint32_t narrowProc = h.process.provided(kUser, "DefWindowProcA");
    for (const char *control : {"SysTabControl32", "RICHEDIT", "msctls_trackbar32"})
        CHECK(h.call(kUser, "GetClassInfoExW", {0, h.wide(control), info}) == 1 && cpu.read32(info + 8) == narrowProc);
    CHECK(h.call(kUser, "GetClassInfoExA", {0, h.text("NoSuchClass"), info}) == 0 && h.process.lastError() == 1411);

    CHECK(h.call(kUser, "UnregisterClassA", {h.text("GameClass"), 0}) == 0 && h.process.lastError() == 1412);
    h.call(kUser, "DestroyWindow", {w});
    CHECK(h.call(kUser, "UnregisterClassW", {h.wide("GameClass"), 0}) == 1);
    CHECK(h.call(kUser, "UnregisterClassW", {h.wide("GameClass"), 0}) == 0 && h.process.lastError() == 1411);
    CHECK(h.call(kUser, "LoadImageW", {0, 32512, 2, 0, 0, 0x8000}) == h.call(kUser, "LoadCursorA", {0, 32512}));
    CHECK(h.call(kUser, "LoadImageA", {0, 101, 0, 0, 0, 0}) == 0);
}

void testDisplay() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.provideXpCalls();
    const uint32_t mode = h.block(220);
    CHECK(h.call(kUser, "EnumDisplaySettingsA", {0, kNone, mode}) == 1);
    CHECK(cpu.read32(mode + 104) == 16 && cpu.read32(mode + 108) == 800 && cpu.read32(mode + 120) == 60);
    // A mode picked from the list, and set.
    bool set = false;
    uint32_t count = 0;
    for (; h.call(kUser, "EnumDisplaySettingsW", {0, count, mode}); ++count)
        if (cpu.read32(mode + 168) == 32 && cpu.read32(mode + 172) == 1024)
            set = h.call(kUser, "ChangeDisplaySettingsExW", {0, mode, 0, 4, 0}) == 0;
    CHECK(count == 15 && set);
    CHECK(h.process.screenWidth == 1024 && h.process.screenHeight == 768 && h.process.screenBits == 32);
    // Windows 95's EnumDisplaySettingsA, kept, lists the same modes.
    uint32_t narrow = 0;
    while (h.call(kUser, "EnumDisplaySettingsA", {0, narrow, mode}))
        ++narrow;
    CHECK(narrow == 15 && cpu.read32(mode + 108) == 1600 && cpu.read32(mode + 104) == 32);

    const uint32_t monitor = h.call(kUser, "MonitorFromPoint", {2000, 0, 2});
    CHECK(monitor && h.call(kUser, "MonitorFromPoint", {2000, 0, 0}) == 0);
    CHECK(h.call(kUser, "MonitorFromPoint", {1023, 767, 0}) == monitor);
    const uint32_t info = h.block(104);
    cpu.write32(info, 104);
    CHECK(h.call(kUser, "GetMonitorInfoW", {monitor, info}) == 1 && cpu.read32(info + 12) == 1024 &&
          cpu.read32(info + 36) == 1 && h.wideAt(info + 40) == "\\\\.\\DISPLAY1");
    cpu.write32(info, 40);
    CHECK(h.call(kUser, "GetMonitorInfoA", {monitor, info}) == 1);
    CHECK(h.call(kUser, "GetMonitorInfoA", {monitor + 1, info}) == 0);
    int monitors = 0;
    const uint32_t callback = cpu.addNative("monitor", [&](x86::Cpu &c) {
        monitors += c.arg(0) == monitor && c.read32(c.arg(2) + 8) == 1024 && c.arg(3) == 5;
        c.reg[x86::Cpu::EAX] = 1;
        return 16u;
    });
    CHECK(h.call(kUser, "EnumDisplayMonitors", {0, 0, callback, 5}) == 1 && monitors == 1);
    CHECK(h.call(kUser, "GetSystemMetrics", {80}) == 1 && h.call(kUser, "GetSystemMetrics", {0}) == 1024);
    const uint32_t device = h.block(840);
    cpu.write32(device, 424);
    CHECK(h.call(kUser, "EnumDisplayDevicesA", {0, 0, device, 0}) == 1 && cpu.string(device + 4) == "\\\\.\\DISPLAY1" &&
          cpu.read32(device + 164) == 5);
    CHECK(h.call(kUser, "EnumDisplayDevicesA", {0, 1, device, 0}) == 0);
    cpu.write32(device, 840);
    CHECK(h.call(kUser, "EnumDisplayDevicesW", {0, 0, device, 0}) == 1 && cpu.read32(device + 324) == 5);
}

void testKeyboard() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.provideXpCalls();
    CHECK(h.call(kUser, "MapVirtualKeyA", {'A', 0}) == 0x1e && h.call(kUser, "MapVirtualKeyA", {0x1e, 1}) == 'A');
    CHECK(h.call(kUser, "MapVirtualKeyW", {'A', 2}) == 'A' && h.call(kUser, "MapVirtualKeyA", {0x26, 0}) == 0x48);
    CHECK(h.call(kUser, "MapVirtualKeyA", {0x36, 1}) == 0x10 && h.call(kUser, "MapVirtualKeyA", {0x36, 3}) == 0xa1);
    CHECK(h.call(kUser, "MapVirtualKeyA", {0x1d, 3}) == 0xa2 && h.call(kUser, "MapVirtualKeyA", {0x38, 3}) == 0xa4);
    CHECK(h.call(kUser, "MapVirtualKeyA", {0xff, 0}) == 0);

    const uint32_t out = h.block(64);
    const auto name = [&](uint32_t bits) {
        cpu.write8(out, 0);
        h.call(kUser, "GetKeyNameTextA", {bits << 16, out, 64});
        return cpu.string(out);
    };
    CHECK(name(0x1e) == "A" && name(0x148) == "Up" && name(0x48) == "Num 8" && name(0x39) == "Space");
    CHECK(name(0x11d) == "Right Ctrl" && name(0x31d) == "Ctrl" && name(0x7f).empty());
    CHECK(h.call(kUser, "GetKeyNameTextW", {0x1c0000, out, 4}) == 3 && h.wideAt(out) == "Ent");

    const uint32_t keys = h.block(256);
    const auto type = [&](uint32_t key) {
        cpu.write16(out, 0);
        return h.call(kUser, "ToAscii", {key, 0, keys, out, 0}) ? int(cpu.read16(out)) : -1;
    };
    CHECK(type('A') == 'a' && type('1') == '1' && type(0x70) == -1 && type(0x0d) == 13);
    cpu.write8(keys + 0x14, 1); // Caps Lock changes letters only
    CHECK(type('A') == 'A' && type('1') == '1');
    cpu.write8(keys + 0x10, 0x80);
    CHECK(type('A') == 'a' && type('1') == '!');
    CHECK(h.call(kUser, "ToUnicode", {0xbf, 0, keys, out, 4, 0}) == 1 && h.wideAt(out) == "?");
    cpu.write8(keys + 0x11, 0x80);
    CHECK(type('C') == 3 && type('1') == -1);
    CHECK(h.call(kUser, "VkKeyScanA", {'?'}) == 0x1bf && h.call(kUser, "VkKeyScanA", {'5'}) == '5');
    CHECK(h.call(kUser, "VkKeyScanW", {0x3b1}) == kNone);
    CHECK(h.call(kUser, "GetKeyboardLayoutNameA", {out}) == 1 && cpu.string(out) == "00000409");

    // SetKeyboardState: what GetKeyboardState and GetKeyState read back,
    // each key's top bit alone.
    const uint32_t state = h.block(256);
    cpu.write8(state + 'W', 0x81);
    cpu.write8(state + 0x14, 0x01);
    CHECK(h.call(kUser, "SetKeyboardState", {state}) == 1);
    CHECK((h.call(kUser, "GetKeyState", {'W'}) & 0x8000) != 0 && (h.call(kUser, "GetKeyState", {0x14}) & 0x8000) == 0);
    const uint32_t back = h.block(256);
    CHECK(h.call(kUser, "GetKeyboardState", {back}) == 1 && cpu.read8(back + 'W') == 0x80 &&
          cpu.read8(back + 0x14) == 0);
    for (uint32_t i = 0; i < 256; ++i)
        cpu.write8(state + i, 0);
    CHECK(h.call(kUser, "SetKeyboardState", {state}) == 1 && (h.call(kUser, "GetKeyState", {'W'}) & 0x8000) == 0);
    // Hot keys are taken, and none ever comes.
    CHECK(h.call(kUser, "RegisterHotKey", {0, 0xc000, 1, 0x1b}) == 1);
    CHECK(h.call(kUser, "UnregisterHotKey", {0, 0xc000}) == 1);
}

void testPaths() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.provideXpCalls();
    const uint32_t path = h.block(520);
    const auto after = [&](const char *call, const std::string &before) {
        cpu.writeString(path, before, 260);
        h.call(kPaths, call, {path});
        return cpu.string(path);
    };
    CHECK(after("PathRemoveFileSpecA", "C:\\Game\\a.exe") == "C:\\Game" &&
          after("PathRemoveFileSpecA", "C:\\a") == "C:\\");
    CHECK(after("PathRemoveFileSpecA", "C:\\") == "C:\\" && after("PathRemoveFileSpecA", "a.exe").empty());
    CHECK(after("PathAddBackslashA", "C:\\Game") == "C:\\Game\\" && after("PathAddBackslashA", "C:\\") == "C:\\");
    CHECK(after("PathStripPathA", "C:\\Game\\a.exe") == "a.exe");
    CHECK(after("PathRemoveExtensionA", "C:\\v1.2\\a.exe") == "C:\\v1.2\\a" &&
          after("PathRemoveExtensionA", "C:\\v1.2\\a") == "C:\\v1.2\\a");
    const uint32_t name = h.text("C:\\v1.2\\a.exe");
    CHECK(h.call(kPaths, "PathFindFileNameA", {name}) == name + 8);
    CHECK(h.call(kPaths, "PathFindExtensionA", {name}) == name + 9);
    const uint32_t wide = h.wide("C:\\a");
    CHECK(h.call(kPaths, "PathFindExtensionW", {wide}) == wide + 8);
    CHECK(h.call(kPaths, "PathIsRelativeA", {name}) == 0 && h.call(kPaths, "PathIsRelativeA", {name + 8}) == 1);
    x86::writeWide(cpu, path, "C:\\Game", 260);
    CHECK(h.call(kPaths, "PathAppendW", {path, h.wide("..\\Other\\.\\b.dat")}) == 1 &&
          h.wideAt(path) == "C:\\Other\\b.dat");
    const auto combined = [&](const char *folder, const char *file) {
        CHECK(h.call(kPaths, "PathCombineA", {path, h.text(folder), h.text(file)}) == path);
        return cpu.string(path);
    };
    CHECK(combined("C:\\Game", "b") == "C:\\Game\\b" && combined("C:\\Game", "\\b") == "C:\\b" &&
          combined("C:\\Game", "D:\\b") == "D:\\b");
}

// The waits and names that need host threads.
void testThreads() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.useHostThreads();
    h.process.provideXpCalls();
    CHECK(h.process.provides(kUser, "MsgWaitForMultipleObjectsEx"));
    const uint32_t mutex = h.call(kKernel, "CreateMutexW", {0, 0, h.wide("OneGame")});
    CHECK(mutex && h.call(kKernel, "OpenMutexA", {0, 0, h.text("onegame")}) == mutex);
    const uint32_t section = h.block(24);
    CHECK(h.call(kKernel, "InitializeCriticalSectionAndSpinCount", {section, 4000}) == 1);
    CHECK(h.call(kKernel, "TryEnterCriticalSection", {section}) == 1 && cpu.read32(section + 8) == 1);
}

// A routine for APCs and I/O completions, recording its arguments: the
// address to call, and what each call was given.
struct Routine {
    std::vector<std::vector<uint32_t>> calls;
    uint32_t threadSeen = 0; // GetCurrentThreadId when last called
    uint32_t add(x86::Cpu &cpu, x86::Win32Process &process, int args) {
        return cpu.addNative("routine", [this, &process, args](x86::Cpu &c) {
            std::vector<uint32_t> got;
            for (int i = 0; i < args; ++i)
                got.push_back(c.arg(i));
            calls.push_back(got);
            threadSeen = process.currentThread() ? process.currentThread()->id : 0;
            return uint32_t(4 * args);
        });
    }
};

// A device whose bytes come when the test says.
struct Port : x86::DeviceObject {
    std::deque<uint8_t> waiting;
    bool read(x86::Cpu &cpu, uint32_t buffer, uint32_t size, bool, uint32_t &done, uint32_t &) override {
        done = 0;
        while (done < size && !waiting.empty()) {
            cpu.write8(buffer + done++, waiting.front());
            waiting.pop_front();
        }
        return true;
    }
    bool readable() override { return !waiting.empty(); }
    bool write(x86::Cpu &, uint32_t, uint32_t size, uint32_t &done, uint32_t &) override {
        done = size;
        return true;
    }
};

constexpr uint32_t kCurrentThread = 0xfffffffeu;
constexpr uint32_t kIoCompletion = 0xc0;

// Overlapped reads and writes of a file at the OVERLAPPED's offset, done
// at once; ReadFileEx, WriteFileEx and QueueUserAPC's routines run in the
// next alertable wait, not before; a device's ReadFileEx left waiting, and
// cancelled. Without the XP-era calls, an OVERLAPPED's offset is ignored.
// The files are a drive's (addDrive), as the windows engine has them.
void testOverlapped(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    std::ofstream(tmp / "o.bin", std::ios::binary) << "0123456789";
    const auto setUp = [&](Harness &h) {
        x86::Win32Process::Drive c;
        c.root = tmp;
        h.process.addDrive(c);
        h.process.setCurrentFolder("C:\\");
        h.process.useHostThreads();
    };
    {
        Harness h;
        setUp(h);
        const uint32_t file = h.call(kKernel, "CreateFileA", {h.text("C:\\o.bin"), 0x80000000u, 1, 0, 3, 0, 0});
        const uint32_t overlapped = h.block(20);
        h.cpu.write32(overlapped + 8, 6);
        const uint32_t out = h.block(16);
        CHECK(h.call(kKernel, "ReadFile", {file, out, 2, 0, overlapped}) == 1 && h.cpu.string(out) == "01");
        h.call(kKernel, "CloseHandle", {file});
    }

    Harness h;
    x86::Cpu &cpu = h.cpu;
    setUp(h);
    h.process.provideXpCalls();
    const uint32_t file =
        h.call(kKernel, "CreateFileA", {h.text("C:\\o.bin"), 0xc0000000u, 1, 0, 3, 0x40000000u, 0}); // overlapped
    CHECK(file != kNone);
    const uint32_t event = h.call(kKernel, "CreateEventA", {0, 1, 0, 0});
    const uint32_t overlapped = h.block(20);
    const uint32_t out = h.block(16);
    const uint32_t done = h.block(4);
    cpu.write32(overlapped + 8, 4);
    cpu.write32(overlapped + 16, event);
    CHECK(h.call(kKernel, "ReadFile", {file, out, 4, done, overlapped}) == 1 && cpu.string(out) == "4567");
    CHECK(cpu.read32(overlapped) == 0 && cpu.read32(overlapped + 4) == 4 && cpu.read32(done) == 4);
    CHECK(h.call(kKernel, "WaitForSingleObject", {event, 0}) == 0);
    CHECK(h.call(kKernel, "GetOverlappedResult", {file, overlapped, done, 0}) == 1 && cpu.read32(done) == 4);
    // At the end: ERROR_HANDLE_EOF, there and from GetOverlappedResult.
    cpu.write32(overlapped + 8, 10);
    CHECK(h.call(kKernel, "ReadFile", {file, out, 4, 0, overlapped}) == 0 && h.process.lastError() == 38);
    CHECK(h.call(kKernel, "GetOverlappedResult", {file, overlapped, done, 1}) == 0 && h.process.lastError() == 38);
    cpu.write32(overlapped + 8, 2);
    CHECK(h.call(kKernel, "WriteFile", {file, h.text("AB"), 2, done, overlapped}) == 1 && cpu.read32(done) == 2);

    // ReadFileEx: its routine waits for an alertable wait.
    Routine completed;
    const uint32_t routine = completed.add(cpu, h.process, 3);
    cpu.write32(overlapped + 8, 1);
    cpu.write32(overlapped + 16, 0x1234); // the program's own, left alone
    CHECK(h.call(kKernel, "ReadFileEx", {file, out, 3, overlapped, routine}) == 1 && completed.calls.empty());
    CHECK(cpu.read32(overlapped + 16) == 0x1234);
    CHECK(h.call(kKernel, "SleepEx", {0, 0}) == 0 && completed.calls.empty());
    CHECK(h.call(kKernel, "SleepEx", {0, 1}) == kIoCompletion);
    CHECK((completed.calls == std::vector<std::vector<uint32_t>>{{0, 3, overlapped}}));
    cpu.write8(out + 3, 0);
    CHECK(cpu.string(out) == "1AB");
    CHECK(h.call(kKernel, "SleepEx", {0, 1}) == 0);
    cpu.write32(overlapped + 8, 20);
    CHECK(h.call(kKernel, "ReadFileEx", {file, out, 3, overlapped, routine}) == 1);
    cpu.write32(overlapped + 8, 9);
    CHECK(h.call(kKernel, "WriteFileEx", {file, h.text("Z"), 1, overlapped, routine}) == 1);
    CHECK(h.call(kKernel, "SleepEx", {0, 1}) == kIoCompletion && completed.calls.size() == 3);
    CHECK((completed.calls[1] == std::vector<uint32_t>{38, 0, overlapped}));
    CHECK((completed.calls[2] == std::vector<uint32_t>{0, 1, overlapped}));
    h.call(kKernel, "CloseHandle", {file});
    std::ifstream in(tmp / "o.bin", std::ios::binary);
    CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == "01AB45678Z");

    // QueueUserAPC: in the order queued; a signalled object comes first,
    // and a wait that isn't alertable leaves them.
    Routine apc;
    const uint32_t apcRoutine = apc.add(cpu, h.process, 1);
    CHECK(h.call(kKernel, "QueueUserAPC", {apcRoutine, kCurrentThread, 7}) == 1);
    CHECK(h.call(kKernel, "QueueUserAPC", {apcRoutine, kCurrentThread, 8}) == 1);
    CHECK(h.call(kKernel, "QueueUserAPC", {apcRoutine, 0x1234, 9}) == 0 && h.process.lastError() == 6);
    CHECK(h.call(kKernel, "WaitForSingleObjectEx", {event, 0, 1}) == 0 && apc.calls.empty());
    h.call(kKernel, "ResetEvent", {event});
    CHECK(h.call(kKernel, "WaitForSingleObject", {event, 0}) == 0x102 && apc.calls.empty());
    const uint32_t handles = h.block(4);
    cpu.write32(handles, event);
    CHECK(h.call(kKernel, "WaitForMultipleObjectsEx", {1, handles, 0, 0, 1}) == kIoCompletion);
    CHECK((apc.calls == std::vector<std::vector<uint32_t>>{{7}, {8}}));
    CHECK(h.call(kKernel, "QueueUserAPC", {apcRoutine, kCurrentThread, 10}) == 1);
    CHECK(h.call(kUser, "MsgWaitForMultipleObjectsEx", {1, handles, 0, 0xff, 2}) == kIoCompletion);
    CHECK((apc.calls.size() == 3 && apc.calls[2] == std::vector<uint32_t>{10}));

    // SignalObjectAndWait: the event set, then the wait.
    const uint32_t other = h.call(kKernel, "CreateEventA", {0, 0, 1, 0});
    CHECK(h.call(kKernel, "SignalObjectAndWait", {event, other, 0, 0}) == 0);
    CHECK(h.call(kKernel, "WaitForSingleObject", {event, 0}) == 0 &&
          h.call(kKernel, "WaitForSingleObject", {other, 0}) == 0x102);
    CHECK(h.call(kKernel, "SignalObjectAndWait", {0x1234, other, 0, 0}) == kNone);

    // A device's ReadFileEx with nothing there yet: its routine queued once
    // there is; CancelIo ends the next one.
    auto port = std::make_shared<Port>();
    const uint32_t device = h.process.addHandle(port);
    CHECK(h.call(kKernel, "ReadFileEx", {device, out, 4, overlapped, routine}) == 1);
    CHECK(cpu.read32(overlapped) == 0x103 && h.call(kKernel, "SleepEx", {0, 1}) == 0);
    port->waiting = {'x', 'y'};
    CHECK(h.call(kKernel, "SleepEx", {0, 1}) == kIoCompletion && completed.calls.size() == 4);
    CHECK((completed.calls[3] == std::vector<uint32_t>{0, 2, overlapped} && cpu.read8(out) == 'x'));
    CHECK(h.call(kKernel, "ReadFileEx", {device, out, 4, overlapped, routine}) == 1);
    CHECK(h.call(kKernel, "CancelIo", {device}) == 1 && cpu.read32(overlapped) == 0xc0000120);
    CHECK(h.call(kKernel, "SleepEx", {0, 1}) == kIoCompletion);
    CHECK((completed.calls.size() == 5 && completed.calls[4] == std::vector<uint32_t>{995, 0, overlapped}));
}

// An APC queued to another thread runs on it, in its alertable wait, which
// it ends with WAIT_IO_COMPLETION.
void testApcThreads() {
    Harness h;
    h.process.useHostThreads();
    h.process.provideXpCalls();
    Routine apc;
    const uint32_t routine = apc.add(h.cpu, h.process, 1);
    uint32_t slept = 0;
    uint32_t sleeper = 0;
    const uint32_t start = h.cpu.addNative("start", [&](x86::Cpu &c) {
        sleeper = h.process.currentThread()->id;
        slept = h.call(kKernel, "SleepEx", {kNone, 1});
        c.reg[x86::Cpu::EAX] = 0;
        return 4u;
    });
    x86::Win32Process::Module program;
    program.entry = h.cpu.addNative("entry", [&](x86::Cpu &c) {
        const uint32_t thread = h.call(kKernel, "CreateThread", {0, 0, start, 0, 0, 0});
        CHECK(h.call(kKernel, "WaitForSingleObject", {thread, 50}) == 0x102); // asleep
        CHECK(h.call(kKernel, "QueueUserAPC", {routine, thread, 5}) == 1);
        CHECK(h.call(kKernel, "WaitForSingleObject", {thread, 5000}) == 0);
        c.reg[x86::Cpu::EAX] = 0;
        return 0u;
    });
    uint32_t code = 1;
    CHECK(!h.process.run(program, code) && code == 0);
    CHECK((slept == kIoCompletion && apc.calls == std::vector<std::vector<uint32_t>>{{5}}));
    CHECK(sleeper != 0 && apc.threadSeen == sleeper);
}

// Runs `entry` as a program's entry point, with host threads, the XP-era
// calls and the real clock; it ends the process, or else why it stopped.
std::string runProgram(Harness &h, const std::function<void()> &entry) {
    h.process.useHostThreads();
    h.process.provideXpCalls();
    x86::Win32Process::Module program;
    program.entry = h.cpu.addNative("entry", [&](x86::Cpu &c) {
        entry();
        c.reg[x86::Cpu::EAX] = 0;
        return 0u;
    });
    uint32_t code = 1;
    const auto e = h.process.run(program, code);
    return e ? e.message : code == 0 ? "" : "exit code " + std::to_string(code);
}

uint32_t relative(Harness &h, int64_t hundredsOfNs) {
    const uint32_t at = h.block(8);
    h.cpu.write32(at, uint32_t(uint64_t(hundredsOfNs)));
    h.cpu.write32(at + 4, uint32_t(uint64_t(hundredsOfNs) >> 32));
    return at;
}

// A synchronization timer signalled once due and taken by the wait that
// sees it; a manual-reset one set in the past, signalled at once and for
// good; a periodic one's routine queued each time, run by alertable
// waits, until it's cancelled.
void testWaitableTimers() {
    Harness h;
    Routine routine;
    const uint32_t fired = routine.add(h.cpu, h.process, 3);
    CHECK(runProgram(h, [&] {
              const uint32_t timer = h.call(kKernel, "CreateWaitableTimerA", {0, 0, 0});
              CHECK(timer && h.call(kKernel, "SetWaitableTimer", {timer, relative(h, -200000), 0, 0, 0, 0}) == 1);
              const uint64_t start = h.process.now();
              CHECK(h.call(kKernel, "WaitForSingleObject", {timer, 0}) == 0x102);
              CHECK(h.call(kKernel, "WaitForSingleObject", {timer, 2000}) == 0 && h.process.now() - start >= 20);
              CHECK(h.call(kKernel, "WaitForSingleObject", {timer, 0}) == 0x102);

              const uint32_t manual = h.call(kKernel, "CreateWaitableTimerW", {0, 1, 0});
              CHECK(h.call(kKernel, "SetWaitableTimer", {manual, relative(h, 1), 0, 0, 0, 0}) == 1); // 1601
              CHECK(h.call(kKernel, "WaitForSingleObject", {manual, 100}) == 0);
              CHECK(h.call(kKernel, "WaitForSingleObject", {manual, 0}) == 0);

              CHECK(h.call(kKernel, "SetWaitableTimer", {timer, relative(h, -100000), 10, fired, 5, 1}) == 1 &&
                    h.process.lastError() == 50);
              CHECK(h.call(kKernel, "SleepEx", {1000, 1}) == kIoCompletion);
              CHECK(routine.calls.size() == 1 && routine.calls[0][0] == 5 && routine.calls[0][2] != 0);
              CHECK(h.call(kKernel, "SleepEx", {1000, 1}) == kIoCompletion && routine.calls.size() == 2);
              CHECK(h.call(kKernel, "CancelWaitableTimer", {timer}) == 1);
              CHECK(h.call(kKernel, "SleepEx", {50, 1}) == 0 && routine.calls.size() == 2);
          }).empty());
}

// A timer queue's callbacks on a thread of their own: once, or each
// period until deleted, with the queue or by themselves.
void testTimerQueues() {
    Harness h;
    Routine callback;
    const uint32_t routine = callback.add(h.cpu, h.process, 2);
    CHECK(runProgram(h, [&] {
              const uint32_t main = h.process.currentThread()->id;
              const uint32_t handle = h.block(4);
              CHECK(h.call(kKernel, "CreateTimerQueueTimer", {handle, 0, routine, 3, 10, 0, 8}) == 1);
              const uint32_t once = h.cpu.read32(handle);
              h.call(kKernel, "Sleep", {100});
              CHECK((callback.calls == std::vector<std::vector<uint32_t>>{{3, 1}}));
              CHECK(callback.threadSeen != 0 && callback.threadSeen != main);

              const uint32_t queue = h.call(kKernel, "CreateTimerQueue", {});
              CHECK(h.call(kKernel, "CreateTimerQueueTimer", {handle, queue, routine, 4, 5, 5, 0}) == 1);
              h.call(kKernel, "Sleep", {80});
              const size_t periodic = callback.calls.size() - 1;
              CHECK(periodic >= 3);
              CHECK(h.call(kKernel, "DeleteTimerQueueEx", {queue, kNone}) == 1);
              h.call(kKernel, "Sleep", {40});
              CHECK(callback.calls.size() == periodic + 1);
              CHECK(h.call(kKernel, "DeleteTimerQueueTimer", {0, once, kNone}) == 1);
              CHECK(h.call(kKernel, "DeleteTimerQueueTimer", {0, once, kNone}) == 0 && h.process.lastError() == 6);
          }).empty());
}

// Packets posted and taken in order; a file's overlapped reads post with
// its key, but not with the event's low bit set or at the end; a device's
// read left pending posts once bytes come.
void testCompletionPorts(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    std::ofstream(tmp / "p.bin", std::ios::binary) << "abcdef";
    Harness h;
    x86::Cpu &cpu = h.cpu;
    x86::Win32Process::Drive drive;
    drive.root = tmp;
    h.process.addDrive(drive);
    h.process.setCurrentFolder("C:\\");
    h.process.useHostThreads();
    h.process.provideXpCalls();
    const uint32_t bytes = h.block(4);
    const uint32_t key = h.block(4);
    const uint32_t got = h.block(4);
    const auto take = [&](uint32_t port) {
        return h.call(kKernel, "GetQueuedCompletionStatus", {port, bytes, key, got, 0});
    };

    const uint32_t port = h.call(kKernel, "CreateIoCompletionPort", {kNone, 0, 0, 0});
    CHECK(port && h.call(kKernel, "PostQueuedCompletionStatus", {port, 5, 7, 0x1234}) == 1);
    CHECK(h.call(kKernel, "PostQueuedCompletionStatus", {port, 6, 8, 0}) == 1);
    CHECK(take(port) == 1 && cpu.read32(bytes) == 5 && cpu.read32(key) == 7 && cpu.read32(got) == 0x1234);
    CHECK(take(port) == 1 && cpu.read32(bytes) == 6 && cpu.read32(key) == 8 && cpu.read32(got) == 0);
    CHECK(take(port) == 0 && h.process.lastError() == 258 && cpu.read32(got) == 0);

    const uint32_t file = h.call(kKernel, "CreateFileA", {h.text("C:\\p.bin"), 0x80000000u, 1, 0, 3, 0x40000000u, 0});
    CHECK(h.call(kKernel, "CreateIoCompletionPort", {file, port, 9, 0}) == port);
    const uint32_t overlapped = h.block(20);
    const uint32_t out = h.block(8);
    cpu.write32(overlapped + 8, 2);
    CHECK(h.call(kKernel, "ReadFile", {file, out, 3, 0, overlapped}) == 1);
    CHECK(take(port) == 1 && cpu.read32(bytes) == 3 && cpu.read32(key) == 9 && cpu.read32(got) == overlapped);
    const uint32_t event = h.call(kKernel, "CreateEventA", {0, 1, 0, 0});
    cpu.write32(overlapped + 16, event | 1);
    CHECK(h.call(kKernel, "ReadFile", {file, out, 3, 0, overlapped}) == 1 && take(port) == 0);
    CHECK(h.call(kKernel, "WaitForSingleObject", {event, 0}) == 0);
    cpu.write32(overlapped + 16, 0);
    cpu.write32(overlapped + 8, 6);
    CHECK(h.call(kKernel, "ReadFile", {file, out, 3, 0, overlapped}) == 0 && take(port) == 0);

    auto device = std::make_shared<Port>();
    const uint32_t serial = h.process.addHandle(device);
    const uint32_t other = h.call(kKernel, "CreateIoCompletionPort", {serial, 0, 11, 0});
    CHECK(other && other != port);
    CHECK(h.call(kKernel, "ReadFile", {serial, out, 4, 0, overlapped}) == 0 && h.process.lastError() == 997);
    CHECK(take(other) == 0);
    device->waiting = {'q', 'r'};
    CHECK(take(other) == 1 && cpu.read32(bytes) == 2 && cpu.read32(key) == 11 && cpu.read8(out) == 'q');
}

// A thread made a fiber switches to one of its own and back, each time
// going on where it left off, each with its own exception list, the
// registers kept for it; a fiber whose function returns ends the thread.
void testFibers() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.provideXpCalls();
    const uint32_t pointer = h.block(4);
    cpu.write32(pointer, h.process.provided(kKernel, "SwitchToFiber"));
    // Its data: a count, the fiber to go back to, then what it saw.
    std::vector<uint8_t> code = {
        0x8b, 0x4c, 0x24, 0x04,             // mov ecx, [esp + 4]
        0xff, 0x01,                         // inc dword [ecx]
        0x64, 0xa1, 0x00, 0x00, 0x00, 0x00, // mov eax, fs:[0]
        0x89, 0x41, 0x08,                   // mov [ecx + 8], eax
        0x64, 0xa1, 0x10, 0x00, 0x00, 0x00, // mov eax, fs:[0x10]
        0x89, 0x41, 0x0c,                   // mov [ecx + 12], eax
        0xbb, 0x99, 0x99, 0x00, 0x00,       // mov ebx, 0x9999
        0xff, 0x71, 0x04,                   // push dword [ecx + 4]
        0xff, 0x15,                         // call [pointer]
    };
    for (int i = 0; i < 4; ++i)
        code.push_back(uint8_t(pointer >> (8 * i)));
    code.push_back(0xeb); // jmp to the start
    code.push_back(uint8_t(-int(code.size() + 1)));
    const uint32_t function = h.block(uint32_t(code.size()));
    for (size_t i = 0; i < code.size(); ++i)
        cpu.write8(function + uint32_t(i), code[i]);

    const uint32_t main = h.call(kKernel, "ConvertThreadToFiber", {0x77});
    CHECK(main && cpu.read32(main) == 0x77 && cpu.read32(cpu.fsBase + 0x10) == main);
    CHECK(h.call(kKernel, "ConvertThreadToFiber", {0}) == 0 && h.process.lastError() == 1280);
    const uint32_t data = h.block(16);
    cpu.write32(data + 4, main);
    const uint32_t f = h.call(kKernel, "CreateFiber", {0, function, data});
    CHECK(f && cpu.read32(f) == data);
    cpu.write32(cpu.fsBase, 0x1111);
    for (uint32_t pass = 1; pass <= 3; ++pass) {
        cpu.reg[x86::Cpu::EBX] = 0x5555;
        h.call(kKernel, "SwitchToFiber", {f});
        CHECK(cpu.read32(data) == pass && cpu.read32(data + 8) == 0xffffffffu && cpu.read32(data + 12) == f);
        CHECK(cpu.read32(cpu.fsBase) == 0x1111 && cpu.read32(cpu.fsBase + 0x10) == main);
        CHECK(cpu.reg[x86::Cpu::EBX] == 0x5555);
    }
    h.call(kKernel, "DeleteFiber", {f});
    CHECK(h.call(kKernel, "ConvertFiberToThread", {}) == 1 && cpu.read32(cpu.fsBase + 0x10) == 0);
    CHECK(h.call(kKernel, "ConvertFiberToThread", {}) == 0);

    // A fiber's function returning ends its thread through ExitThread:
    // here the main one, which `run` gives as the reason it stopped.
    Harness r;
    bool after = false;
    const uint32_t returns = r.block(4);
    r.cpu.write8(returns, 0xc2); // ret 4
    r.cpu.write8(returns + 1, 4);
    const std::string stopped = runProgram(r, [&] {
        r.call(kKernel, "ConvertThreadToFiber", {0});
        const uint32_t done = r.call(kKernel, "CreateFiber", {0x10000, returns, 0});
        uint32_t ignored = 0;
        CHECK(r.cpu.call(r.process.provided(kKernel, "SwitchToFiber"), {done}, ignored));
        after = true;
    });
    CHECK(!after && stopped.find("ExitThread") != std::string::npos);
}

// What Visual C++ 2005 puts in a program it builds, as its RT_MANIFEST.
const char *const kManifest = R"(<?xml version='1.0' encoding='UTF-8' standalone='yes'?>
<assembly xmlns='urn:schemas-microsoft-com:asm.v1' manifestVersion='1.0'>
  <dependency>
    <dependentAssembly>
      <assemblyIdentity type='win32' name='Microsoft.VC80.CRT' version='8.0.50727.762'
        processorArchitecture='x86' publicKeyToken='1fc8b3b9a1e18e3b' />
    </dependentAssembly>
  </dependency>
  <dependency><dependentAssembly><asmv1:assemblyIdentity name="Microsoft.Windows.Common-Controls" version="6.0.0.0"/></dependentAssembly></dependency>
</assembly>
)";

// A manifest's dependencies; contexts made from a file and from a module's
// resource, activated and deactivated in turn on the thread, counted, and
// asked about; none redirects a name.
void testActivationContexts(const std::filesystem::path &tmp) {
    std::vector<x86::ManifestDependency> found;
    CHECK(x86::manifestDependencies(kManifest, found) && found.size() == 2);
    CHECK(found.size() == 2 && found[0].name == "Microsoft.VC80.CRT" && found[0].version == "8.0.50727.762");
    CHECK(found.size() == 2 && found[1].name == "Microsoft.Windows.Common-Controls");
    CHECK(!x86::manifestDependencies("<notes>none</notes>", found) && found.empty());

    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    std::ofstream(tmp / "game.exe.manifest") << kManifest;
    std::ofstream(tmp / "broken.manifest") << "not one";
    Harness h;
    x86::Cpu &cpu = h.cpu;
    x86::Win32Process::Drive drive;
    drive.root = tmp;
    h.process.addDrive(drive);
    h.process.setCurrentFolder("C:\\");
    h.process.provideXpCalls();
    test::TestPe pe;
    pe.exportName = "dialogs.dll";
    pe.version.assign(kManifest, kManifest + std::string(kManifest).size());
    pe.versionType = 24;
    const x86::Win32Process::Module *module = nullptr;
    CHECK(!h.process.load("dialogs.dll", test::writePe(pe), module) && module);

    const auto info = [&](uint32_t flags, uint32_t source, uint32_t resource, uint32_t hmodule) {
        const uint32_t at = h.block(32);
        cpu.write32(at, 32);
        cpu.write32(at + 4, flags);
        cpu.write32(at + 8, source);
        cpu.write32(at + 20, resource);
        cpu.write32(at + 28, hmodule);
        return at;
    };
    const uint32_t fromFile = h.call(kKernel, "CreateActCtxA", {info(0, h.text("C:\\game.exe.manifest"), 0, 0)});
    CHECK(fromFile != kNone);
    CHECK(h.call(kKernel, "CreateActCtxW", {info(0, h.wide("C:\\broken.manifest"), 0, 0)}) == kNone);
    CHECK(h.process.lastError() == 14001);
    CHECK(h.call(kKernel, "CreateActCtxA", {info(0, h.text("C:\\none.manifest"), 0, 0)}) == kNone);
    CHECK(h.process.lastError() == 2);
    const uint32_t fromModule = h.call(kKernel, "CreateActCtxW", {info(0x88, 0, 1, module ? module->base : 0)});
    CHECK(fromModule != kNone && fromModule != fromFile);
    CHECK(h.call(kKernel, "CreateActCtxA", {info(0x08, h.text("C:\\x\\dialogs.dll"), 1, 0)}) != kNone);
    CHECK(h.call(kKernel, "CreateActCtxA", {info(0x88, 0, 2, module ? module->base : 0)}) == kNone);
    CHECK(h.process.lastError() == 1813);

    const uint32_t current = h.block(4);
    CHECK(h.call(kKernel, "GetCurrentActCtx", {current}) == 1 && cpu.read32(current) == 0);
    const uint32_t first = h.block(4);
    const uint32_t second = h.block(4);
    CHECK(h.call(kKernel, "ActivateActCtx", {fromFile, first}) == 1);
    CHECK(h.call(kKernel, "ActivateActCtx", {fromModule, second}) == 1);
    CHECK(cpu.read32(first) != cpu.read32(second));
    CHECK(h.call(kKernel, "GetCurrentActCtx", {current}) == 1 && cpu.read32(current) == fromModule);
    h.call(kKernel, "ReleaseActCtx", {fromModule});
    const uint32_t basic = h.block(8);
    const uint32_t needed = h.block(4);
    CHECK(h.call(kKernel, "QueryActCtxW", {4, 0, 0, 1, basic, 8, needed}) == 1 && cpu.read32(basic) == fromModule);
    CHECK(h.call(kKernel, "QueryActCtxW", {0, fromFile, 0, 1, basic, 4, needed}) == 0 && cpu.read32(needed) == 8);
    CHECK(h.call(kKernel, "QueryActCtxW", {0, fromFile, 0, 3, basic, 8, needed}) == 0);
    CHECK(h.call(kKernel, "FindActCtxSectionStringA", {0, 0, 2, h.text("msvcr80.dll"), h.block(64)}) == 0);
    CHECK(h.process.lastError() == 14007);
    CHECK(h.call(kKernel, "DeactivateActCtx", {0, cpu.read32(second)}) == 1);
    CHECK(h.call(kKernel, "GetCurrentActCtx", {current}) == 1 && cpu.read32(current) == fromFile);
    h.call(kKernel, "ReleaseActCtx", {fromFile});

    // One further down goes, with those above it, only when forced.
    CHECK(h.call(kKernel, "ActivateActCtx", {fromModule, second}) == 1);
    uint32_t r = 0;
    CHECK(cpu.call(h.process.provided(kKernel, "DeactivateActCtx"), {0, cpu.read32(first)}, r));
    Harness forced;
    forced.process.provideXpCalls();
    const uint32_t context = forced.block(4);
    const uint32_t cookies = forced.block(8);
    const uint32_t made = forced.call(kKernel, "CreateActCtxA", {0});
    CHECK(made == kNone && forced.process.lastError() == 87);
    forced.call(kKernel, "ActivateActCtx", {0, cookies});
    forced.call(kKernel, "ActivateActCtx", {0, cookies + 4});
    CHECK(forced.call(kKernel, "DeactivateActCtx", {1, forced.cpu.read32(cookies)}) == 1);
    CHECK(forced.call(kKernel, "GetCurrentActCtx", {context}) == 1 && forced.cpu.read32(context) == 0);
}

// A game's COM server: its DLL's DllRegisterServer writes its class in
// the registry, and CoCreateInstance then has the DLL's factory make it.
// Each export of the DLL jumps into a native of the test's.
struct Server {
    x86::ComInterface factory{
        "IClassFactory",
        "{00000001-0000-0000-c000-000000000046}",
        {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}, {"CreateInstance", 3}, {"LockServer", 1}}};
    x86::ComInterface thing{"IThing",
                            "{8f0e4c39-6b52-4d0a-9c1e-2a7d5b3e9f10}",
                            {{"QueryInterface", 2}, {"AddRef", 0}, {"Release", 0}, {"Value", 1}}};
    struct Thing : x86::ComObject {
        Server &s;
        explicit Thing(Server &server) : s(server) {}
        const x86::ComInterface *query(const std::string &iid) override {
            return iid == s.thing.iid ? &s.thing : nullptr;
        }
        std::optional<uint32_t> invoke(const x86::ComInterface &, int, x86::Cpu &c) override {
            c.write32(c.arg(1), 42);
            return 0u;
        }
    };
    struct Factory : x86::ComObject {
        Server &s;
        explicit Factory(Server &server) : s(server) {}
        const x86::ComInterface *query(const std::string &iid) override {
            return iid == s.factory.iid ? &s.factory : nullptr;
        }
        std::optional<uint32_t> invoke(const x86::ComInterface &, int index, x86::Cpu &c) override {
            if (index == 4) // LockServer
                return 0u;
            if (c.arg(1)) // CreateInstance(outer, iid, out): no aggregation
                return 0x80040110u;
            ++s.made;
            c.write32(c.arg(3), s.host.hand(std::make_shared<Thing>(s), s.thing));
            return 0u;
        }
    };
    x86::ComHost host;
    std::shared_ptr<Factory> factoryObject;
    int made = 0;
    explicit Server(x86::Win32Process &p) : host(p), factoryObject(std::make_shared<Factory>(*this)) {
        host.define(factory);
        host.define(thing);
    }
};

void testComServers(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    constexpr const char *kClass = "{5d2b6c1e-0a4f-4e3b-8d6c-1f2e3a4b5c6d}";
    constexpr const char *kKey = "HKEY_CLASSES_ROOT\\CLSID\\{5d2b6c1e-0a4f-4e3b-8d6c-1f2e3a4b5c6d}\\InprocServer32";
    Harness h;
    x86::Cpu &cpu = h.cpu;
    x86::Win32Process::Drive drive;
    drive.root = tmp;
    h.process.addDrive(drive);
    Server server(h.process);
    const uint32_t getClass = cpu.addNative("DllGetClassObject", [&](x86::Cpu &c) {
        if (x86::ComHost::guid(c, c.arg(0)) != kClass) {
            c.reg[x86::Cpu::EAX] = 0x80040111u; // CLASS_E_CLASSNOTAVAILABLE
            return 12u;
        }
        ++server.factoryObject->refs;
        c.write32(c.arg(2), server.host.pointer(server.factoryObject, server.factory));
        c.reg[x86::Cpu::EAX] = 0;
        return 12u;
    });
    const uint32_t registerIt = cpu.addNative("DllRegisterServer", [&](x86::Cpu &c) {
        h.process.setRegistryString(kKey, "", "C:\\server.dll");
        h.process.setRegistryString("HKEY_CLASSES_ROOT\\Game.Thing\\CLSID", "", kClass);
        c.reg[x86::Cpu::EAX] = 0;
        return 0u;
    });
    test::TestPe pe;
    pe.exportName = "server.dll";
    for (const uint32_t to : {getClass, registerIt}) { // mov eax, the native; jmp eax
        pe.code.push_back(0xb8);
        for (int i = 0; i < 4; ++i)
            pe.code.push_back(uint8_t(to >> (8 * i)));
        pe.code.push_back(0xff);
        pe.code.push_back(0xe0);
    }
    pe.exports = {{"DllGetClassObject", 1, 0, ""}, {"DllRegisterServer", 2, 7, ""}};
    // The calls given only to what imports them, as a game's DLL does.
    pe.imports = {{"ole32.dll", {"CoGetClassObject", "CLSIDFromProgID"}}};
    const std::vector<uint8_t> dll = test::writePe(pe);
    std::ofstream(tmp / "server.dll", std::ios::binary)
        .write(reinterpret_cast<const char *>(dll.data()), std::streamsize(dll.size()));

    const uint32_t clsid = h.block(16);
    const uint32_t iid = h.block(16);
    x86::ComHost::writeGuid(cpu, clsid, kClass);
    x86::ComHost::writeGuid(cpu, iid, server.thing.iid);
    const uint32_t out = h.block(4);
    const auto create = [&] { return h.call("ole32.dll", "CoCreateInstance", {clsid, 0, 1, iid, out}); };
    // Without the XP calls, the registry isn't looked in.
    h.process.setRegistryString(kKey, "", "C:\\server.dll");
    CHECK(create() == 0x80040154u);
    h.process.provideXpCalls();
    h.process.setRegistryString(kKey, "", "C:\\none.dll");
    CHECK(create() == 0x800401f8u && cpu.read32(out) == 0);
    CHECK(h.process.registerServer("C:\\none.dll")); // fails: not there
    CHECK(!h.process.registerServer("C:\\server.dll"));
    CHECK(create() == 0 && server.made == 1);
    const uint32_t value = h.block(4);
    const uint32_t thing = cpu.read32(out);
    uint32_t r = 0;
    CHECK(!cpu.call(cpu.read32(cpu.read32(thing) + 12), {thing, value}, r) && cpu.read32(value) == 42);
    CHECK(server.factoryObject->refs == 1); // the factory released once it made it

    std::map<std::string, uint32_t> imported;
    if (const auto *m = h.process.module("server.dll"))
        for (const auto &f : m->image.imports[0].functions)
            imported[f.name] = cpu.read32(m->base + f.iatRva);
    const auto ole = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(imported[name] && !cpu.call(imported[name], args, r));
        return r;
    };
    const uint32_t named = h.block(16);
    CHECK(ole("CLSIDFromProgID", {h.wide("Game.Thing"), named}) == 0);
    CHECK(x86::ComHost::guid(cpu, named) == kClass);
    CHECK(ole("CLSIDFromProgID", {h.wide("Game.None"), named}) == 0x800401f3u);
    const uint32_t factoryIid = h.block(16);
    x86::ComHost::writeGuid(cpu, factoryIid, server.factory.iid);
    CHECK(ole("CoGetClassObject", {clsid, 1, 0, factoryIid, out}) == 0);
    CHECK(server.host.object(cpu.read32(out)) == server.factoryObject.get());
    CHECK(ole("CoGetClassObject", {clsid, 4, 0, factoryIid, out}) == 0x80040154u);
    CHECK(h.call("ole32.dll", "CoCreateInstance", {clsid, 0x1234, 1, iid, out}) == 0x80040110u);
    x86::ComHost::writeGuid(cpu, clsid, "{00000000-1111-2222-3333-444444444444}");
    CHECK(create() == 0x80040154u);
}

// TrueType text: a face Reluva has a TrueType font for is measured and
// drawn in it; any other in the bitmap font, as without the XP calls.
void testTrueTypeText(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    std::filesystem::create_directories(tmp);
    std::filesystem::copy_file(RELUVA_SOURCE_DIR "/third_party/liberation/LiberationSerif-Regular.ttf",
                               tmp / "serif.ttf");
    Harness h;
    x86::Cpu &cpu = h.cpu;
    x86::Win32Process::Drive drive;
    drive.root = tmp;
    h.process.addDrive(drive);
    // A 32-bit bitmap, 0x00rrggbb as a DIB's, white.
    constexpr int kWidth = 64;
    constexpr int kHeight = 32;
    x86::Win32Process::GdiBitmap bitmap;
    bitmap.memory = h.block(kWidth * kHeight * 4);
    bitmap.width = kWidth;
    bitmap.height = kHeight;
    bitmap.pitch = kWidth * 4;
    bitmap.bits = 32;
    bitmap.pixelOf = [](uint32_t c) { return (c & 0xff) << 16 | (c & 0xff00) | (c >> 16 & 0xff); };
    bitmap.colorOf = [](uint32_t p) { return (p & 0xff) << 16 | (p & 0xff00) | (p >> 16 & 0xff); };
    const uint32_t dc = h.process.createDeviceContext(bitmap);
    const auto clear = [&] {
        for (uint32_t i = 0; i < kWidth * kHeight; ++i)
            cpu.write32(bitmap.memory + 4 * i, 0xffffff);
    };
    const char *g = "GDI32.dll";
    const auto font = [&](int height, const char *face, uint32_t quality = 0, uint32_t weight = 400) {
        const uint32_t f =
            h.call(g, "CreateFontA", {uint32_t(height), 0, 0, 0, weight, 0, 0, 0, 0, 0, 0, quality, 0, h.text(face)});
        h.call(g, "SelectObject", {dc, f});
        return f;
    };
    const uint32_t size = h.block(8);
    const auto width = [&](const std::string &s) {
        CHECK(h.call(g, "GetTextExtentPoint32A", {dc, h.text(s), uint32_t(s.size()), size}) == 1);
        return int(cpu.read32(size));
    };
    const auto height = [&] { return int(cpu.read32(size + 4)); };
    // The colours drawn, and how many pixels are ink.
    const auto drawn = [&](const std::string &s, std::set<uint32_t> &colors) {
        clear();
        h.call(g, "TextOutA", {dc, 2, 2, h.text(s), uint32_t(s.size())});
        int ink = 0;
        for (uint32_t i = 0; i < kWidth * kHeight; ++i) {
            const uint32_t p = cpu.read32(bitmap.memory + 4 * i);
            colors.insert(p);
            ink += p == 0;
        }
        return ink;
    };
    h.call(g, "SetTextColor", {dc, 0});
    h.call(g, "SetBkColor", {dc, 0xffffff});
    h.call(g, "SetBkMode", {dc, 1}); // transparent

    // Without the XP calls, Arial is the bitmap font: every letter as wide.
    font(-16, "Arial");
    const int fixed = width("i");
    CHECK(fixed > 0 && width("m") == fixed && width("im") == 2 * fixed);

    h.process.provideXpCalls();
    // Arial at 16 pixels to the em: Liberation Sans, 18 pixels high as
    // Windows makes Arial at 12 points, its letters as wide as their own.
    font(-16, "Arial");
    CHECK(width("i") < width("m") && width("im") == width("i") + width("m"));
    CHECK(height() == 18);
    std::set<uint32_t> sharp;
    CHECK(drawn("Hi", sharp) > 10 && sharp == (std::set<uint32_t>{0, 0xffffff}));
    // Smoothed, the edges are grey.
    font(-16, "Arial", 4);
    std::set<uint32_t> smooth;
    CHECK(drawn("Hi", smooth) > 5 && smooth.size() > 2);
    // Bold from 600, wider.
    font(-16, "Arial");
    const int regular = width("Bold");
    font(-16, "Helvetica", 0, 700);
    CHECK(width("Bold") > regular);
    // A positive height is the cell's.
    font(30, "Times New Roman");
    CHECK(width("T") > 0 && height() == 30);
    // A face there's no TrueType font for is the bitmap one.
    font(-16, "Courier New");
    CHECK(width("i") == width("m"));

    // The program's own font, added from its file and taken away.
    test::TestPe pe;
    pe.dll = false;
    pe.base = 0x400000;
    pe.imports = {{g, {"AddFontResourceA", "RemoveFontResourceA"}}};
    const x86::Win32Process::Module *program = nullptr;
    CHECK(!h.process.load("game.exe", test::writePe(pe), program) && program);
    std::map<std::string, uint32_t> imported;
    for (const auto &f : program->image.imports[0].functions)
        imported[f.name] = cpu.read32(program->base + f.iatRva);
    const auto gdi = [&](const char *name, const std::string &path) {
        uint32_t r = 0;
        CHECK(imported[name] && !cpu.call(imported[name], {h.text(path)}, r));
        return r;
    };
    font(-16, "Liberation Serif");
    CHECK(width("i") == width("m"));
    CHECK(gdi("AddFontResourceA", "C:\\serif.ttf") == 1 && gdi("AddFontResourceA", "C:\\none.ttf") == 0);
    CHECK(width("i") < width("m"));
    CHECK(gdi("RemoveFontResourceA", "C:\\SERIF.TTF") == 1 && gdi("RemoveFontResourceA", "C:\\serif.ttf") == 0);
    CHECK(width("i") == width("m"));
}

// The era's GDI measures TrueType fonts the same way.
void testTrueTypeMetrics() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.useEraGdi();
    h.process.provideXpCalls();
    const char *g = "GDI32.dll";
    const uint32_t dc = h.call(g, "CreateCompatibleDC", {0});
    const uint32_t logfont = h.block(60);
    cpu.write32(logfont, uint32_t(-16));
    cpu.write32(logfont + 16, 400);
    cpu.writeString(logfont + 28, "Arial", 32);
    h.call(g, "SelectObject", {dc, h.call(g, "CreateFontIndirectA", {logfont})});
    const uint32_t metrics = h.block(56);
    CHECK(h.call(g, "GetTextMetricsA", {dc, metrics}) == 1);
    const uint32_t tmHeight = cpu.read32(metrics);
    CHECK(tmHeight == 18 && cpu.read32(metrics + 4) + cpu.read32(metrics + 8) == tmHeight);
    CHECK(cpu.read32(metrics + 12) == 2); // the leading inside: the cell less the em
    CHECK((cpu.read8(metrics + 51) & 0x07) == 0x07 && cpu.read32(metrics + 28) == 400);
    const uint32_t widths = h.block(4 * 26);
    CHECK(h.call(g, "GetCharWidthA", {dc, 'a', 'z', widths}) == 1);
    CHECK(cpu.read32(widths + 4 * ('i' - 'a')) < cpu.read32(widths + 4 * ('m' - 'a')));
    // DrawText's rectangle for the text is as wide as the text.
    const uint32_t size = h.block(8);
    CHECK(h.call(g, "GetTextExtentPoint32A", {dc, h.text("Wrap"), 4, size}) == 1);
    const uint32_t rect = h.block(16);
    cpu.write32(rect + 8, 200);
    cpu.write32(rect + 12, 100);
    CHECK(h.call("USER32.dll", "DrawTextA", {dc, h.text("Wrap"), 4, rect, 0x400}) == tmHeight);
    CHECK(cpu.read32(rect + 8) == cpu.read32(size) && cpu.read32(rect + 12) == tmHeight);
    // Broken at words: two lines, in a box narrower than both words.
    cpu.write32(rect + 8, cpu.read32(size) + 4);
    CHECK(h.call("USER32.dll", "DrawTextA", {dc, h.text("Wrap Wrap"), 9, rect, 0x410}) == 2 * tmHeight);
}

// Programs a program starts: found as CreateProcess finds them, run when
// waited for or asked about, else left for the engine; and ShellExecute.
void testStartingPrograms(const std::filesystem::path &tmp) {
    std::filesystem::remove_all(tmp);
    for (const char *file : {"GAME.EXE", "Program Files/Sub Dir/RUN.EXE", "SETUP.EXE", "README.TXT"}) {
        std::filesystem::create_directories((tmp / file).parent_path());
        std::ofstream(tmp / file) << "x";
    }
    Harness h;
    x86::Cpu &cpu = h.cpu;
    x86::Win32Process::Drive drive;
    drive.root = tmp;
    h.process.addDrive(drive);
    h.process.setProgram("LAUNCH.EXE", "C:\\");
    const char *k = "KERNEL32.dll";
    const uint32_t info = h.block(16);
    const uint32_t startup = h.block(68);
    const auto create = [&](const std::string &line, const std::string &application = "") {
        cpu.write32(info, 0);
        return h.call(k, "CreateProcessA",
                      {application.empty() ? 0 : h.text(application), h.text(line), 0, 0, 0, 0, 0, 0, startup, info});
    };
    // Without the engine's runProgram, nothing is found to run.
    CHECK(create("GAME") == 0 && h.call(k, "GetLastError", {}) == 2);
    CHECK(h.call(k, "WinExec", {h.text("GAME"), 1}) == 2);

    std::vector<x86::Win32Process::ProgramStart> ran;
    h.process.runProgram = [&](const x86::Win32Process::ProgramStart &s, uint32_t &code) {
        ran.push_back(s);
        code = 40 + uint32_t(ran.size());
        return Error::success();
    };
    // Found in the program's folder, ".exe" added; not run till waited for.
    CHECK(create("GAME -fast") == 1 && cpu.read32(info) && cpu.read32(info + 4) && ran.empty());
    const uint32_t process = cpu.read32(info);
    const uint32_t thread = cpu.read32(info + 4);
    CHECK(h.call(k, "WaitForSingleObject", {thread, 0xffffffffu}) == 0 && ran.size() == 1);
    // ".exe" is added to the name as it was given; the drive finds it so.
    CHECK(ran[0].program == "C:\\GAME.exe" && ran[0].commandLine == "GAME -fast" && ran[0].folder == "C:\\");
    const uint32_t code = h.block(4);
    CHECK(h.call(k, "GetExitCodeProcess", {process, code}) == 1 && cpu.read32(code) == 41);
    CHECK(h.call(k, "WaitForSingleObject", {process, 0}) == 0 && ran.size() == 1); // run once
    CHECK(h.call(k, "CloseHandle", {process}) == 1 && h.call(k, "CloseHandle", {thread}) == 1);
    // Unquoted, a path with spaces is tried to each space in turn.
    CHECK(create("C:\\Program Files\\Sub Dir\\RUN.EXE /x") == 1);
    CHECK(h.call(k, "GetExitCodeProcess", {cpu.read32(info), code}) == 1 && ran.size() == 2);
    CHECK(ran[1].program == "C:\\Program Files\\Sub Dir\\RUN.EXE");
    // Quoted, and by the application's name; not there.
    CHECK(create("\"C:\\Program Files\\Sub Dir\\RUN.EXE\"") == 1);
    CHECK(create("whatever", "C:\\SETUP.EXE") == 1);
    CHECK(create("NONE.EXE") == 0 && h.call(k, "GetLastError", {}) == 2);
    CHECK(create("whatever", "SETUP") == 0); // an application's name gets no ".exe"
    // TerminateProcess on one ends it unrun, not this process.
    CHECK(create("SETUP") == 1);
    CHECK(h.call(k, "TerminateProcess", {cpu.read32(info), 3}) == 1);
    CHECK(h.call(k, "GetExitCodeProcess", {cpu.read32(info), code}) == 1 && cpu.read32(code) == 3);
    CHECK(h.call(k, "WinExec", {h.text("GAME.EXE"), 1}) == 33);
    // What wasn't waited for is the engine's to run, in order, once.
    const auto after = h.process.programsToRun();
    CHECK(after.size() == 3 && after[0].commandLine == "\"C:\\Program Files\\Sub Dir\\RUN.EXE\"");
    CHECK(after[1].program == "C:\\SETUP.EXE" && after[1].commandLine == "whatever");
    CHECK(after[2].commandLine == "GAME.EXE" && h.process.programsToRun().empty() && ran.size() == 2);

    // ShellExecute, imported as a program imports it.
    h.process.provideXpCalls();
    test::TestPe pe;
    pe.dll = false;
    pe.base = 0x400000;
    pe.imports = {{"SHELL32.dll", {"ShellExecuteA", "ShellExecuteExA"}}};
    const x86::Win32Process::Module *program = nullptr;
    CHECK(!h.process.load("launch.exe", test::writePe(pe), program) && program);
    std::map<std::string, uint32_t> imported;
    for (const auto &f : program->image.imports[0].functions)
        imported[f.name] = cpu.read32(program->base + f.iatRva);
    const auto shell = [&](const char *verb, const std::string &file, const char *parameters = nullptr) {
        uint32_t r = 0;
        CHECK(!cpu.call(imported["ShellExecuteA"],
                        {0, verb ? h.text(verb) : 0, h.text(file), parameters ? h.text(parameters) : 0, 0, 1}, r));
        return r;
    };
    CHECK(shell("open", "SETUP.EXE", "-quiet") == 42);
    const auto started = h.process.programsToRun();
    CHECK(started.size() == 1 && started[0].commandLine == "\"C:\\SETUP.EXE\" -quiet");
    CHECK(shell(nullptr, "NONE.EXE") == 2 && shell("print", "SETUP.EXE") == 31);
    // What isn't a program: the engine's to open, if it can.
    CHECK(shell("open", "http://example.com/") == 31 && shell("open", "README.TXT") == 31);
    CHECK(shell("open", "MISSING.TXT") == 2);
    std::vector<std::string> opened;
    h.process.openDocument = [&](const std::string &what) {
        opened.push_back(what);
        return true;
    };
    CHECK(shell("open", "http://example.com/") == 42 && shell(nullptr, "README.TXT") == 42);
    CHECK(opened == (std::vector<std::string>{"http://example.com/", "C:\\README.TXT"}));
    // ShellExecuteEx, keeping the process to wait for.
    const uint32_t ex = h.block(60);
    cpu.write32(ex, 60);
    cpu.write32(ex + 4, 0x40); // SEE_MASK_NOCLOSEPROCESS
    cpu.write32(ex + 16, h.text("GAME"));
    uint32_t r = 0;
    CHECK(!cpu.call(imported["ShellExecuteExA"], {ex}, r) && r == 1 && cpu.read32(ex + 32) == 42);
    CHECK(h.call(k, "WaitForSingleObject", {cpu.read32(ex + 56), 0xffffffffu}) == 0 && ran.size() == 3);
    cpu.write32(ex + 16, h.text("http://example.com/"));
    h.process.openDocument = nullptr;
    CHECK(!cpu.call(imported["ShellExecuteExA"], {ex}, r) && r == 0 && cpu.read32(ex + 32) == 31);
    CHECK(h.call(k, "GetLastError", {}) == 1155); // ERROR_NO_ASSOCIATION

    // The registry a program started shares, and leaves.
    h.process.setRegistryString("HKEY_CURRENT_USER\\Software\\Game", "Level", "3");
    const auto state = h.process.registryState();
    x86::Cpu other{4u << 20};
    x86::Win32Process started2{other};
    started2.setRegistry(*state);
    CHECK(started2.registryValue("HKEY_CURRENT_USER\\Software\\Game", "Level"));
}

// Raw input: the mouse and keyboard registered, their input as WM_INPUT
// and RAWINPUT, read one at a time or as a buffer, and their legacy
// messages kept back when asked.
void testRawInput() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.provideXpCalls();
    const char *u = "USER32.dll";
    test::TestPe pe;
    pe.dll = false;
    pe.base = 0x400000;
    pe.imports = {{u,
                   {"RegisterRawInputDevices", "GetRegisteredRawInputDevices", "GetRawInputData", "GetRawInputBuffer",
                    "GetRawInputDeviceList", "GetRawInputDeviceInfoA", "DefRawInputProc"}}};
    const x86::Win32Process::Module *program = nullptr;
    CHECK(!h.process.load("game.exe", test::writePe(pe), program) && program);
    std::map<std::string, uint32_t> imported;
    for (const auto &f : program->image.imports[0].functions)
        imported[f.name] = cpu.read32(program->base + f.iatRva);
    const auto raw = [&](const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(imported[name] && !cpu.call(imported[name], args, r));
        return r;
    };
    CHECK(h.process.registerWindowClass("Raw", h.process.provided(u, "DefWindowProcA")));
    const uint32_t window =
        h.call(u, "CreateWindowExA", {0, h.text("Raw"), h.text("Raw"), 0x90000000u, 0, 0, 640, 480, 0, 0, 0, 0});
    CHECK(window != 0);
    const uint32_t msg = h.block(28);
    // The messages waiting, by kind, taken.
    const auto messages = [&] {
        std::vector<std::pair<uint32_t, uint32_t>> out; // message, lParam
        while (h.call(u, "PeekMessageA", {msg, 0, 0, 0, 1}))
            out.emplace_back(cpu.read32(msg + 4), cpu.read32(msg + 12));
        return out;
    };
    messages();
    const uint32_t size = h.block(4);
    const uint32_t data = h.block(256);

    // Nothing comes as WM_INPUT till a device is registered.
    h.process.mouseMoveTo(10, 10);
    for (const auto &[m, l] : messages())
        CHECK(m != 0xff);
    // RAWINPUTDEVICE: the mouse (page 1, usage 2), the keyboard (6) with
    // RIDEV_NOLEGACY; one of the wrong size or usage is refused.
    const uint32_t devices = h.block(24);
    cpu.write16(devices, 1);
    cpu.write16(devices + 2, 2);
    cpu.write16(devices + 12, 1);
    cpu.write16(devices + 14, 6);
    cpu.write32(devices + 16, 0x30);
    CHECK(raw("RegisterRawInputDevices", {devices, 2, 8}) == 0);
    cpu.write16(devices + 14, 4);
    CHECK(raw("RegisterRawInputDevices", {devices, 2, 12}) == 0);
    cpu.write16(devices + 14, 6);
    CHECK(raw("RegisterRawInputDevices", {devices, 2, 12}) == 1);
    cpu.write32(size, 4);
    const uint32_t listed = h.block(48);
    CHECK(raw("GetRegisteredRawInputDevices", {listed, size, 12}) == 2 && cpu.read16(listed + 14) == 6 &&
          cpu.read32(listed + 16) == 0x30);

    // The mouse moved: WM_INPUT, and the legacy WM_MOUSEMOVE still.
    h.process.mouseMoveTo(15, 7);
    auto got = messages();
    uint32_t input = 0;
    bool moved = false;
    for (const auto &[m, l] : got) {
        input = m == 0xff ? l : input;
        moved |= m == 0x200;
    }
    CHECK(input && moved);
    cpu.write32(size, 0);
    CHECK(raw("GetRawInputData", {input, 0x10000003, 0, size, 16}) == 0 && cpu.read32(size) == 40);
    cpu.write32(size, 39);
    CHECK(raw("GetRawInputData", {input, 0x10000003, data, size, 16}) == 0xffffffffu);
    cpu.write32(size, 40);
    CHECK(raw("GetRawInputData", {input, 0x10000003, data, size, 16}) == 40);
    CHECK(cpu.read32(data) == 0 && cpu.read32(data + 4) == 40); // RIM_TYPEMOUSE, its size
    CHECK(int32_t(cpu.read32(data + 28)) == 5 && int32_t(cpu.read32(data + 32)) == -3);
    CHECK(raw("GetRawInputData", {input, 0x10000005, data, size, 16}) == 16);
    CHECK(raw("GetRawInputData", {input, 0x10000003, data, size, 12}) == 0xffffffffu);
    CHECK(raw("GetRawInputData", {0x1234, 0x10000003, data, size, 16}) == 0xffffffffu);
    // A button and the wheel.
    h.process.mouseButton(1, true);
    h.process.mouseWheel(-120);
    got = messages();
    std::vector<uint32_t> inputs;
    for (const auto &[m, l] : got)
        if (m == 0xff)
            inputs.push_back(l);
    CHECK(inputs.size() == 2);
    cpu.write32(size, 64);
    CHECK(inputs.size() == 2 && raw("GetRawInputData", {inputs[0], 0x10000003, data, size, 16}) == 40);
    CHECK(cpu.read16(data + 20) == 4); // RI_MOUSE_RIGHT_BUTTON_DOWN
    CHECK(inputs.size() == 2 && raw("GetRawInputData", {inputs[1], 0x10000003, data, size, 16}) == 40);
    CHECK(cpu.read16(data + 20) == 0x400 && int16_t(cpu.read16(data + 22)) == -120);

    // A key: RAWKEYBOARD, an extended key's E0, its release's break; no
    // WM_KEYDOWN, the keyboard having no legacy messages.
    h.process.key(0x26, 0x148, true); // VK_UP
    got = messages();
    CHECK(got.size() == 1 && got[0].first == 0xff);
    cpu.write32(size, 64);
    CHECK(raw("GetRawInputData", {got[0].second, 0x10000003, data, size, 16}) == 32);
    CHECK(cpu.read32(data) == 1 && cpu.read16(data + 16) == 0x48 && cpu.read16(data + 18) == 2);
    CHECK(cpu.read16(data + 22) == 0x26 && cpu.read32(data + 24) == 0x100);
    // Read as a buffer: each 8-aligned, their WM_INPUT gone with them.
    h.process.key(0x26, 0x148, false);
    h.process.mouseMoveTo(16, 7);
    cpu.write32(size, 0);
    CHECK(raw("GetRawInputBuffer", {0, size, 16}) == 0);
    cpu.write32(size, 256);
    // All six are waiting, GetRawInputData having taken none: the mouse's
    // four, 40 bytes each, and the key's two, 32 each.
    CHECK(raw("GetRawInputBuffer", {data, size, 16}) == 6);
    CHECK(cpu.read32(data + 120) == 1 && cpu.read32(data + 184) == 0); // the key's, then the move's
    CHECK(raw("GetRawInputBuffer", {data, size, 16}) == 0);
    for (const auto &[m, l] : messages())
        CHECK(m != 0xff);

    // Removed, no more input; the devices listed and described.
    cpu.write16(devices + 2, 2);
    cpu.write32(devices + 4, 1); // RIDEV_REMOVE
    CHECK(raw("RegisterRawInputDevices", {devices, 1, 12}) == 1);
    h.process.mouseMoveTo(20, 20);
    for (const auto &[m, l] : messages())
        CHECK(m != 0xff);
    cpu.write32(size, 1);
    CHECK(raw("GetRawInputDeviceList", {data, size, 8}) == 0xffffffffu && cpu.read32(size) == 2);
    CHECK(raw("GetRawInputDeviceList", {data, size, 8}) == 2 && cpu.read32(data + 4) == 0 &&
          cpu.read32(data + 12) == 1);
    const uint32_t mouse = cpu.read32(data);
    cpu.write32(size, 0);
    CHECK(raw("GetRawInputDeviceInfoA", {mouse, 0x20000007, 0, size}) == 0 && cpu.read32(size) > 10);
    cpu.write32(size, 200);
    const uint32_t name = h.block(200);
    CHECK(raw("GetRawInputDeviceInfoA", {mouse, 0x20000007, name, size}) > 10);
    CHECK(cpu.string(name).find("{378de44c-56ef-11d1-bc8c-00a0c91405dd}") != std::string::npos);
    cpu.write32(size, 32);
    CHECK(raw("GetRawInputDeviceInfoA", {mouse, 0x2000000b, data, size}) == 32 && cpu.read32(data + 12) == 3);
    CHECK(raw("DefRawInputProc", {0, 0, 16}) == 0);
}

const test::Suite kSuite(
    "common.unit.windows_xp",
    {
        {"adding", [](const std::filesystem::path &) { testAdding(); }},
        {"process", [](const std::filesystem::path &) { testProcess(); }},
        {"text", [](const std::filesystem::path &) { testText(); }},
        {"files", [](const std::filesystem::path &tmp) { testFiles(tmp / "xp_files", false); }},
        {"files on drives", [](const std::filesystem::path &tmp) { testFiles(tmp / "xp_drives", true); }},
        {"registry", [](const std::filesystem::path &) { testRegistry(); }},
        {"windows", [](const std::filesystem::path &) { testWindows(); }},
        {"display", [](const std::filesystem::path &) { testDisplay(); }},
        {"keyboard", [](const std::filesystem::path &) { testKeyboard(); }},
        {"paths", [](const std::filesystem::path &) { testPaths(); }},
        {"threads", [](const std::filesystem::path &) { testThreads(); }},
        {"overlapped I/O and APCs", [](const std::filesystem::path &tmp) { testOverlapped(tmp / "xp_overlapped"); }},
        {"APCs on other threads", [](const std::filesystem::path &) { testApcThreads(); }},
        {"waitable timers", [](const std::filesystem::path &) { testWaitableTimers(); }},
        {"timer queues", [](const std::filesystem::path &) { testTimerQueues(); }},
        {"completion ports", [](const std::filesystem::path &tmp) { testCompletionPorts(tmp / "xp_ports"); }},
        {"fibers", [](const std::filesystem::path &) { testFibers(); }},
        {"TrueType text", [](const std::filesystem::path &tmp) { testTrueTypeText(tmp / "xp_fonts"); }},
        {"TrueType metrics", [](const std::filesystem::path &) { testTrueTypeMetrics(); }},
        {"starting programs", [](const std::filesystem::path &tmp) { testStartingPrograms(tmp / "xp_programs"); }},
        {"raw input", [](const std::filesystem::path &) { testRawInput(); }},
        {"COM servers", [](const std::filesystem::path &tmp) { testComServers(tmp / "xp_servers"); }},
        {"activation contexts", [](const std::filesystem::path &tmp) { testActivationContexts(tmp / "xp_contexts"); }},
    });

} // namespace
