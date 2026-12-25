// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starfighter/host/game_process.h"

#include "common/fs.h"
#include "common/pe.h"
#include "common/stream.h"
#include "emulation/x86/msvcrt.h"

#include <algorithm>
#include <system_error>
#include <utility>

namespace reluva::starfighter {

namespace {

constexpr uint32_t kMemory = 512u << 20;
constexpr const char *kProgram = "Europa.exe";
constexpr const char *kControlsLibrary = "lecgame.dll";
constexpr const char *kGameFolder = "C:\\Game";
constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED
// Where the program goes, by its header; it has no relocations, and each of
// its libraries asks for the same place, 0x10000000, so all but one move.
constexpr uint32_t kProgramBase = 0x400000;
constexpr uint32_t kProgramSize = 0x160000;

} // namespace

GameProcess::GameProcess(std::filesystem::path installDir, std::filesystem::path saveDir, const Picture &picture,
                         const ProgKeys &keys)
    : _dir(std::move(installDir)), _picture(picture) {
    const DisplaySize display = picture.drawn();
    _cpu = std::make_unique<x86::Cpu>(kMemory);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    x86::Win32Process &p = *_process;
    p.useHostThreads();
    p.setProgramArea(kProgramBase, kProgramSize);
    p.setProgram(kProgram, std::string(kGameFolder) + "\\");
    p.timeStampFromClock();
    p.paintOnShow = true;
    p.screenWidth = std::max(1024, display.width);
    p.screenHeight = std::max(768, display.height);
    p.screenBits = 32;
    if (!saveDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(saveDir, ec);
    }
    installRegistry(p, kGameFolder, display, keys);
    if (!saveDir.empty())
        keepRegistry(p, saveDir / "registry.txt");
    p.addDrive({'C', _dir, std::move(saveDir), kFixedDrive, "", 0x12345678});
    _media = std::make_unique<x86::MediaLibraries>(p, x86::MediaLibraries::Machine{});
    _media->directX().provideDirect3D8();
    _picture.offer(_media->directX());
    _media->directInput().provideVersion8();
    x86::addMsvcrt(p, true);
    p.provideXpCalls();
    p.useEraGdi();
}

Error GameProcess::loadFile(const std::string &name) {
    const auto path = fs::findFile(_dir, "Game/" + name);
    if (!path)
        return Error::fail("No Game/" + name + " in " + _dir.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("Cannot read " + path->string());
    PeImage image;
    if (Error e = parsePe(file, image))
        return Error::fail(name + ": " + e.message);
    // The libraries it needs that are the game's own.
    for (const PeImage::ImportedDll &dll : image.imports)
        if (!_process->module(dll.name) && fs::findFile(_dir, "Game/" + dll.name))
            if (Error e = loadFile(dll.name))
                return e;
    const bool program = name == kProgram;
    if (program)
        _process->memory().free(kProgramBase);
    const x86::Win32Process::Module *loaded = nullptr;
    if (Error e = _process->load(name, file, loaded))
        return Error::fail(name + ": " + e.message);
    _picture.adapt(*_process, name, loaded->base);
    if (fs::toLower(name) == kControlsLibrary)
        _maps.watch(*_process, loaded->base);
    if (program)
        _exe = loaded;
    else
        _libraries.push_back(loaded);
    return Error::success();
}

Error GameProcess::load() {
    // Kept from the libraries that move, which would take it.
    if (!_process->memory().claim(kProgramBase, kProgramSize))
        return Error::fail("No room for " + std::string(kProgram));
    // The sound library is only needed by one the program loads by name.
    for (const char *name : {"mss32.dll", kProgram})
        if (Error e = loadFile(name))
            return e;
    return Error::success();
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    for (const x86::Win32Process::Module *library : _libraries)
        if (Error e = _process->attach(*library))
            return Error::fail(library->name + ": " + e.message);
    Error e = _process->run(*_exe, exitCode);
    // Leaving by its menu calls exit, which ends the run as an error.
    if (e && _process->exited) {
        exitCode = *_process->exited;
        return Error::success();
    }
    return e;
}

} // namespace reluva::starfighter
