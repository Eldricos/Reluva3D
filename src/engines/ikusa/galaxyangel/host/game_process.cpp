// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"

#include <string>
#include <system_error>

namespace reluva::ikusa::galaxyangel {

namespace {

constexpr const char *kProgram = "GA.exe";
// Each after those it imports from.
constexpr const char *kLibraries[] = {"IksBase.dll", "Iks2DGrp.dll", "IksApp.dll", "Iks3DGrp.dll", "IksSnd.dll"};
constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, uint32_t memoryMb)
    : _dir(std::move(gameDir)) {
    _cpu = std::make_unique<x86::Cpu>(memoryMb << 20);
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
    _process->addDrive({'C', _dir, std::move(saveDir), kFixedDrive, "", 0x12345678});
    _media = std::make_unique<x86::MediaLibraries>(*_process, x86::MediaLibraries::Machine{});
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
