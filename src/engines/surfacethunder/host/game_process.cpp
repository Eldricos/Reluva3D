// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/surfacethunder/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"

#include <chrono>
#include <system_error>
#include <utility>
#include <vector>

namespace reluva::surfacethunder {

namespace {

constexpr const char *kProgram = "Battleship2.exe";
constexpr const char *kBink = "binkw32.dll";
// What setup writes, by its cabinet's registry set (systems/game-files.md).
// The program reads none of it, only the processor's speed (0x450c50).
constexpr const char *kRegistryKey =
    "HKEY_LOCAL_MACHINE\\SOFTWARE\\Hasbro Interactive\\BattleShip SURFACE THUNDER\\Setup";

// What a machine of the time without the device answers: no waveOut
// device. Bink plays the movies' sound through DirectSound.
void addAbsentWaveOut(x86::Win32Process &process) {
    auto absent = [&](const char *name, int args, uint32_t result) {
        process.provideStdcall("WINMM.dll", name, args, [result](x86::Cpu &) { return result; });
    };
    absent("waveOutOpen", 6, 2); // MMSYSERR_BADDEVICEID
    for (const char *name : {"waveOutClose", "waveOutReset", "waveOutPause", "waveOutRestart"})
        absent(name, 1, 5); // MMSYSERR_INVALHANDLE
    for (const char *name : {"waveOutPrepareHeader", "waveOutUnprepareHeader", "waveOutWrite"})
        absent(name, 3, 5);
    absent("waveOutSetVolume", 2, 5);
}

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, uint32_t memoryMb)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)) {
    _cpu = std::make_unique<x86::Cpu>(memoryMb << 20);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    x86::Win32Process &p = *_process;
    p.setProgram(kProgram, kInstallFolder);
    p.timeStampFromClock();
    // The install is drive C:'s root, what the program writes going to the
    // save folder; the CD is D:, the same folder, as an import puts the
    // CD's RESOURCE archives in it.
    if (!_saveDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(_saveDir, ec);
    }
    p.addDrive({'C', _dir, _saveDir, 3, "", 0x12345678});
    p.addDrive({'D', _dir, {}, 5, "BATTLESHIP", 0x0ced0001});
    p.setRegistryString(kRegistryKey, "Path", "C:\\");
    p.setRegistryString(kRegistryKey, "LanguageID", "English");
    p.setRegistryString(kRegistryKey, "Version", "1.0");
    // The program's and Bink's threads each on a thread of this machine.
    p.useHostThreads();
    _directX = std::make_unique<x86::DirectX>(p);
    _directSound = std::make_unique<x86::DirectSound>(p);
    _directInput = std::make_unique<x86::DirectInput>(p);
    addAbsentWaveOut(p);
}

x86::DirectPlay &GameProcess::useDirectPlay() {
    if (!_directPlay)
        _directPlay = std::make_unique<x86::DirectPlay>(*_process);
    return *_directPlay;
}

void GameProcess::updateNetwork() {
    if (!_directPlay)
        return;
    // The program's own clock where it's fixed, so a run repeats.
    const uint32_t now = _process->milliseconds ? _process->milliseconds()
                                                : uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                                                               std::chrono::steady_clock::now().time_since_epoch())
                                                               .count());
    // Called from any of the program's threads: one of them answers.
    uint32_t last = _networkAt.load();
    if (now - last < 20 || !_networkAt.compare_exchange_strong(last, now))
        return;
    _directPlay->update();
}

void GameProcess::setArguments(const std::string &arguments) {
    _process->setCommandLine(std::string(kProgram) + (arguments.empty() ? "" : " " + arguments));
}

Error GameProcess::load() {
    // Bink's DLL first: the program imports from it.
    for (const char *name : {kBink, kProgram}) {
        const auto path = fs::findFile(_dir, name);
        if (!path)
            return Error::fail(std::string("No ") + name + " in " + _dir.string());
        std::vector<uint8_t> file;
        if (!readFile(*path, file))
            return Error::fail("Cannot read " + path->string());
        const x86::Win32Process::Module *m = nullptr;
        if (Error e = _process->load(name, file, m))
            return Error::fail(std::string(name) + ": " + e.message);
        (name == kBink ? _dll : _exe) = m;
    }
    return Error::success();
}

Error GameProcess::attach() {
    if (!_dll)
        return Error::fail(std::string(kBink) + " isn't loaded");
    return _process->attach(*_dll);
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::surfacethunder
