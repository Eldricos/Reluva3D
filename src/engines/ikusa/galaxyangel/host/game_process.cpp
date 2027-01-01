// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"
#include "emulation/x86/directx/dshow.h"
#include "engines/ikusa/galaxyangel/formats/movie.h"

#include <string>
#include <system_error>

namespace reluva::ikusa::galaxyangel {

namespace {

constexpr const char *kProgram = "GA.exe";
// Each after those it imports from.
constexpr const char *kLibraries[] = {"IksBase.dll", "Iks2DGrp.dll", "IksApp.dll", "Iks3DGrp.dll", "IksSnd.dll"};
constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *movieSound,
                         uint32_t memoryMb)
    : _dir(std::move(gameDir)) {
    // Windows XP's calls and DirectShow are more functions than the usual room has.
    _cpu = std::make_unique<x86::Cpu>(memoryMb << 20, 2 * x86::Cpu::kUsualNatives);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    _process->setLanguage(x86::Win32Process::Language::kJapanese);
    // Its threads wait on each other and on the multimedia timer.
    _process->useHostThreads();
    _process->setProgram(kProgram, "C:\\");
    _process->timeStampFromClock();
    if (!saveDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(saveDir, ec);
    }
    // It would restore a movie's file on the disk to play it. As it can't
    // write to it, it plays it as it is, restored as it's read.
    _process->addDrive({'C', _dir, std::move(saveDir), kFixedDrive, "", 0x12345678, isMovie});
    x86::MediaLibraries::Machine machine;
    if (!movieSound) {
        _unheard = std::make_unique<audio::Mixer>(44100);
        movieSound = _unheard.get();
    }
    machine.directShowMixer = movieSound;
    _media = std::make_unique<x86::MediaLibraries>(*_process, machine);
    _media->directShow()->onFileRead([](const std::string &name, std::vector<uint8_t> &file) {
        if (isMovie(name))
            restoreMovie(file);
    });
    directX().provideDirect3D8();
    directSound().provideVersion8();
    // Its text is made of GDI's pictures of characters.
    _process->useEraGdi();
    _process->provideXpCalls();
    // DirectX's .x files, for the battles: none can be read yet.
    _process->provideStdcall("d3dxof.dll", "DirectXFileCreate", 1, [](x86::Cpu &) {
        return 0x88760000u | 854; // DXFILEERR_INTERNALERROR
    });
}

Error GameProcess::load() {
    const auto load = [this](const char *name, const x86::Win32Process::Module *&module) {
        const auto path = fs::findFile(_dir, name);
        if (!path)
            return Error::fail(std::string("No ") + name + " in " + _dir.string());
        std::vector<uint8_t> file;
        if (!readFile(*path, file))
            return Error::fail("Cannot read " + path->string());
        if (Error e = _process->load(name, file, module))
            return Error::fail(std::string(name) + ": " + e.message);
        return Error::success();
    };
    for (const char *name : kLibraries) {
        const x86::Win32Process::Module *module = nullptr;
        if (Error e = load(name, module))
            return e;
        _libraries.push_back(module);
    }
    return load(kProgram, _exe);
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    for (const auto *library : _libraries)
        if (Error e = _process->attach(*library))
            return Error::fail(library->name + ": " + e.message);
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::ikusa::galaxyangel
