// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The system a Windows version brings (docs/common/x86/windows.md#the-system-under-a-version):
// the registry's defaults, the shell's folders and the environment, called
// as a program calls them, and the registry kept between runs. Without a
// version there's none of it, as the engine tests' records have it: those
// answers are pinned first.
//
//   reluva-tests common.unit.windows_profile

#include "emulation/x86/cpu.h"
#include "emulation/x86/reg_file.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/windows_version.h"
#include "tests/support/test.h"

#include "common/text.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <vector>

using namespace reluva;

namespace {

using x86::Cpu;
using x86::RegFile;
using x86::RegFileKey;
using x86::RegFileValue;

constexpr const char *kKernel = "KERNEL32.dll";
constexpr const char *kAdvapi = "ADVAPI32.dll";
constexpr const char *kShell = "SHELL32.dll";
constexpr uint32_t kLocalMachine = 0x80000002u;
constexpr uint32_t kCurrentUser = 0x80000001u;
constexpr uint32_t kSomeError = 0x1234;
constexpr const char *kNtKey = "Software\\Microsoft\\Windows NT\\CurrentVersion";
constexpr const char *kWindowsKey = "Software\\Microsoft\\Windows\\CurrentVersion";
constexpr const char *kShellFolders = "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Shell Folders";

const x86::WindowsVersion &version(const char *id) {
    const x86::WindowsVersion *v = x86::findWindowsVersion(id);
    CHECK(v);
    return v ? *v : x86::windowsVersions().front();
}

struct Machine {
    Cpu cpu{16u << 20};
    x86::Win32Process process{cpu};

    uint32_t call(const char *dll, const char *name, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(process.provides(dll, name));
        CHECK(!cpu.call(process.provided(dll, name), args, r));
        return r;
    }
    uint32_t callAt(uint32_t address, const std::vector<uint32_t> &args) {
        uint32_t r = 0;
        CHECK(address != 0);
        CHECK(address && !cpu.call(address, args, r));
        return r;
    }
    uint32_t text(const std::string &s) {
        const uint32_t at = process.memory().alloc(uint32_t(s.size() + 1));
        cpu.writeString(at, s, uint32_t(s.size() + 1));
        return at;
    }
    uint32_t wide(const std::string &s) {
        const uint32_t at = process.memory().alloc(uint32_t(2 * s.size() + 2));
        for (size_t i = 0; i <= s.size(); ++i)
            cpu.write16(at + uint32_t(2 * i), i < s.size() ? uint8_t(s[i]) : 0);
        return at;
    }
    std::string wideAt(uint32_t at) const {
        std::string s;
        for (uint32_t i = 0; cpu.read16(at + 2 * i); ++i)
            s += char(cpu.read16(at + 2 * i));
        return s;
    }
    // A KERNEL32 function as GetProcAddress gives it; 0 if it doesn't.
    uint32_t found(const char *name) {
        const uint32_t kernel = call(kKernel, "LoadLibraryA", {text("kernel32.dll")});
        return call(kKernel, "GetProcAddress", {kernel, text(name)});
    }
    // RegOpenKeyExA's result, and the key in `key`.
    uint32_t open(uint32_t root, const std::string &path, uint32_t &key) {
        const uint32_t out = process.memory().alloc(4);
        const uint32_t r = call(kAdvapi, "RegOpenKeyExA", {root, text(path), 0, 0x20019, out});
        key = cpu.read32(out);
        return r;
    }
    // A value of a key under `root` as RegQueryValueExA gives it, text without its NUL.
    std::optional<std::string> value(uint32_t root, const std::string &path, const std::string &name,
                                     uint32_t *type = nullptr) {
        uint32_t key = 0;
        if (open(root, path, key))
            return std::nullopt;
        const uint32_t typeAt = process.memory().alloc(4);
        const uint32_t data = process.memory().alloc(1024);
        const uint32_t size = process.memory().alloc(4);
        cpu.write32(size, 1024);
        const uint32_t r = call(kAdvapi, "RegQueryValueExA", {key, text(name), 0, typeAt, data, size});
        call(kAdvapi, "RegCloseKey", {key});
        if (r)
            return std::nullopt;
        if (type)
            *type = cpu.read32(typeAt);
        return cpu.string(data);
    }
    std::optional<std::string> variable(const std::string &name) {
        const uint32_t out = process.memory().alloc(1024);
        process.setLastError(kSomeError);
        const uint32_t n = call(kKernel, "GetEnvironmentVariableA", {text(name), out, 1024});
        if (!n)
            return std::nullopt;
        CHECK(n == cpu.string(out).size());
        return cpu.string(out);
    }
    // The lines of GetEnvironmentStrings' block.
    std::vector<std::string> block(bool wide) {
        const uint32_t at = call(kKernel, wide ? "GetEnvironmentStringsW" : "GetEnvironmentStringsA", {});
        std::vector<std::string> lines;
        uint32_t i = at;
        while (true) {
            const std::string line = wide ? wideAt(i) : cpu.string(i);
            if (line.empty())
                break;
            lines.push_back(line);
            i += uint32_t(line.size() + 1) * (wide ? 2 : 1);
        }
        CHECK(wide ? cpu.read16(i) == 0 : cpu.read8(i) == 0);
        CHECK(call(kKernel, wide ? "FreeEnvironmentStringsW" : "FreeEnvironmentStringsA", {at}) == 1);
        return lines;
    }
    std::string shellFolder(uint32_t csidl) {
        const uint32_t list = process.memory().alloc(4);
        if (call(kShell, "SHGetSpecialFolderLocation", {0, csidl, list}))
            return {};
        const uint32_t path = process.memory().alloc(260);
        CHECK(call(kShell, "SHGetPathFromIDListA", {cpu.read32(list), path}) == 1);
        return cpu.string(path);
    }
};

// Without a version: no CurrentVersion keys, no DirectX key, an empty
// environment that's one block, GetEnvironmentVariableA failing whatever
// was set, no ExpandEnvironmentStrings, and the shell's folders as they
// were.
void testLegacy() {
    Machine m;
    m.process.setDirectXVersion("4.07.00.0700");
    uint32_t key = 0;
    CHECK(m.open(kLocalMachine, kWindowsKey, key) == 2);
    CHECK(m.open(kLocalMachine, kNtKey, key) == 2);
    CHECK(m.open(kLocalMachine, "Software\\Microsoft\\DirectX", key) == 2);
    CHECK(m.open(kCurrentUser, kShellFolders, key) == 2);
    const uint32_t a = m.call(kKernel, "GetEnvironmentStringsA", {});
    CHECK(a == m.call(kKernel, "GetEnvironmentStrings", {}) && a == m.call(kKernel, "GetEnvironmentStringsA", {}));
    CHECK(m.cpu.read8(a) == 0 && m.cpu.read8(a + 1) == 0);
    const uint32_t w = m.call(kKernel, "GetEnvironmentStringsW", {});
    CHECK(w != a && m.cpu.read16(w) == 0 && m.cpu.read16(w + 2) == 0);
    CHECK(m.call(kKernel, "FreeEnvironmentStringsA", {a}) == 1);
    CHECK(m.call(kKernel, "GetEnvironmentStringsA", {}) == a);
    for (const char *name : {"PATH", "windir", "TEMP"}) {
        CHECK(!m.variable(name));
        CHECK(m.process.lastError() == 203);
    }
    CHECK(m.call(kKernel, "SetEnvironmentVariableA", {m.text("GAME"), m.text("1")}) == 1);
    CHECK(m.call(kKernel, "SetEnvironmentVariableA", {m.text("A=B"), m.text("1")}) == 1);
    CHECK(!m.variable("GAME"));
    CHECK(m.cpu.read8(m.call(kKernel, "GetEnvironmentStringsA", {})) == 0);
    CHECK(!m.process.provides(kKernel, "ExpandEnvironmentStringsA"));
    CHECK(!m.process.provides(kKernel, "ExpandEnvironmentStringsW"));
    CHECK(m.found("ExpandEnvironmentStringsA") == 0);
    CHECK(m.shellFolder(0x05) == "C:\\Documents and Settings\\User\\My Documents");
    CHECK(m.shellFolder(0x1a) == "C:\\Documents and Settings\\User\\Application Data");
    CHECK(m.shellFolder(0x1c).empty() && m.shellFolder(0x28).empty());
    // provideXpCalls' UTF-16 forms go by the narrow ones.
    m.process.provideXpCalls();
    const uint32_t out = m.process.memory().alloc(64);
    CHECK(m.call(kKernel, "GetEnvironmentVariableW", {m.wide("PATH"), out, 32}) == 0);
    CHECK(!m.process.provides(kKernel, "ExpandEnvironmentStringsA"));
}

// Under each version, the registry's defaults say what GetVersionExA does.
void testRegistryDefaults() {
    for (const x86::WindowsVersion &v : x86::windowsVersions()) {
        Machine m;
        m.process.setWindowsVersion(&v);
        const uint32_t info = m.process.memory().alloc(148);
        m.cpu.write32(info, 148);
        CHECK(m.call(kKernel, "GetVersionExA", {info}) == 1);
        const uint32_t major = m.cpu.read32(info + 4);
        const uint32_t minor = m.cpu.read32(info + 8);
        const uint32_t build = m.cpu.read32(info + 12) & 0xffff;
        const std::string servicePack = m.cpu.string(info + 20);
        uint32_t type = 0;
        CHECK(m.value(kLocalMachine, kWindowsKey, "ProgramFilesDir", &type) == "C:\\Program Files" && type == 1);
        CHECK(m.value(kLocalMachine, kWindowsKey, "CommonFilesDir") == "C:\\Program Files\\Common Files");
        uint32_t key = 0;
        if (v.nt()) {
            CHECK(m.value(kLocalMachine, kNtKey, "CurrentVersion") ==
                  std::to_string(major) + "." + std::to_string(minor));
            CHECK(m.value(kLocalMachine, kNtKey, "CurrentBuildNumber") == std::to_string(build));
            CHECK(m.value(kLocalMachine, kNtKey, "CSDVersion") ==
                  (servicePack.empty() ? std::nullopt : std::optional(servicePack)));
            CHECK(m.value(kLocalMachine, kNtKey, "SystemRoot") == "C:\\WINDOWS");
            CHECK(!m.value(kLocalMachine, kWindowsKey, "VersionNumber"));
        } else {
            char number[32];
            std::snprintf(number, sizeof number, "%u.%02u.%u", major, minor, build);
            CHECK(m.value(kLocalMachine, kWindowsKey, "VersionNumber") == std::string(number));
            CHECK(m.open(kLocalMachine, kNtKey, key) == 2);
        }
        // The shell's folders, as SHGetSpecialFolderLocation gives them.
        CHECK(m.value(kCurrentUser, kShellFolders, "Personal") == m.shellFolder(0x05));
        CHECK(m.value(kCurrentUser, kShellFolders, "AppData") == m.shellFolder(0x1a));
        CHECK(m.value(kCurrentUser, kShellFolders, "Desktop") == m.shellFolder(0x10));
        // DirectX only once the libraries say which.
        CHECK(m.open(kLocalMachine, "Software\\Microsoft\\DirectX", key) == 2);
        m.process.setDirectXVersion("4.08.00.0400");
        CHECK(m.value(kLocalMachine, "Software\\Microsoft\\DirectX", "Version") == "4.08.00.0400");
    }
    // The product's name, and the folders, by the line and the release.
    Machine xp;
    xp.process.setWindowsVersion(&version("xpsp2"));
    CHECK(xp.value(kLocalMachine, kNtKey, "ProductName") == "Microsoft Windows XP");
    CHECK(xp.value(kLocalMachine, kNtKey, "CSDVersion") == "Service Pack 2");
    CHECK(xp.value(kCurrentUser, kShellFolders, "Personal") == "C:\\Documents and Settings\\User\\My Documents");
    CHECK(xp.value(kCurrentUser, kShellFolders, "Local AppData") ==
          "C:\\Documents and Settings\\User\\Local Settings\\Application Data");
    CHECK(xp.value(kLocalMachine, kShellFolders, "Common AppData") ==
          "C:\\Documents and Settings\\All Users\\Application Data");
    Machine nt4;
    nt4.process.setWindowsVersion(&version("nt4sp6"));
    CHECK(nt4.value(kLocalMachine, kNtKey, "ProductName") == "Microsoft Windows NT");
    CHECK(nt4.value(kCurrentUser, kShellFolders, "Personal") == "C:\\WINDOWS\\Profiles\\User\\Personal");
    Machine w98;
    w98.process.setWindowsVersion(&version("98"));
    CHECK(w98.value(kLocalMachine, kWindowsKey, "VersionNumber") == "4.10.1998");
    CHECK(w98.value(kCurrentUser, kShellFolders, "Personal") == "C:\\My Documents");
    CHECK(w98.shellFolder(0x00) == "C:\\WINDOWS\\Desktop");
}

// The engine's values stay as it set them; the defaults go with the
// version, but for what the program wrote over them.
void testDefaultsGiveWay() {
    Machine m;
    const std::string windows = std::string("HKEY_LOCAL_MACHINE\\") + kWindowsKey;
    m.process.setRegistryString(windows, "ProgramFilesDir", "D:\\Games");
    m.process.setDirectXVersion("4.07.00.0700");
    m.process.setWindowsVersion(&version("xp"));
    CHECK(m.value(kLocalMachine, kWindowsKey, "ProgramFilesDir") == "D:\\Games");
    CHECK(m.value(kLocalMachine, "Software\\Microsoft\\DirectX", "Version") == "4.07.00.0700");
    // The program writes over one default.
    uint32_t key = 0;
    CHECK(m.open(kLocalMachine, kNtKey, key) == 0);
    const std::string build = "9999";
    CHECK(m.call(kAdvapi, "RegSetValueExA", {key, m.text("CurrentBuildNumber"), 0, 1, m.text(build), 5}) == 0);
    m.process.setWindowsVersion(&version("98"));
    CHECK(m.value(kLocalMachine, kNtKey, "CurrentBuildNumber") == build);
    CHECK(!m.value(kLocalMachine, kNtKey, "CurrentVersion"));
    CHECK(m.value(kLocalMachine, kWindowsKey, "VersionNumber") == "4.10.1998");
    m.process.setWindowsVersion(nullptr);
    CHECK(m.value(kLocalMachine, kWindowsKey, "ProgramFilesDir") == "D:\\Games");
    CHECK(!m.value(kLocalMachine, kWindowsKey, "VersionNumber"));
    CHECK(m.open(kLocalMachine, "Software\\Microsoft\\DirectX", key) == 2);
    CHECK(m.open(kCurrentUser, kShellFolders, key) == 2);
}

// The environment, by the line and the release.
void testEnvironment() {
    for (const x86::WindowsVersion &v : x86::windowsVersions()) {
        Machine m;
        m.process.setWindowsVersion(&v);
        CHECK(m.variable("windir") == "C:\\WINDOWS" && m.variable("WINDIR") == "C:\\WINDOWS");
        CHECK(m.variable("TEMP") == "C:\\WINDOWS\\TEMP" && m.variable("tmp") == "C:\\WINDOWS\\TEMP");
        CHECK(m.variable("ComSpec") == (v.nt() ? "C:\\WINDOWS\\SYSTEM\\cmd.exe" : "C:\\WINDOWS\\COMMAND.COM"));
        CHECK(m.variable("OS") == (v.nt() ? std::optional<std::string>("Windows_NT") : std::nullopt));
        CHECK(m.variable("SystemRoot") == (v.nt() ? std::optional<std::string>("C:\\WINDOWS") : std::nullopt));
        CHECK(m.variable("PATHEXT").has_value() == v.nt());
        CHECK(m.variable("ALLUSERSPROFILE").has_value() == (v.nt() && v.major >= 5));
        if (v.nt())
            CHECK(m.variable("USERPROFILE") == m.shellFolder(0x28) && m.variable("USERNAME") == "User");
        // The block holds the same, sorted by name whatever its case, in both forms.
        const std::vector<std::string> narrow = m.block(false);
        CHECK(!narrow.empty() && narrow == m.block(true));
        for (size_t i = 1; i < narrow.size(); ++i)
            CHECK(text::toUpper(narrow[i - 1].substr(0, narrow[i - 1].find('='))) <
                  text::toUpper(narrow[i].substr(0, narrow[i].find('='))));
        for (const std::string &line : narrow) {
            const size_t equals = line.find('=');
            CHECK(equals != std::string::npos && m.variable(line.substr(0, equals)) == line.substr(equals + 1));
        }
    }
    // The processor's, as CPUID says.
    Machine nt;
    nt.process.setWindowsVersion(&version("2000sp4"));
    CHECK(nt.variable("PROCESSOR_IDENTIFIER") == "x86 Family 5 Model 4 Stepping 3, GenuineIntel");
    CHECK(nt.variable("PROCESSOR_LEVEL") == "5" && nt.variable("PROCESSOR_REVISION") == "0403");
    CHECK(nt.variable("APPDATA") == "C:\\Documents and Settings\\User\\Application Data");
}

// GetEnvironmentVariable's sizes, SetEnvironmentVariable and
// ExpandEnvironmentStrings, in both forms.
void testEnvironmentCalls() {
    Machine m;
    m.process.setWindowsVersion(&version("xp"));
    const uint32_t out = m.process.memory().alloc(256);
    // Too little room: the room needed, with its NUL, and nothing written.
    m.cpu.write8(out, 'x');
    CHECK(m.call(kKernel, "GetEnvironmentVariableA", {m.text("windir"), out, 10}) == 11);
    CHECK(m.cpu.read8(out) == 'x');
    CHECK(m.call(kKernel, "GetEnvironmentVariableA", {m.text("windir"), out, 11}) == 10);
    m.process.setLastError(kSomeError);
    CHECK(m.call(kKernel, "GetEnvironmentVariableA", {m.text("NOPE"), out, 256}) == 0);
    CHECK(m.process.lastError() == 203);
    // Set, changed, and deleted; a name can't hold '='.
    CHECK(m.call(kKernel, "SetEnvironmentVariableA", {m.text("Game_Dir"), m.text("C:\\GAME")}) == 1);
    CHECK(m.variable("GAME_DIR") == "C:\\GAME");
    CHECK(m.call(kKernel, "SetEnvironmentVariableA", {m.text("GAME_DIR"), m.text("D:\\")}) == 1);
    const std::vector<std::string> lines = m.block(false);
    CHECK(std::find(lines.begin(), lines.end(), "Game_Dir=D:\\") != lines.end());
    CHECK(m.call(kKernel, "SetEnvironmentVariableA", {m.text("game_dir"), 0}) == 1);
    CHECK(!m.variable("Game_Dir"));
    CHECK(m.call(kKernel, "SetEnvironmentVariableA", {m.text("A=B"), m.text("1")}) == 0);
    CHECK(m.process.lastError() == 87);
    // ExpandEnvironmentStrings, found once a program asks for it.
    CHECK(!m.process.provides(kKernel, "ExpandEnvironmentStringsA"));
    const uint32_t expandA = m.found("ExpandEnvironmentStringsA");
    const std::string want = "C:\\WINDOWS\\x %NOPE% %% C:\\WINDOWS\\TEMP 100%";
    const uint32_t source = m.text("%windir%\\x %NOPE% %% %Temp% 100%");
    CHECK(m.callAt(expandA, {source, 0, 0}) == want.size() + 1);
    CHECK(m.callAt(expandA, {source, out, uint32_t(want.size())}) == want.size() + 1);
    CHECK(m.callAt(expandA, {source, out, uint32_t(want.size() + 1)}) == want.size() + 1);
    CHECK(m.cpu.string(out) == want);
    const uint32_t expandW = m.found("ExpandEnvironmentStringsW");
    CHECK(m.callAt(expandW, {m.wide("%windir%\\x %NOPE% %% %Temp% 100%"), out, 128}) == want.size() + 1);
    CHECK(m.wideAt(out) == want);
    // The UTF-16 forms of Get and Set.
    const uint32_t setW = m.found("SetEnvironmentVariableW");
    const uint32_t getW = m.found("GetEnvironmentVariableW");
    CHECK(m.callAt(setW, {m.wide("WIDE"), m.wide("yes")}) == 1);
    CHECK(m.variable("wide") == "yes");
    CHECK(m.callAt(getW, {m.wide("WIDE"), out, 3}) == 4);
    CHECK(m.callAt(getW, {m.wide("WIDE"), out, 4}) == 3 && m.wideAt(out) == "yes");
    // Each block is its own, freed.
    const uint32_t first = m.call(kKernel, "GetEnvironmentStringsA", {});
    const uint32_t second = m.call(kKernel, "GetEnvironmentStringsA", {});
    CHECK(first != second);
    CHECK(m.call(kKernel, "FreeEnvironmentStringsA", {first}) == 1);
    CHECK(m.call(kKernel, "FreeEnvironmentStringsA", {second}) == 1);
}

// The shell's folders under a version, with SHGetFolderPathA's made on the drive.
void testShellFolders(const std::filesystem::path &tmp) {
    const std::filesystem::path root = tmp / "reluva_windows_profile";
    std::filesystem::remove_all(root);
    std::filesystem::create_directories(root / "install");
    Machine m;
    m.process.setWindowsVersion(&version("xp"));
    m.process.addDrive({'C', root / "install", root / "save", 3, "GAME", 0x12345678});
    const uint32_t path = m.process.memory().alloc(260);
    CHECK(m.call(kShell, "SHGetFolderPathA", {0, 0x801a, 0, 0, path}) == 0);
    CHECK(m.cpu.string(path) == "C:\\Documents and Settings\\User\\Application Data");
    CHECK(std::filesystem::is_directory(root / "save" / "Documents and Settings" / "User" / "Application Data"));
    CHECK(m.call(kShell, "SHGetFolderPathA", {0, 0x1c, 0, 0, path}) == 1); // S_FALSE: not made
    CHECK(m.call(kShell, "SHGetFolderPathA", {0, 0x7f, 0, 0, path}) == 0x80070057u);
    std::filesystem::remove_all(root);
}

std::vector<uint8_t> fileBytes(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
}

// What the program changes, kept in a .reg file and found again in the
// next run; not the defaults, nor the engine's values.
void testKeptBetweenRuns(const std::filesystem::path &tmp) {
    const std::filesystem::path file = tmp / "reluva_kept_registry.reg";
    std::filesystem::remove(file);
    const std::string game = "HKEY_CURRENT_USER\\Software\\Studio\\Game";
    {
        Machine m;
        m.process.setWindowsVersion(&version("98se"));
        m.process.setRegistryString(game, "Installed", "C:\\GAME");
        CHECK(!m.process.keepRegistry(file));
        CHECK(!std::filesystem::exists(file));
        const uint32_t out = m.process.memory().alloc(4);
        CHECK(m.call(kAdvapi, "RegCreateKeyExA",
                     {kCurrentUser, m.text("Software\\Studio\\Game\\Player 1"), 0, 0, 0, 0, 0, out, 0}) == 0);
        const uint32_t player = m.cpu.read32(out);
        const uint32_t level = m.process.memory().alloc(4);
        m.cpu.write32(level, 7);
        CHECK(m.call(kAdvapi, "RegSetValueExA", {player, m.text("Level"), 0, 4, level, 4}) == 0);
        CHECK(m.call(kAdvapi, "RegSetValueExA", {player, m.text("Name"), 0, 1, m.text("Ann"), 4}) == 0);
        CHECK(m.call(kAdvapi, "RegSetValueExA", {player, m.text("Gone"), 0, 1, m.text("x"), 2}) == 0);
        m.process.provideXpCalls();
        CHECK(m.call(kAdvapi, "RegDeleteValueA", {player, m.text("Gone")}) == 0);
        // A default deleted by the program stays deleted.
        uint32_t folders = 0;
        CHECK(m.open(kCurrentUser, kShellFolders, folders) == 0);
        CHECK(m.call(kAdvapi, "RegDeleteValueA", {folders, m.text("Personal")}) == 0);
        CHECK(std::filesystem::exists(file));
    }
    RegFile kept;
    CHECK(!RegFile::read(fileBytes(file), kept));
    // The program's key, with its values, and the deletions; nothing of the
    // engine's or the defaults'.
    CHECK(kept.form == RegFile::Form::kRegedit4 && kept.keys.size() == 2);
    for (const RegFileKey &key : kept.keys) {
        CHECK(!key.remove);
        for (const RegFileValue &value : key.values)
            CHECK(value.name != "Installed" && value.name != "AppData");
    }
    {
        Machine m;
        m.process.setWindowsVersion(&version("98se"));
        CHECK(!m.process.keepRegistry(file));
        uint32_t type = 0;
        CHECK(m.value(kCurrentUser, "Software\\Studio\\Game\\Player 1", "Name") == "Ann");
        CHECK(m.process.registryValue(game + "\\Player 1", "Level", &type) == std::vector<uint8_t>({7, 0, 0, 0}) &&
              type == 4);
        CHECK(!m.value(kCurrentUser, "Software\\Studio\\Game\\Player 1", "Gone"));
        CHECK(!m.value(kCurrentUser, kShellFolders, "Personal"));
        CHECK(m.value(kCurrentUser, kShellFolders, "AppData") == "C:\\WINDOWS\\Application Data");
        // Deleting the key keeps its deletion.
        m.process.provideXpCalls();
        CHECK(m.call(kAdvapi, "RegDeleteKeyA", {kCurrentUser, m.text("Software\\Studio\\Game\\Player 1")}) == 0);
    }
    CHECK(!RegFile::read(fileBytes(file), kept));
    bool deleted = false;
    for (const RegFileKey &key : kept.keys)
        deleted = deleted || (key.remove && key.path == game + "\\Player 1");
    CHECK(deleted);
    {
        Machine m;
        CHECK(!m.process.keepRegistry(file));
        uint32_t key = 0;
        CHECK(m.open(kCurrentUser, "Software\\Studio\\Game\\Player 1", key) == 2);
    }
    // A file that doesn't read keeps nothing.
    std::ofstream(file, std::ios::binary) << "not a registry file\r\n";
    Machine m;
    CHECK(m.process.keepRegistry(file));
    std::filesystem::remove(file);
}

} // namespace

static const test::Suite
    kSuite("common.unit.windows_profile",
           {{"legacy", [](const std::filesystem::path &) { testLegacy(); }},
            {"registry defaults", [](const std::filesystem::path &) { testRegistryDefaults(); }},
            {"defaults give way", [](const std::filesystem::path &) { testDefaultsGiveWay(); }},
            {"environment", [](const std::filesystem::path &) { testEnvironment(); }},
            {"environment calls", [](const std::filesystem::path &) { testEnvironmentCalls(); }},
            {"shell folders", [](const std::filesystem::path &tmp) { testShellFolders(tmp); }},
            {"kept between runs", [](const std::filesystem::path &tmp) { testKeptBetweenRuns(tmp); }}});
