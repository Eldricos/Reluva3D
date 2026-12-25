// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What a Windows version brings beyond its version calls
// (docs/common/x86/windows.md#the-system-under-a-version): the registry's
// values installed software reads, the shell's folders, and the process's
// environment. Without a version there are none of these, as the engine
// tests' records have it.

#include "emulation/x86/cpu_profile.h"
#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/windows_version.h"

#include "common/text.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

namespace reluva::x86 {

namespace {

constexpr uint32_t kErrorInvalidParameter = 87;
constexpr uint32_t kErrorEnvironmentVariableNotFound = 203;

// The folders the stand-ins give under every version: GetWindowsDirectoryA's,
// GetSystemDirectoryA's and GetTempPathA's, which the environment and the
// registry follow.
constexpr const char *kWindows = "C:\\WINDOWS";
constexpr const char *kSystem = "C:\\WINDOWS\\SYSTEM";
constexpr const char *kTemp = "C:\\WINDOWS\\TEMP";
constexpr const char *kProgramFiles = "C:\\Program Files";
constexpr const char *kCommonFiles = "C:\\Program Files\\Common Files";
// GetUserNameA's and GetComputerNameA's.
constexpr const char *kUser = "User";
constexpr const char *kComputer = "RELUVA";

// CSIDL_ values (Microsoft's CSIDL page).
constexpr uint32_t kDesktop = 0x00;
constexpr uint32_t kPersonal = 0x05;
constexpr uint32_t kDesktopDirectory = 0x10;
constexpr uint32_t kCommonDesktopDirectory = 0x19;
constexpr uint32_t kAppData = 0x1a;
constexpr uint32_t kLocalAppData = 0x1c;
constexpr uint32_t kCommonAppData = 0x23;
constexpr uint32_t kWindowsFolder = 0x24;
constexpr uint32_t kSystemFolder = 0x25;
constexpr uint32_t kProgramFilesFolder = 0x26;
constexpr uint32_t kProfile = 0x28;
constexpr uint32_t kCommonFilesFolder = 0x2b;
constexpr uint32_t kCommonDocuments = 0x2e;

// Where a user's profile is: 2000's and XP's Documents and Settings, NT
// 4.0's under the Windows folder; 95 to Me keep one user's in the Windows
// folder and the root.
std::string profileFolder(const WindowsVersion &v) {
    return v.major < 5 ? std::string(kWindows) + "\\Profiles\\" + kUser
                       : std::string("C:\\Documents and Settings\\") + kUser;
}

std::string allUsersFolder(const WindowsVersion &v) {
    return v.major < 5 ? std::string(kWindows) + "\\Profiles\\All Users" : "C:\\Documents and Settings\\All Users";
}

std::vector<uint8_t> textData(const std::string &text) {
    std::vector<uint8_t> data(text.begin(), text.end());
    data.push_back(0);
    return data;
}

// Environment variables' names compare as Windows sorts its block:
// ignoring case, by the characters' order (Microsoft's "Changing
// Environment Variables").
bool nameBefore(const std::string &a, const std::string &b) {
    return text::toUpper(a) < text::toUpper(b);
}

} // namespace

std::string Win32Process::versionFolder(uint32_t csidl) const {
    const WindowsVersion &v = *_windowsVersion;
    switch (csidl) {
    case kWindowsFolder:
        return kWindows;
    case kSystemFolder:
        return kSystem;
    case kProgramFilesFolder:
        return kProgramFiles;
    case kCommonFilesFolder:
        return kCommonFiles;
    default:
        break;
    }
    if (!v.nt()) {
        // One user, as SHGetFolderPathA gives them without a version.
        switch (csidl) {
        case kDesktop:
        case kDesktopDirectory:
        case kCommonDesktopDirectory:
            return std::string(kWindows) + "\\Desktop";
        case kPersonal:
        case kCommonDocuments:
            return "C:\\My Documents";
        case kAppData:
        case kLocalAppData:
        case kCommonAppData:
            return std::string(kWindows) + "\\Application Data";
        default:
            return {};
        }
    }
    const std::string profile = profileFolder(v);
    const std::string all = allUsersFolder(v);
    switch (csidl) {
    case kDesktop:
    case kDesktopDirectory:
        return profile + "\\Desktop";
    case kPersonal:
        return profile + (v.major < 5 ? "\\Personal" : "\\My Documents");
    case kAppData:
        return profile + "\\Application Data";
    case kLocalAppData:
        return profile + (v.major < 5 ? "\\Application Data" : "\\Local Settings\\Application Data");
    case kProfile:
        return profile;
    case kCommonDesktopDirectory:
        return all + "\\Desktop";
    case kCommonAppData:
        return all + "\\Application Data";
    case kCommonDocuments:
        return all + "\\Documents";
    default:
        return {};
    }
}

std::vector<Win32Process::RegistryDefault> Win32Process::systemDefaults() const {
    std::vector<RegistryDefault> all;
    if (!_windowsVersion)
        return all;
    const WindowsVersion &v = *_windowsVersion;
    const auto text = [&all](const std::string &key, const std::string &name, const std::string &value) {
        all.push_back({key, name, kRegSz, textData(value)});
    };
    const std::string windows = "HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows\\CurrentVersion";
    text(windows, "ProgramFilesDir", kProgramFiles);
    text(windows, "CommonFilesDir", kCommonFiles);
    char number[32];
    if (v.nt()) {
        const std::string nt = "HKEY_LOCAL_MACHINE\\Software\\Microsoft\\Windows NT\\CurrentVersion";
        std::snprintf(number, sizeof number, "%u.%u", unsigned(v.major), unsigned(v.minor));
        text(nt, "CurrentVersion", number);
        text(nt, "CurrentBuildNumber", std::to_string(v.build));
        if (!v.servicePack.empty())
            text(nt, "CSDVersion", std::string(v.servicePack));
        text(nt, "ProductName",
             v.major < 5    ? "Microsoft Windows NT"
             : v.minor == 0 ? "Microsoft Windows 2000"
                            : "Microsoft Windows XP");
        text(nt, "SystemRoot", kWindows);
    } else {
        // 4.10.1998: the minor version in two digits, as 98's.
        std::snprintf(number, sizeof number, "%u.%02u.%u", unsigned(v.major), unsigned(v.minor), unsigned(v.build));
        text(windows, "VersionNumber", number);
    }
    if (!_directXVersion.empty())
        text("HKEY_LOCAL_MACHINE\\Software\\Microsoft\\DirectX", "Version", _directXVersion);
    const std::string folders = "Software\\Microsoft\\Windows\\CurrentVersion\\Explorer\\Shell Folders";
    const std::string user = "HKEY_CURRENT_USER\\" + folders;
    text(user, "Desktop", versionFolder(kDesktopDirectory));
    text(user, "Personal", versionFolder(kPersonal));
    text(user, "AppData", versionFolder(kAppData));
    if (v.nt()) {
        if (v.major >= 5)
            text(user, "Local AppData", versionFolder(kLocalAppData));
        const std::string machine = "HKEY_LOCAL_MACHINE\\" + folders;
        text(machine, "Common Desktop", versionFolder(kCommonDesktopDirectory));
        text(machine, "Common AppData", versionFolder(kCommonAppData));
        text(machine, "Common Documents", versionFolder(kCommonDocuments));
    }
    return all;
}

void Win32Process::installSystemDefaults() {
    for (RegistryDefault &value : systemDefaults()) {
        if (registryValue(value.key, value.name))
            continue; // the engine's, or the program's
        for (size_t at = 0; at != std::string::npos;) {
            at = value.key.find('\\', at + 1);
            const std::string key = text::toLower(value.key.substr(0, at));
            if (!_registry.count(key))
                _defaultKeys.push_back(key);
        }
        setRegistryValue(value.key, value.name, value.type, value.data);
        _installedDefaults.push_back(std::move(value));
    }
}

void Win32Process::removeSystemDefaults() {
    for (const RegistryDefault &value : _installedDefaults) {
        const auto key = _registry.find(text::toLower(value.key));
        if (key == _registry.end() || _programValues.count({text::toLower(value.key), text::toLower(value.name)}))
            continue;
        std::erase_if(key->second.values, [&](const auto &v) {
            return text::equalsIgnoreCase(v.first, value.name) && v.second.first == value.type &&
                   v.second.second == value.data;
        });
    }
    _installedDefaults.clear();
    // The keys they made, deepest first, while nothing else is in them.
    std::stable_sort(_defaultKeys.begin(), _defaultKeys.end(),
                     [](const std::string &a, const std::string &b) { return a.size() > b.size(); });
    for (const std::string &key : _defaultKeys) {
        const auto it = _registry.find(key);
        if (it == _registry.end() || !it->second.values.empty() || _programKeys.count(key))
            continue;
        const auto next = std::next(it);
        if (next != _registry.end() && next->first.starts_with(key + "\\"))
            continue;
        _registry.erase(it);
    }
    _defaultKeys.clear();
}

void Win32Process::setDirectXVersion(std::string version) {
    removeSystemDefaults();
    _directXVersion = std::move(version);
    installSystemDefaults();
}

std::vector<std::pair<std::string, std::string>> &Win32Process::variables() {
    if (_variablesMade || !_windowsVersion)
        return _variables;
    _variablesMade = true;
    const WindowsVersion &v = *_windowsVersion;
    auto &vars = _variables;
    if (!v.nt()) {
        // As 95's AUTOEXEC.BAT-less start leaves them.
        vars = {{"COMSPEC", std::string(kWindows) + "\\COMMAND.COM"},
                {"PATH", std::string(kWindows) + ";" + kWindows + "\\COMMAND"},
                {"PROMPT", "$p$g"},
                {"TEMP", kTemp},
                {"TMP", kTemp},
                {"winbootdir", kWindows},
                {"windir", kWindows}};
    } else {
        const std::string profile = profileFolder(v);
        // CPUID's, a profile's or the default's: a Pentium (family 5, model 4, stepping 3) of Intel's.
        const CpuProfile *cpu = _cpu.cpuProfile;
        const uint32_t family = cpu ? cpu->family() : 5;
        const uint32_t model = cpu ? cpu->model() : 4;
        const uint32_t stepping = cpu ? cpu->stepping() : 3;
        char identifier[96];
        std::snprintf(identifier, sizeof identifier, "x86 Family %u Model %u Stepping %u, %s", unsigned(family),
                      unsigned(model), unsigned(stepping), cpu ? cpu->vendor().c_str() : "GenuineIntel");
        char revision[8];
        std::snprintf(revision, sizeof revision, "%02x%02x", unsigned(model), unsigned(stepping));
        vars = {{"COMPUTERNAME", kComputer},
                {"ComSpec", std::string(kSystem) + "\\cmd.exe"},
                {"HOMEDRIVE", "C:"},
                {"HOMEPATH", profile.substr(2)},
                {"NUMBER_OF_PROCESSORS", "1"},
                {"OS", "Windows_NT"},
                {"Path", std::string(kSystem) + ";" + kWindows},
                {"PATHEXT", v.major < 5 ? ".COM;.EXE;.BAT;.CMD" : ".COM;.EXE;.BAT;.CMD;.VBS;.VBE;.JS;.JSE;.WSF;.WSH"},
                {"PROCESSOR_ARCHITECTURE", "x86"},
                {"PROCESSOR_IDENTIFIER", identifier},
                {"PROCESSOR_LEVEL", std::to_string(family)},
                {"PROCESSOR_REVISION", revision},
                {"SystemDrive", "C:"},
                {"SystemRoot", kWindows},
                {"TEMP", kTemp},
                {"TMP", kTemp},
                {"USERNAME", kUser},
                {"USERPROFILE", profile},
                {"windir", kWindows}};
        if (v.major >= 5) {
            vars.emplace_back("ALLUSERSPROFILE", allUsersFolder(v));
            vars.emplace_back("APPDATA", versionFolder(kAppData));
            vars.emplace_back("CommonProgramFiles", kCommonFiles);
            vars.emplace_back("ProgramFiles", kProgramFiles);
        }
    }
    std::stable_sort(vars.begin(), vars.end(),
                     [](const auto &a, const auto &b) { return nameBefore(a.first, b.first); });
    return vars;
}

std::optional<std::string> Win32Process::variable(const std::string &name) {
    for (const auto &[n, value] : variables())
        if (text::equalsIgnoreCase(n, name))
            return value;
    return std::nullopt;
}

void Win32Process::setVariable(const std::string &name, const std::optional<std::string> &value) {
    auto &vars = variables();
    const auto it = std::find_if(vars.begin(), vars.end(),
                                 [&](const auto &entry) { return text::equalsIgnoreCase(entry.first, name); });
    if (!value) {
        if (it != vars.end())
            vars.erase(it);
        return;
    }
    if (it != vars.end()) {
        it->second = *value; // the name keeps the case it had
        return;
    }
    const auto at =
        std::find_if(vars.begin(), vars.end(), [&](const auto &entry) { return nameBefore(name, entry.first); });
    vars.insert(at, {name, *value});
}

// %name% for each variable there; a name not there, an empty one (%%) and
// a % without its pair stay as they are (ExpandEnvironmentStrings' page).
std::string Win32Process::expandVariables(const std::string &text) {
    std::string out;
    size_t at = 0;
    while (at < text.size()) {
        const size_t open = text.find('%', at);
        if (open == std::string::npos) {
            out += text.substr(at);
            break;
        }
        out += text.substr(at, open - at);
        const size_t close = text.find('%', open + 1);
        if (close == std::string::npos) {
            out += text.substr(open);
            break;
        }
        const std::string name = text.substr(open + 1, close - open - 1);
        const std::optional<std::string> value = name.empty() ? std::nullopt : variable(name);
        out += value ? *value : text.substr(open, close - open + 1);
        at = close + 1;
    }
    return out;
}

uint32_t Win32Process::environmentBlock(bool wide) {
    std::string block;
    for (const auto &[name, value] : variables())
        block += name + "=" + value + '\0';
    block += '\0';
    if (block.size() == 1)
        block += '\0'; // an empty block is two NULs too
    const uint32_t unit = wide ? 2 : 1;
    const uint32_t at = _arena->alloc(uint32_t(block.size()) * unit);
    if (!at)
        return 0;
    for (size_t i = 0; i < block.size(); ++i)
        wide ? _cpu.write16(at + uint32_t(2 * i), text::fromWindows1252(uint8_t(block[i])))
             : _cpu.write8(at + uint32_t(i), uint8_t(block[i]));
    _environmentBlocks.insert(at);
    return at;
}

// Under a version, the forms a program of the time has besides those
// every process has: they take addresses only once imported, so a
// program without them keeps its layout.
void Win32Process::addEnvironmentCalls() {
    const char *k = "KERNEL32.dll";
    // The text of `name`, in either form.
    const auto textAt = [](Cpu &c, uint32_t address, bool wide) {
        return wide ? wideString(c, address, 32767) : c.string(address, 32767);
    };
    // Writes `text` and its NUL in `room` characters.
    const auto put = [](Cpu &c, uint32_t address, const std::string &text, uint32_t room, bool wide) {
        return wide ? writeWide(c, address, text, room) : c.writeString(address, text, room);
    };
    for (const bool wide : {false, true}) {
        const std::string suffix = wide ? "W" : "A";
        // ExpandEnvironmentStrings(text, out, room): the characters with the
        // NUL, written or needed.
        const auto expand = [this, textAt, put, wide](Cpu &c) {
            if (!c.arg(0)) {
                _lastError = kErrorInvalidParameter;
                return 0u;
            }
            const std::string out = expandVariables(textAt(c, c.arg(0), wide));
            const uint32_t needed = uint32_t(out.size()) + 1;
            if (c.arg(1) && c.arg(2) >= needed)
                put(c, c.arg(1), out, c.arg(2), wide);
            return needed;
        };
        if (!provides(k, "ExpandEnvironmentStrings" + suffix))
            provideWhenImported(k, "ExpandEnvironmentStrings" + suffix, [expand](Cpu &c) {
                c.reg[Cpu::EAX] = expand(c);
                return 12u;
            });
        if (!wide)
            continue;
        if (!provides(k, "GetEnvironmentVariableW"))
            provideWhenImported(k, "GetEnvironmentVariableW", [this, textAt, put](Cpu &c) {
                c.reg[Cpu::EAX] = 0;
                const std::optional<std::string> value = c.arg(0) ? variable(textAt(c, c.arg(0), true)) : std::nullopt;
                if (!value)
                    _lastError = kErrorEnvironmentVariableNotFound;
                else if (c.arg(2) <= value->size() || !put(c, c.arg(1), *value, c.arg(2), true))
                    c.reg[Cpu::EAX] = uint32_t(value->size()) + 1;
                else
                    c.reg[Cpu::EAX] = uint32_t(value->size());
                return 12u;
            });
        if (!provides(k, "SetEnvironmentVariableW"))
            provideWhenImported(k, "SetEnvironmentVariableW", [this, textAt](Cpu &c) {
                const std::string name = c.arg(0) ? textAt(c, c.arg(0), true) : std::string();
                if (name.empty() || name.find('=') != std::string::npos) {
                    _lastError = kErrorInvalidParameter;
                    c.reg[Cpu::EAX] = 0;
                    return 8u;
                }
                setVariable(name, c.arg(1) ? std::optional(textAt(c, c.arg(1), true)) : std::nullopt);
                c.reg[Cpu::EAX] = 1;
                return 8u;
            });
    }
}

} // namespace reluva::x86
