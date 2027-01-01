// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/msvcp60.h"
#include "emulation/x86/msvcrt.h"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

namespace reluva::lithtech {

namespace {

constexpr const char *kProgram = "Lithtech.exe";
// Else it locks the back buffer before each Present (0x5337be), for
// nothing but to wait for the drawing, which then can't go on while the
// program works out the next frame.
constexpr const char *kNoWait = " +VSyncOnFlip 0";
// The command line MJ2.exe starts it with
// (docs/engines/lithtech/games/mj2/formats/files.md).
constexpr const char *kCommandLine = "Lithtech.exe -rez engine.rez -rez Save -rez Game2.rez -rez Game.rez "
                                     "-rez Worlds.rez -rez Sounds.rez -rez Lang.rez "
                                     "-windowtitle \"Mysterious Journey II\"";
// The libraries in the game's folder that it imports, each after those it
// needs itself.
constexpr const char *kLibraries[] = {"msvcirt.dll", "ogg.dll", "vorbis.dll", "vorbisfile.dll"};
// Stand-ins in use at once: Direct3D's objects have a table of methods
// each, and a world has over a thousand buffers and textures.
constexpr uint32_t kMostNatives = 16384;
constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED

// Removes what a run that didn't exit left of the libraries, the effects
// and the fonts the program unpacks to files named by GetTempFileNameA.
void removeUnpacked(const std::filesystem::path &folder) {
    static constexpr std::string_view kPrefixes[] = {"csh", "cre", "obj", "sre", "cfx", "Fon"};
    std::error_code ec;
    std::vector<std::filesystem::path> found;
    for (const auto &entry : std::filesystem::directory_iterator(folder, ec)) {
        const std::string name = entry.path().filename().string();
        if (name.ends_with(".TMP") && std::any_of(std::begin(kPrefixes), std::end(kPrefixes),
                                                  [&](std::string_view prefix) { return name.starts_with(prefix); }))
            found.push_back(entry.path());
    }
    for (const auto &file : found)
        std::filesystem::remove(file, ec);
}

} // namespace

Error GameProcess::Scratch::make() {
    std::error_code ec;
    const std::filesystem::path all = std::filesystem::temp_directory_path(ec);
    // By the time, and the next name if another process has it.
    const auto now = uint64_t(std::chrono::system_clock::now().time_since_epoch().count());
    for (uint64_t i = 0; !ec && i < 100; ++i) {
        const std::filesystem::path folder = all / ("reluva-lithtech-" + std::to_string(now + i));
        if (std::filesystem::create_directory(folder, ec)) {
            path = folder;
            return Error::success();
        }
    }
    return Error::fail("Cannot make a temporary folder for what the game writes" +
                       (ec ? ": " + ec.message() : std::string()));
}

GameProcess::Scratch::~Scratch() {
    std::error_code ec;
    if (!path.empty())
        std::filesystem::remove_all(path, ec);
}

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, uint32_t memoryMb)
    : _dir(std::move(gameDir)) {
    _cpu = std::make_unique<x86::Cpu>(memoryMb << 20, kMostNatives);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    // Its sound has threads of its own, which wait on events.
    _process->useHostThreads();
    _process->setProgram(kProgram, "C:\\");
    _process->timeStampFromClock();
    if (saveDir.empty()) {
        _failed = _scratch.make();
        saveDir = _scratch.path;
    } else {
        std::error_code ec;
        std::filesystem::create_directories(saveDir, ec);
        removeUnpacked(saveDir / "WINDOWS" / "TEMP");
    }
    _process->addDrive({'C', _dir, std::move(saveDir), kFixedDrive, "", 0x12345678});
    _process->provideXpCalls();
    _process->useEraGdi();
    x86::addMsvcrtXp(*_process);
    // It asks what the machine's address is, for games over a network,
    // which this one doesn't have.
    _sockets = std::make_unique<x86::Winsock>(*_process, nullptr);
    _media = std::make_unique<x86::MediaLibraries>(*_process, x86::MediaLibraries::Machine{});
    _media->directX().provideDirect3D8();
    _media->directInput().provideVersion8();
    _media->directSound()->provideVersion8();
}

Error GameProcess::loadFile(const std::string &name, const x86::Win32Process::Module *&out) {
    const auto path = fs::findFile(_dir, name);
    if (!path)
        return Error::fail("No " + name + " in " + _dir.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("Cannot read " + path->string());
    if (Error e = _process->load(name, file, out))
        return Error::fail(name + ": " + e.message);
    return Error::success();
}

Error GameProcess::load(const std::string &arguments) {
    if (_failed)
        return _failed;
    _process->setCommandLine(std::string(kCommandLine) + kNoWait + (arguments.empty() ? "" : " " + arguments));
    const x86::Win32Process::Module *library = nullptr;
    if (Error e = x86::loadMsvcp60(*_process, library))
        return e;
    _libraries.push_back(library);
    for (const char *name : kLibraries) {
        if (Error e = loadFile(name, library))
            return e;
        _libraries.push_back(library);
    }
    return loadFile(kProgram, _exe);
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    for (const auto *library : _libraries)
        if (Error e = _process->attach(*library))
            return Error::fail(library->name + ": " + e.message);
    const Error e = _process->run(*_exe, exitCode);
    if (!e || !_process->exited)
        return e;
    exitCode = *_process->exited; // it called exit()
    return Error::success();
}

} // namespace reluva::lithtech
