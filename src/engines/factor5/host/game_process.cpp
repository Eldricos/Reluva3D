// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"
#include "emulation/x86/format.h"
#include "engines/factor5/detection.h"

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
    // The program opens \ROGUE\DATA on the CD, so that has to be the folder's own name.
    const std::filesystem::path cdFolder = cdData.parent_path();
    if (!cdData.empty() && text::equalsIgnoreCase(cdFolder.filename().string(), "ROGUE")) {
        p.addDrive({'D', cdFolder.parent_path(), {}, kCdDrive, kCdLabel, 0x0ced1});
        _cdInDrive = true;
    }
    p.setRegistryString(kRegistryKey, "CD Path", "D:\\");
    p.setRegistryString(kRegistryKey, "Source Dir", "D:\\");
    p.setRegistryString(kRegistryKey, "Source Path", "D:\\");
    p.setRegistryString(kRegistryKey, "Install Path", "C:\\");
    p.setRegistryString(kRegistryKey, "Executable", "C:\\ROGUE.EXE");
    p.setRegistryString(kRegistryKey, "SoundCard", "TRUE");
    p.useHostThreads();
    p.provideXpCalls();
    p.useEraGdi();
    // It measures the processor's speed, and times each frame by the
    // time-stamp counter over that (0x56a010); at 0 MHz it never leaves a
    // loop of its particles' (0x473a87).
    p.timeStampFromClock();
    _media = std::make_unique<x86::MediaLibraries>(p, x86::MediaLibraries::Machine{});
    addForceFeedback(p);
}

Error GameProcess::load() {
    if (_cdData.empty())
        return Error::fail(std::string("the CD's ") + kCdData + " wasn't found");
    if (!_cdInDrive)
        return Error::fail("the CD's files have to be in a folder named ROGUE, as on the CD: " + _cdData.string());
    const auto path = fs::findFile(_install, kRogueProgram);
    if (!path)
        return Error::fail(std::string(kRogueProgram) + " isn't in " + _install.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("can't read " + path->string());
    if (Error e = _process->load(kRogueProgram, file, _exe))
        return Error::fail(std::string(kRogueProgram) + ": " + e.message);
    return Error::success();
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kRogueProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

bool GameProcess::followLog(std::function<void(const std::string &line)> line) {
    x86::Cpu &c = *_cpu;
    for (uint32_t i = 0; i < kLogStart.size(); ++i)
        if (!c.valid(kLog + i, 1) || c.read8(kLog + i) != kLogStart[i])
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
