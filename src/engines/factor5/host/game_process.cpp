// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"
#include "emulation/x86/format.h"
#include "emulation/x86/registry_file.h"
#include "engines/factor5/detection.h"
#include "engines/factor5/host/widescreen.h"

#include <algorithm>
#include <array>
#include <system_error>
#include <utility>
#include <vector>

namespace reluva::factor5 {

namespace {

constexpr uint32_t kMemory = 256u << 20; // its readme asks for 32 MB
constexpr uint32_t kFixedDrive = 3;      // DRIVE_FIXED
constexpr uint32_t kCdDrive = 5;         // DRIVE_CDROM
// The CD's own label is ROGUE_1_000; the program's check takes any that
// begins with ROGUE_1_00 (0x4ec466).
constexpr const char *kCdLabel = "ROGUE_1_000";
// What the installer writes, and the program reads (0x4d9f40).
constexpr const char *kRegistryKey =
    "HKEY_LOCAL_MACHINE\\Software\\LucasArts Entertainment Company LLC\\Rogue Squadron\\v1.0";

// The program's log, printf's way (format, ...), release 1.3's, and its
// first instructions: mov ecx, [esp+4]; lea eax, [esp+8].
constexpr uint32_t kLog = 0x587a50;
constexpr std::array<uint8_t, 8> kLogStart = {0x8b, 0x4c, 0x24, 0x04, 0x8d, 0x44, 0x24, 0x08};

// The menus' pointer, release 1.3's: whether a menu has it, and where it is
// on the screen.
constexpr uint32_t kPointerShown = 0x658784;
constexpr uint32_t kPointerX = 0x6587e0;
constexpr uint32_t kPointerY = 0x6587e4;
// Its update's reading of them: cmp [kPointerShown], 0; je; mov eax, [kPointerX].
constexpr uint32_t kPointerUpdate = 0x4e95d3;
constexpr std::array<uint8_t, 18> kPointerUpdateStart = {0x83, 0x3d, 0x84, 0x87, 0x65, 0x00, 0x00, 0x0f, 0x84,
                                                         0xc1, 0x01, 0x00, 0x00, 0xa1, 0xe0, 0x87, 0x65, 0x00};

// The flight's state, release 1.3's: cleared as a level is loaded
// (0x46a06b), and in it a level under way, its menu open (0x46b1c1) and its
// end begun (0x46b037).
constexpr uint32_t kProgram = 0x70423c;
constexpr uint32_t kInLevel = 0x2000000;
constexpr uint32_t kFlight = 0x704d24;
constexpr uint32_t kMenuOrEnd = 0x1 | 0x40;
// The setup in use: the controller's five axes, and from kInputs a word for
// each command, the controller's, the mouse's, then three of keys; and
// whether each device is on.
constexpr uint32_t kPadAxes = 0x706c80;
constexpr uint32_t kInputs = 0x706ca0;
constexpr uint32_t kPadOn = 0x5f7fc8;
constexpr uint32_t kMouseOn = 0x5f7fcc;
constexpr uint32_t kKeysOn = 0x5f7fd0;
// Its routine for whether a command is given, reading the controller's word
// for it: mov dx, [ecx*2 + kInputs].
constexpr uint32_t kCommandGiven = 0x46835e;
constexpr std::array<uint8_t, 8> kCommandGivenStart = {0x66, 0x8b, 0x14, 0x4d, 0xa0, 0x6c, 0x70, 0x00};

// The force feedback library of Immersion's the game comes with, by its
// four functions the program imports: no project is loaded, no effects made.
void addForceFeedback(x86::Win32Process &process) {
    constexpr std::array<std::pair<const char *, int>, 4> kFunctions = {{{"_IFLoadProjectFile@8", 2},
                                                                         {"_IFCreateEffects@12", 3},
                                                                         {"_IFReleaseEffects@8", 2},
                                                                         {"_IFReleaseProject@4", 1}}};
    for (const auto &[name, args] : kFunctions)
        process.provideStdcall("IFORCE2.dll", name, args, [](x86::Cpu &) { return 0u; });
}

} // namespace

GameProcess::GameProcess(const std::filesystem::path &install, const std::filesystem::path &cdData,
                         const std::filesystem::path &saveFolder, const std::string &commandLine)
    : _install(install), _cdData(cdData), _cpu(std::make_unique<x86::Cpu>(kMemory)) {
    _process = std::make_unique<x86::Win32Process>(*_cpu, kRogueProgram, true, true);
    x86::Win32Process &p = *_process;
    p.setProgram(kRogueProgram, "C:\\");
    p.setCommandLine("\"C:\\" + std::string(kRogueProgram) + "\"" + (commandLine.empty() ? "" : " ") + commandLine);
    // The program saves here, but doesn't make the folders: its installer does.
    std::error_code ec;
    std::filesystem::create_directories(saveFolder / "PlayerProfiles" / "Backup", ec);
    p.addDrive({'C', install, saveFolder, kFixedDrive, "ROGUE", 0x12345678});
    if (!cdData.empty()) {
        // The program opens \ROGUE\DATA on the CD, whatever the copy's folder is called.
        x86::Win32Process::Drive cd{'D', cdData.parent_path(), {}, kCdDrive, kCdLabel, 0x0ced1, "ROGUE"};
        p.addDrive(std::move(cd));
    }
    // The values the game wrote in earlier runs (its last pilot); then those
    // of the machine it's on now.
    _registryFile = saveFolder / "registry.txt";
    for (x86::RegistryEntry &entry : x86::readRegistryFile(_registryFile)) {
        _registryNames.push_back(entry.name);
        p.setRegistryValue(kRegistryKey, entry.name, entry.type, std::move(entry.data));
    }
    p.setRegistryString(kRegistryKey, "CD Path", "D:\\");
    p.setRegistryString(kRegistryKey, "Source Dir", "D:\\");
    p.setRegistryString(kRegistryKey, "Source Path", "D:\\");
    p.setRegistryString(kRegistryKey, "Install Path", "C:\\");
    p.setRegistryString(kRegistryKey, "Executable", "C:\\ROGUE.EXE");
    p.setRegistryString(kRegistryKey, "SoundCard", "TRUE");
    p.registryWritten = [this](const std::string &key, const std::string &name) {
        if (!text::equalsIgnoreCase(key, kRegistryKey))
            return;
        if (std::find(_registryNames.begin(), _registryNames.end(), name) == _registryNames.end())
            _registryNames.push_back(name);
        saveRegistry();
    };
    p.useHostThreads();
    // A new pilot's mouse sensitivity is lost without: the routine that
    // answers with it (0x4dca88) looks at a variable it never set, where an
    // older stack address is; as 0 in its low byte, it gives nothing.
    p.useNtThreadStacks();
    p.provideXpCalls();
    p.useEraGdi();
    // It measures the processor's speed, and times each frame by the
    // time-stamp counter over that (0x56a010); at 0 MHz it never leaves a
    // loop of its particles' (0x473a87).
    p.timeStampFromClock();
    _media = std::make_unique<x86::MediaLibraries>(p, x86::MediaLibraries::Machine{});
    addForceFeedback(p);
    setController({});
}

void GameProcess::setController(GamepadState pad) {
    pad.name = "Reluva Controller";
    // The game speeds up as its axis for that falls, and a hosted game's Z
    // is the right trigger less the left.
    std::swap(pad.axes[4], pad.axes[5]);
    directInput().setGamepad(0, &pad);
}

Error GameProcess::load() {
    if (_cdData.empty())
        return Error::fail(std::string("the CD's ") + kCdData + " wasn't found");
    const auto path = fs::findFile(_install, kRogueProgram);
    if (!path)
        return Error::fail(std::string(kRogueProgram) + " isn't in " + _install.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("can't read " + path->string());
    if (Error e = _process->load(kRogueProgram, file, _exe))
        return Error::fail(std::string(kRogueProgram) + ": " + e.message);
    _pointerKnown = matches(kPointerUpdate, kPointerUpdateStart.data(), kPointerUpdateStart.size());
    _controlsKnown = matches(kCommandGiven, kCommandGivenStart.data(), kCommandGivenStart.size());
    return Error::success();
}

void GameProcess::saveRegistry() {
    std::vector<x86::RegistryEntry> entries;
    for (const std::string &name : _registryNames) {
        uint32_t type = 0;
        if (auto value = _process->registryValue(kRegistryKey, name, &type))
            entries.push_back({name, type, std::move(*value)});
    }
    x86::writeRegistryFile(_registryFile, entries);
}

bool GameProcess::matches(uint32_t at, const uint8_t *bytes, size_t count) const {
    for (size_t i = 0; i < count; ++i)
        if (!_cpu->valid(at + uint32_t(i), 1) || _cpu->read8(at + uint32_t(i)) != bytes[i])
            return false;
    return true;
}

bool GameProcess::flyWide(int width) {
    const std::vector<x86::DirectX::Mode> modes = widen(*_cpu, width);
    directX().modes.insert(directX().modes.end(), modes.begin(), modes.end());
    return !modes.empty();
}

std::optional<std::array<int, 2>> GameProcess::pointer() const {
    if (!_pointerKnown || !_cpu->read32(kPointerShown))
        return std::nullopt;
    return std::array<int, 2>{int(_cpu->read32(kPointerX)), int(_cpu->read32(kPointerY))};
}

std::optional<PilotControls> GameProcess::flying() const {
    if (!_pointerKnown || !_controlsKnown || pointer() || !(_cpu->read32(kProgram) & kInLevel) ||
        (_cpu->read32(kFlight) & kMenuOrEnd))
        return std::nullopt;
    PilotControls pilot;
    pilot.padOn = _cpu->read8(kPadOn) != 0;
    pilot.mouseOn = _cpu->read8(kMouseOn) != 0;
    pilot.keysOn = _cpu->read8(kKeysOn) != 0;
    for (size_t i = 0; i < pilot.padAxes.size(); ++i)
        pilot.padAxes[i] = _cpu->read16(kPadAxes + uint32_t(i) * 2);
    uint32_t at = kInputs;
    for (auto *inputs : {&pilot.padButtons, &pilot.mouseButtons, &pilot.keys[0], &pilot.keys[1], &pilot.keys[2]})
        for (uint16_t &input : *inputs) {
            input = _cpu->read16(at);
            at += 2;
        }
    return pilot;
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kRogueProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

bool GameProcess::followLog(std::function<void(const std::string &line)> line) {
    x86::Cpu &c = *_cpu;
    if (!matches(kLog, kLogStart.data(), kLogStart.size()))
        return false;
    // In the function's place: that only formats the line, and writes it to
    // a window and a file where they're turned on (0x796651, 0x796652).
    const uint32_t native = c.addNative("the program's log", [line = std::move(line)](x86::Cpu &cpu) {
        line(x86::formatPrintf(cpu, cpu.arg(0), cpu.reg[x86::Cpu::ESP] + 8));
        return 0u;
    });
    if (!native)
        return false;
    c.write8(kLog, 0xe9); // jmp
    c.write32(kLog + 1, native - (kLog + 5));
    return true;
}

} // namespace reluva::factor5
