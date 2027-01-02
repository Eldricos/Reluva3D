// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/host/game_process.h"

#include "engines/scoobydoo/detection.h"

#include "common/fs.h"
#include "common/stream.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/memory_profile.h"

#include <system_error>

namespace reluva::scoobydoo {

namespace {

constexpr const char *kProgram = "Scooby.exe";
// The program finds its CD by this label, its string 475 (0x42abcc).
constexpr const char *kCdLabel = "JINX";
constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED
constexpr uint32_t kCdDrive = 5;    // DRIVE_CDROM

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, uint32_t memoryMb,
                         const HostedMachine &machine)
    : _dir(std::move(gameDir)) {
    _cpu = std::make_unique<x86::Cpu>(x86::memorySizeFor(machine.memory, memoryMb << 20));
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    // At once: the version picks how modules are loaded. Unasked, none is
    // called, so CPUID, the version calls, the loader and the memory's
    // answers keep their defaults (docs/common/x86/cpu-profiles.md,
    // windows.md).
    if (machine.cpu || machine.cpuMhz)
        _process->setCpuProfile(machine.cpu, machine.cpuMhz);
    if (machine.windows)
        _process->setWindowsVersion(machine.windows);
    if (machine.memory)
        _process->setMemoryProfile(machine.memory);
    // It makes threads (an event thread, a movie player's) that wait on
    // each other.
    _process->useHostThreads();
    _process->setProgram(kProgram, "C:\\");
    _process->timeStampFromClock();
    // It draws its view in WM_PAINT and waits for the first one, which
    // Windows sends when a window is first shown.
    _process->paintOnShow = true;
    // Its stage picks the cursor on WM_SETCURSOR (0x421539).
    _process->setCursorMessages = true;
    // It asks for 640 by 480 (running.md), and its frame window fills that.
    _process->screenWidth = 640;
    _process->screenHeight = 480;
    if (!saveDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(saveDir, ec);
    }
    _process->addDrive({'C', _dir, std::move(saveDir), kFixedDrive, "", 0x12345678});
    std::string cd(kCdFolder);
    cd.pop_back();
    if (const auto cdDir = fs::findDirectory(_dir, cd))
        _process->addDrive({'D', *cdDir, {}, kCdDrive, kCdLabel, 0x4a494e58});
    _media = std::make_unique<x86::MediaLibraries>(*_process, x86::MediaLibraries::Machine{});
    // Checked with these alone; what it would choose among them all isn't known.
    _media->directX().formats = x86::DirectX::Formats::kPlain;
    useHostedCards(_media->directX(), machine);
    useHostedSound(_media->directSound(), machine, _media->a3d());
}

Error GameProcess::load() {
    const auto path = fs::findFile(_dir, kProgram);
    if (!path)
        return Error::fail(std::string("No ") + kProgram + " in " + _dir.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("Cannot read " + path->string());
    if (Error e = _process->load(kProgram, file, _exe))
        return Error::fail(std::string(kProgram) + ": " + e.message);
    return Error::success();
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::scoobydoo
