// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The calls Win32Process::provideXpCalls adds to the Windows a program
// sees in the x86 emulator: the UTF-16 forms, the version, files and INI
// files, the registry, windows, the display and the keyboard, paths.
//
//   reluva-tests common.unit.windows_xp

#include "common/text.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"
#include "tests/support/test.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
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
struct Harness {
    x86::Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};
    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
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

    CHECK(h.call(kUser, "UnregisterClassA", {h.text("GameClass"), 0}) == 0 && h.process.lastError() == 1412);
    h.call(kUser, "DestroyWindow", {w});
    CHECK(h.call(kUser, "UnregisterClassW", {h.wide("GameClass"), 0}) == 1);
    CHECK(h.call(kUser, "UnregisterClassW", {h.wide("GameClass"), 0}) == 0 && h.process.lastError() == 1411);
    CHECK(h.call(kUser, "LoadImageW", {0, 32512, 2, 0, 0, 0x8000}) == h.call(kUser, "LoadCursorA", {0, 32512}));
    CHECK(h.call(kUser, "LoadImageA", {0, 101, 0, 0, 0, 0}) == 0);
}

// GetQueueStatus, and the clipboard, which is always empty.
void testQueueAndClipboard() {
    Harness h;
    h.process.provideXpCalls();
    constexpr uint32_t kPosted = 0x08; // QS_POSTMESSAGE
    constexpr uint32_t kKeys = 0x01;   // QS_KEY
    const uint32_t self = h.call(kKernel, "GetCurrentThreadId", {});
    CHECK(h.call(kUser, "GetQueueStatus", {0x1ff}) == 0);
    CHECK(h.call(kUser, "PostThreadMessageA", {self, 0x400, 1, 2}) == 1);
    // New the first time it's asked, then only there; a kind not asked for isn't told.
    CHECK(h.call(kUser, "GetQueueStatus", {kKeys}) == 0);
    CHECK(h.call(kUser, "GetQueueStatus", {kPosted}) == (kPosted << 16));
    CHECK(h.call(kUser, "PostThreadMessageA", {self, 0x401, 3, 4}) == 1);
    CHECK(h.call(kUser, "GetQueueStatus", {kPosted | kKeys}) == (kPosted << 16 | kPosted));
    CHECK(h.call(kUser, "GetQueueStatus", {kPosted}) == (kPosted << 16));
    const uint32_t message = h.block(28);
    for (int i = 0; i < 2; ++i)
        CHECK(h.call(kUser, "PeekMessageA", {message, 0, 0, 0, 1}) == 1);
    CHECK(h.call(kUser, "GetQueueStatus", {kPosted}) == 0);

    const uint32_t kText = 1; // CF_TEXT
    CHECK(h.call(kUser, "GetClipboardData", {kText}) == 0 && h.process.lastError() == 1418);
    CHECK(h.call(kUser, "CloseClipboard", {}) == 0 && h.process.lastError() == 1418);
    h.process.setLastError(0);
    CHECK(h.call(kUser, "OpenClipboard", {0}) == 1);
    CHECK(h.call(kUser, "GetClipboardData", {kText}) == 0 && h.process.lastError() == 0);
    CHECK(h.call(kUser, "CloseClipboard", {}) == 1);
    CHECK(h.call(kUser, "CloseClipboard", {}) == 0);
}

// FatalAppExitA ends the run with its message, which the engine is told,
// on the processor's turns and with host threads.
void testFatalExit() {
    {
        Harness h;
        std::string said;
        h.process.output = [&](const std::string &text) { said += text; };
        h.process.provideXpCalls();
        uint32_t r = 0;
        const Error e = h.cpu.call(h.process.provided(kKernel, "FatalAppExitA"), {0, h.text("runtime error R6025")}, r);
        CHECK(e && e.message.find("runtime error R6025") != std::string::npos);
        CHECK(said.find("runtime error R6025") != std::string::npos);
    }
    Harness h;
    h.process.useHostThreads();
    h.process.provideXpCalls();
    bool after = false;
    h.process.provideStdcall("TEST.dll", "Main", 0, [&](x86::Cpu &c) {
        uint32_t r = 0;
        // It doesn't come back.
        (void)c.call(h.process.provided(kKernel, "FatalAppExitA"), {0, h.text("out of memory")}, r);
        after = true;
        return 0u;
    });
    x86::Win32Process::Module exe;
    exe.entry = h.process.provided("TEST.dll", "Main");
    uint32_t exitCode = 0;
    const Error e = h.process.run(exe, exitCode);
    CHECK(e && e.message.find("out of memory") != std::string::npos && !after);
}

// OLEAUT32's strings, by name and by ordinal: the length in bytes before
// the text, and a NUL after it.
void testAutomation() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    constexpr const char *kAutomation = "OLEAUT32.dll";
    h.process.provideXpCalls();
    CHECK(h.process.provided(kAutomation, "#2") == h.process.provided(kAutomation, "SysAllocString"));
    CHECK(h.process.provided(kAutomation, "#6") == h.process.provided(kAutomation, "SysFreeString"));
    const uint32_t text = h.wide("Filter");
    const uint32_t string = h.call(kAutomation, "#2", {text});
    CHECK(string && string != text && cpu.read32(string - 4) == 12 && h.wideAt(string) == "Filter");
    CHECK(cpu.read16(string + 12) == 0);
    const uint32_t empty = h.call(kAutomation, "SysAllocString", {h.wide("")});
    CHECK(empty && cpu.read32(empty - 4) == 0 && cpu.read16(empty) == 0);
    CHECK(h.call(kAutomation, "SysAllocString", {0}) == 0);
    CHECK(h.process.memory().size(string - 4) != 0);
    h.call(kAutomation, "#6", {string});
    CHECK(h.process.memory().size(string - 4) == 0);
    h.call(kAutomation, "SysFreeString", {0});
    h.call(kAutomation, "SysFreeString", {empty});
}

// A DLL of no code that imports MSVCRT's ldexp by name and OLEAUT32's
// SysAllocString by ordinal (2): its import table at 0x1000, the two
// functions' addresses written at kLdexpSlot and kAllocSlot.
constexpr uint32_t kLdexpSlot = 0x10c0;
constexpr uint32_t kAllocSlot = 0x10c8;

std::vector<uint8_t> importingDll() {
    std::vector<uint8_t> f(0x400, 0);
    const auto put16 = [&](size_t at, uint32_t v) {
        f[at] = uint8_t(v);
        f[at + 1] = uint8_t(v >> 8);
    };
    const auto put32 = [&](size_t at, uint32_t v) {
        put16(at, v & 0xffff);
        put16(at + 2, v >> 16);
    };
    const auto text = [&](size_t at, const char *s) { std::memcpy(&f[at], s, std::strlen(s)); };
    f[0] = 'M';
    f[1] = 'Z';
    put32(0x3c, 0x80);
    put32(0x80, 0x00004550);
    put16(0x84, 0x14c);           // i386
    put16(0x86, 1);               // a section
    put16(0x94, 224);             // the optional header's size
    put16(0x96, 0x2102);          // a DLL, 32-bit, executable
    put16(0x98, 0x10b);           // PE32
    put32(0x98 + 28, 0x10000000); // its base
    put32(0x98 + 32, 0x1000);     // section alignment
    put32(0x98 + 36, 0x200);      // file alignment
    put32(0x98 + 56, 0x2000);     // image size
    put32(0x98 + 60, 0x200);      // headers' size
    put32(0x98 + 92, 16);         // data directories
    put32(0x98 + 96 + 8, 0x1000); // the import directory
    put32(0x98 + 96 + 8 + 4, 60);
    const size_t sec = 0x98 + 224;
    text(sec, ".idata");
    put32(sec + 8, 0x200);   // virtual size
    put32(sec + 12, 0x1000); // RVA
    put32(sec + 16, 0x200);  // raw size
    put32(sec + 20, 0x200);  // raw offset
    put32(sec + 36, 0xc0000040);
    // At file offset 0x200 + (RVA - 0x1000): two descriptors, then their
    // lookup tables, address tables, DLL names and the function's name.
    const auto at = [](uint32_t rva) { return size_t(0x200 + rva - 0x1000); };
    put32(at(0x1000), 0x1080), put32(at(0x1000 + 12), 0x1100), put32(at(0x1000 + 16), kLdexpSlot);
    put32(at(0x1014), 0x1088), put32(at(0x1014 + 12), 0x1110), put32(at(0x1014 + 16), kAllocSlot);
    put32(at(0x1080), 0x1120), put32(at(kLdexpSlot), 0x1120);
    put32(at(0x1088), 0x80000002), put32(at(kAllocSlot), 0x80000002);
    text(at(0x1100), "MSVCRT.dll");
    text(at(0x1110), "OLEAUT32.dll");
    text(at(0x1122), "ldexp");
    return f;
}

// Bound as a program imports them: ldexp, which MSVCRT's stand-in adds
// only then, and SysAllocString by ordinal.
void testImports() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    x86::addMsvcrt(h.process);
    h.process.provideXpCalls();
    CHECK(!h.process.provides("MSVCRT.dll", "ldexp"));
    const x86::Win32Process::Module *m = nullptr;
    CHECK(!h.process.load("imports.dll", importingDll(), m) && m);
    if (!m)
        return;
    CHECK(h.process.missingImports().empty());
    const uint32_t ldexp = cpu.read32(m->base + kLdexpSlot);
    CHECK(ldexp == h.process.provided("MSVCRT.dll", "ldexp"));
    const auto scaled = [&](double x, int32_t exponent) {
        uint64_t bits = 0;
        std::memcpy(&bits, &x, 8);
        uint32_t r = 0;
        CHECK(!cpu.call(ldexp, {uint32_t(bits), uint32_t(bits >> 32), uint32_t(exponent)}, r));
        return cpu.fpuPop();
    };
    const uint32_t error = h.call("MSVCRT.dll", "_errno", {});
    CHECK(scaled(0.75, 4) == 12 && scaled(-40, -3) == -5 && cpu.read32(error) == 0);
    CHECK(scaled(-1, 2000) == -HUGE_VAL && cpu.read32(error) == 34);

    const uint32_t alloc = cpu.read32(m->base + kAllocSlot);
    CHECK(alloc == h.process.provided("OLEAUT32.dll", "SysAllocString"));
    uint32_t string = 0;
    CHECK(!cpu.call(alloc, {h.wide("By number")}, string) && h.wideAt(string) == "By number");
}

// The mouse's settings, kept for each process; the work area as before.
void testMouseSettings() {
    Harness h;
    x86::Cpu &cpu = h.cpu;
    h.process.provideXpCalls();
    constexpr uint32_t kGetMouse = 0x03;
    constexpr uint32_t kSetMouse = 0x04;
    constexpr uint32_t kGetSpeed = 0x70;
    constexpr uint32_t kSetSpeed = 0x71;
    constexpr uint32_t kChangeAndTell = 3; // SPIF_UPDATEINIFILE | SPIF_SENDCHANGE
    const uint32_t three = h.block(12);
    const auto mouse = [&] {
        CHECK(h.call(kUser, "SystemParametersInfoA", {kGetMouse, 0, three, 0}) == 1);
        return std::vector<uint32_t>{cpu.read32(three), cpu.read32(three + 4), cpu.read32(three + 8)};
    };
    CHECK((mouse() == std::vector<uint32_t>{6, 10, 1}));
    // Acceleration off, as a game asks while it has the mouse.
    for (uint32_t i = 0; i < 3; ++i)
        cpu.write32(three + 4 * i, 0);
    CHECK(h.call(kUser, "SystemParametersInfoA", {kSetMouse, 0, three, kChangeAndTell}) == 1);
    cpu.write32(three, 9);
    CHECK((mouse() == std::vector<uint32_t>{0, 0, 0}));
    CHECK(h.call(kUser, "SystemParametersInfoW", {kGetMouse, 0, three, 0}) == 1 && cpu.read32(three) == 0);
    CHECK(h.call(kUser, "SystemParametersInfoA", {kGetMouse, 0, 0, 0}) == 0);

    const uint32_t speed = h.block(4);
    CHECK(h.call(kUser, "SystemParametersInfoA", {kGetSpeed, 0, speed, 0}) == 1 && cpu.read32(speed) == 10);
    CHECK(h.call(kUser, "SystemParametersInfoA", {kSetSpeed, 0, 3, kChangeAndTell}) == 1);
    CHECK(h.call(kUser, "SystemParametersInfoA", {kGetSpeed, 0, speed, 0}) == 1 && cpu.read32(speed) == 3);
    CHECK(h.call(kUser, "SystemParametersInfoA", {kSetSpeed, 0, 21, 0}) == 0 && h.process.lastError() == 87);
    CHECK(h.call(kUser, "SystemParametersInfoA", {kSetSpeed, 0, 0, 0}) == 0);
    CHECK(h.call(kUser, "SystemParametersInfoA", {kGetSpeed, 0, speed, 0}) == 1 && cpu.read32(speed) == 3);

    // SPI_GETWORKAREA, still the desktop.
    const uint32_t area = h.block(16);
    CHECK(h.call(kUser, "SystemParametersInfoA", {0x30, 0, area, 0}) == 1 &&
          cpu.read32(area + 8) == uint32_t(h.process.screenWidth));

    // Another process has its own.
    Harness other;
    other.process.provideXpCalls();
    const uint32_t its = other.block(12);
    CHECK(other.call(kUser, "SystemParametersInfoA", {kGetMouse, 0, its, 0}) == 1 && other.cpu.read32(its) == 6);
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

const test::Suite
    kSuite("common.unit.windows_xp",
           {
               {"adding", [](const std::filesystem::path &) { testAdding(); }},
               {"process", [](const std::filesystem::path &) { testProcess(); }},
               {"text", [](const std::filesystem::path &) { testText(); }},
               {"files", [](const std::filesystem::path &tmp) { testFiles(tmp / "xp_files", false); }},
               {"files on drives", [](const std::filesystem::path &tmp) { testFiles(tmp / "xp_drives", true); }},
               {"registry", [](const std::filesystem::path &) { testRegistry(); }},
               {"windows", [](const std::filesystem::path &) { testWindows(); }},
               {"queue and clipboard", [](const std::filesystem::path &) { testQueueAndClipboard(); }},
               {"fatal exit", [](const std::filesystem::path &) { testFatalExit(); }},
               {"automation", [](const std::filesystem::path &) { testAutomation(); }},
               {"imports", [](const std::filesystem::path &) { testImports(); }},
               {"mouse settings", [](const std::filesystem::path &) { testMouseSettings(); }},
               {"display", [](const std::filesystem::path &) { testDisplay(); }},
               {"keyboard", [](const std::filesystem::path &) { testKeyboard(); }},
               {"paths", [](const std::filesystem::path &) { testPaths(); }},
               {"threads", [](const std::filesystem::path &) { testThreads(); }},
           });

} // namespace
