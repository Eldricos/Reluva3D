// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/terraglyph/host/game_process.h"

#include "engines/terraglyph/detection.h"

#include "common/fs.h"
#include "common/stream.h"

#include <system_error>

namespace reluva::terraglyph {

namespace {

constexpr const char *kProgram = "Scooby.exe";
constexpr const char *kBink = "binkw32.dll";
constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED
constexpr uint32_t kCdDrive = 5;    // DRIVE_CDROM, the only kind it looks for its CD on (0x43ff7d)

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer,
                         uint32_t memoryMb)
    : _dir(std::move(gameDir)) {
    _cpu = std::make_unique<x86::Cpu>(memoryMb << 20);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    // The program streams its sound on threads it makes suspended and
    // resumes (0x445fed), and Bink's library plays a film's on another.
    _process->useHostThreads();
    _process->setProgram(kProgram, "C:\\");
    _process->timeStampFromClock();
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
        _process->addDrive(
            {'D', *cdDir, {}, kCdDrive, "PHANTOM", 0x50484e54}); // the disc's label; the program reads none
    _directX = std::make_unique<x86::DirectX>(*_process);
    _directSound = std::make_unique<x86::DirectSound>(*_process);
    _directInput = std::make_unique<x86::DirectInput>(*_process);
    _waveOut = std::make_unique<x86::WaveOut>(*_process, mixer);
}

Error GameProcess::load() {
    // The library first: the program imports from it.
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
        (name == kBink ? _bink : _exe) = m;
    }
    return Error::success();
}

Error GameProcess::attach() {
    if (!_bink)
        return Error::fail(std::string(kBink) + " isn't loaded");
    return _process->attach(*_bink);
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::terraglyph
