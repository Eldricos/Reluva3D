// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/terraglyph/host/game_process.h"

#include "engines/terraglyph/detection.h"

#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>
#include <fstream>
#include <system_error>

namespace reluva::terraglyph {

namespace {

constexpr const char *kProgram = "Scooby.exe";
constexpr const char *kBink = "binkw32.dll";
constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED
constexpr uint32_t kCdDrive = 5;    // DRIVE_CDROM, the only kind it looks for its CD on (0x43ff7d)
constexpr int kScreenWidth = 640;
constexpr int kScreenHeight = 480;
// Where it keeps the sound's volumes and whether the films before the
// title have been seen through (0x4407e0, 0x4408f0): a Windows that has
// run it keeps them, so a second start lets the logos be skipped.
constexpr const char *kRegistryKey = "HKEY_LOCAL_MACHINE\\Software\\TerraGlyph\\Scooby";
constexpr uint32_t kRegSz = 1; // the only type it writes (0x440881)

// The program's own pointer: its base factory (0x4349a0) holds its input
// manager at +0xc (0x43cb80), whose vtable is 0x45f808, and which keeps
// the pointer at +0x144 and +0x148, adding DirectInput's motion to it
// one for one and clamping it to the screen (0x43f4a0).
constexpr uint32_t kFactory = 0x474d68;
constexpr uint32_t kInputManager = 0xc;
constexpr uint32_t kInputVtable = 0x45f808;
constexpr uint32_t kPointer = 0x144;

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
    // The cheat room's names are drawn by Windows (0x443d80).
    _process->useSystemFonts(true);
    _process->screenWidth = kScreenWidth;
    _process->screenHeight = kScreenHeight;
    if (!saveDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(saveDir, ec);
    }
    if (!saveDir.empty())
        _registryFile = saveDir / "registry.txt";
    _process->addDrive({'C', _dir, std::move(saveDir), kFixedDrive, "", 0x12345678});
    loadRegistry();
    _process->registryWritten = [this](const std::string &key, const std::string &name) {
        if (fs::toLower(key) != fs::toLower(kRegistryKey))
            return;
        if (std::find(_registryNames.begin(), _registryNames.end(), name) == _registryNames.end())
            _registryNames.push_back(name);
        saveRegistry();
    };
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

// The registry file: a value a line, "name=text".
void GameProcess::loadRegistry() {
    if (_registryFile.empty())
        return;
    std::ifstream f(_registryFile);
    std::string line;
    while (std::getline(f, line)) {
        const size_t equals = line.find('=');
        if (equals == std::string::npos)
            continue;
        const std::string name = line.substr(0, equals);
        _registryNames.push_back(name);
        _process->setRegistryString(kRegistryKey, name, line.substr(equals + 1));
    }
}

void GameProcess::saveRegistry() const {
    if (_registryFile.empty())
        return;
    std::ofstream f(_registryFile);
    for (const std::string &name : _registryNames) {
        uint32_t type = 0;
        const auto value = _process->registryValue(kRegistryKey, name, &type);
        if (!value || type != kRegSz)
            continue;
        // Up to its NUL, if it was given one.
        const auto end = std::find(value->begin(), value->end(), uint8_t(0));
        f << name << '=' << std::string(value->begin(), end) << '\n';
    }
}

bool GameProcess::pointTo(int x, int y) {
    x86::Cpu &c = *_cpu;
    if (!c.valid(kFactory, 4))
        return false;
    const uint32_t factory = c.read32(kFactory);
    if (!factory || !c.valid(factory + kInputManager, 4))
        return false;
    const uint32_t input = c.read32(factory + kInputManager);
    if (!input || !c.valid(input, kPointer + 8) || c.read32(input) != kInputVtable)
        return false;
    // A pixel short, then a pixel's motion: it looks for what's under the
    // pointer only when the mouse moves, and an exit takes a click only
    // once its pointer is shown.
    x = std::clamp(x, 0, kScreenWidth - 1);
    y = std::clamp(y, 0, kScreenHeight - 1);
    // Towards the middle, so the host's pointer, held to the window, has
    // room to move.
    const int step = _process->cursorX < kScreenWidth / 2 ? 1 : -1;
    c.write32(input + kPointer, uint32_t(std::clamp(x - step, 0, kScreenWidth - 1)));
    c.write32(input + kPointer + 4, uint32_t(y));
    _process->mouseMoveTo(_process->cursorX + step, _process->cursorY);
    return true;
}

} // namespace reluva::terraglyph
