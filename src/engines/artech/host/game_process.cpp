// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/artech/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"

#include <system_error>

namespace reluva::artech {

GameProcess::GameProcess(std::filesystem::path gameFolder, const std::filesystem::path &saveFolder)
    : _folder(std::move(gameFolder)), _cpu(std::make_unique<x86::Cpu>(256u << 20)) {
    std::error_code ec;
    std::filesystem::create_directories(saveFolder, ec);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    x86::Win32Process &p = *_process;
    p.setProgram(kProgram, "C:\\");
    p.timeStampFromClock();
    p.addDrive({'C', _folder, saveFolder, 3, "", 0x12345678});
    // The import holds the CD's movies, so the game folder is the CD too:
    // the game looks for a CD-ROM labelled WHEEL3, C: to Z: (0x40d050).
    p.addDrive({'D', _folder, {}, 5, "WHEEL3", 0x2002});
    p.useHostThreads();
    _directX = std::make_unique<x86::DirectX>(p);
    _directInput = std::make_unique<x86::DirectInput>(p);
    _directSound = std::make_unique<x86::DirectSound>(p);
}

GameProcess::~GameProcess() = default;

Error GameProcess::load() {
    const auto path = fs::findFile(_folder, kProgram);
    if (!path)
        return Error::fail(std::string("The game's program, ") + kProgram + ", isn't in " + _folder.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("Can't read " + path->string());
    if (Error err = _process->load(kProgram, file, _exe))
        return Error::fail(std::string(kProgram) + ": " + err.message);
    return Error::success();
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::artech
