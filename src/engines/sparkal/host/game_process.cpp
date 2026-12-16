// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sparkal/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"

#include <system_error>
#include <vector>

namespace reluva::sparkal {

namespace {

constexpr const char *kProgram = "Streets.exe";
constexpr const char *kSmacker = "SMACKW32.DLL";

// What the program asks of Windows that no other game here does.
void addStandIns(x86::Win32Process &process) {
    // Asked only for the largest format a codec has, to size its buffers
    // (0x51caa0); MS ADPCM's, with its seven coefficients, is 50 bytes.
    process.provideStdcall("MSACM32.dll", "acmMetrics", 3, [](x86::Cpu &thread) {
        constexpr uint32_t kMaxSizeFormat = 50; // ACM_METRIC_MAX_SIZE_FORMAT
        if (thread.arg(1) != kMaxSizeFormat)
            return 8u; // MMSYSERR_NOTSUPPORTED
        thread.write32(thread.arg(2), 50);
        return 0u;
    });
    // No Voodoo board: the program draws with its own software renderer,
    // the one the hosted spike is for.
    process.provideStdcall("glide2x.dll", "_grSstQueryBoards@4", 1, [](x86::Cpu &thread) {
        thread.write32(thread.arg(0), 0);
        return 1u;
    });
}

} // namespace

GameProcess::GameProcess(const std::filesystem::path &gameDir, const std::filesystem::path &saveFolder,
                         const std::string &commandLine)
    : _dir(gameDir), _cpu(std::make_unique<x86::Cpu>(256u << 20)) {
    // The careers' folder, which the installer makes empty (setup\SETUP.INS)
    // and an import has no file in: a career is written there as New Game
    // starts it (0x5727c0), and can't be in a folder that isn't there.
    std::error_code ec;
    std::filesystem::create_directories(saveFolder / "games" / "careers", ec);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    x86::Win32Process &p = *_process;
    p.setProgram(kProgram, "C:\\");
    if (!commandLine.empty())
        p.setCommandLine(std::string(kProgram) + " " + commandLine);
    // An import is an install with the CD's data folders beside it, so
    // the one folder is both the install and the disc.
    p.addDrive({'C', gameDir, saveFolder, 3, "", 0x12345678});
    p.addDrive({'D', gameDir, {}, 5, "STREETS", 0x2f3e4d5c});
    // Smacker's and the program's threads each on a thread of this machine.
    p.useHostThreads();
    _directX = std::make_unique<x86::DirectX>(p);
    // The intro, the menus and the software renderer are 8-bit colour.
    _directX->modes.insert(_directX->modes.begin(), {{640, 480, 8}, {800, 600, 8}, {1024, 768, 8}});
    _directSound = std::make_unique<x86::DirectSound>(p);
    _directInput = std::make_unique<x86::DirectInput>(p);
    _joysticks = std::make_unique<x86::Joysticks>(p);
    addStandIns(p);
}

GameProcess::~GameProcess() = default;

Error GameProcess::load() {
    std::vector<uint8_t> file;
    const x86::Win32Process::Module *smack = nullptr;
    // The DLL first: the program imports from it.
    for (const char *name : {kSmacker, kProgram}) {
        const auto path = fs::findFile(_dir, name);
        if (!path)
            return Error::fail(std::string(name) + " isn't in " + _dir.string());
        if (!readFile(*path, file))
            return Error::fail("can't read " + path->string());
        const x86::Win32Process::Module *m = nullptr;
        if (Error e = _process->load(name, file, m))
            return Error::fail(std::string(name) + ": " + e.message);
        (name == kSmacker ? smack : _exe) = m;
    }
    return _process->attach(*smack);
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::sparkal
