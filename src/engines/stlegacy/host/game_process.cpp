// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/host/game_process.h"

#include "common/fs.h"
#include "common/pe.h"
#include "common/stream.h"
#include "emulation/x86/bink.h"
#include "emulation/x86/directx/d3d9.h"
#include "emulation/x86/directx/d3dx9.h"
#include "emulation/x86/directx/dinput.h"
#include "emulation/x86/msvcp71.h"
#include "emulation/x86/msvcrt.h"

#include <algorithm>
#include <chrono>
#include <system_error>
#include <thread>
#include <utility>

namespace reluva::stlegacy {

namespace {

constexpr const char *kProgram = "Legacy.exe";
constexpr const char *kNetwork = "NetworkManager.dll";
constexpr const char *kRuntime = "msvcr71.dll";
constexpr const char *kCppLibrary = "msvcp71.dll";
constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED
// The clock's rate: an arbitrary one, below what a machine of 2006 ran, so
// that a wait on the clock ends in fewer instructions.
constexpr uint64_t kInstructionsPerMs = 50000;
// What the setup writes, and the program reads at 0x478a40
// (docs/engines/stlegacy/research/disc-and-install.md).
constexpr const char *kSettingsKey = "HKEY_LOCAL_MACHINE\\Software\\Bethesda Softworks\\Legacy\\Settings";

bool sameName(const std::string &a, const std::string &b) {
    return fs::toLower(a) == fs::toLower(b);
}

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, Options options)
    : _gameDir(std::move(gameDir)), _saveDir(std::move(saveDir)), _options(std::move(options)) {
    // Its imports and the stand-ins it needs take more native functions
    // than the usual room: with it, a few hundred go without (measured).
    _cpu = std::make_unique<x86::Cpu>(_options.memoryMb << 20, 2 * x86::Cpu::kUsualNatives);
    // The stack at the top, so that the bottom is free for images: the
    // program, which has no relocations, at 0x400000, and its DLLs where
    // they ask to be.
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    _process->useHostThreads();
    _process->setProgram(kProgram, "C:\\");
    if (!_options.hostClock) {
        _process->milliseconds = [this] {
            if (_hostFrom.load(std::memory_order_acquire))
                return uint32_t(_hostBase + uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(
                                                         std::chrono::steady_clock::now() - _hostAt)
                                                         .count()));
            return uint32_t(_cpu->executed() / kInstructionsPerMs + _idleMs);
        };
        _process->idleTick = [this] {
            if (_hostFrom.load(std::memory_order_acquire))
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            else
                ++_idleMs;
        };
        _process->fixedDate = x86::Win32Process::kTestDate;
    }
    _process->timeStampFromClock();
    std::error_code ec;
    if (_saveDir.empty()) {
        _setUp = Error::fail("No save folder: the program's writes would go to the game's folder");
    } else if (within(_gameDir, _saveDir)) {
        _setUp = Error::fail("The save folder is in the game's folder, which the program mustn't write to");
    } else {
        // It asks for My Documents without CSIDL_FLAG_CREATE (0x4679f0),
        // which finds no folder unless it's there; and GetTempPathA's
        // folder is the host's to make.
        std::filesystem::create_directories(_saveDir / "My Documents", ec);
        std::filesystem::create_directories(_saveDir / "WINDOWS" / "TEMP", ec);
    }
    _process->addDrive({'C', _gameDir, _saveDir, kFixedDrive, "", 0x12345678});
    _process->setRegistryString(kSettingsKey, "ProductLanguage", "EN");

    _media = std::make_unique<x86::MediaLibraries>(*_process, x86::MediaLibraries::Machine{});
    _process->useEraGdi(); // CreateBitmap and Polyline, among its GDI32 imports, are only there with it
    _media->directInput().provideVersion8();
    _winsock = std::make_unique<x86::Winsock>(*_process, nullptr);
    // A desktop of 2006, which a windowed device takes the format of.
    _process->screenWidth = 1024;
    _process->screenHeight = 768;
    _process->screenBits = 32;
    _d3d9 = std::make_unique<x86::Direct3d9>(*_process);
    _d3dx9 = std::make_unique<x86::D3dx9>(*_process, 27, _d3d9.get());
    // Silent: the host has no mixer yet.
    _bink = std::make_unique<x86::Bink>(*_process, nullptr);
    _process->provideXpCalls();
    bool ownRuntime = false;
    for (const std::string &name : _options.ownDlls) {
        if (sameName(name, kProgram) || sameName(name, kNetwork))
            _setUp = Error::fail(name + " is always loaded");
        ownRuntime = ownRuntime || sameName(name, kRuntime);
        _ownCppLibrary = _ownCppLibrary || sameName(name, kCppLibrary);
    }
    if (!ownRuntime)
        x86::addMsvcr71(*_process);
    // An import is bound to a stand-in before a module's export, so the
    // game's own file would be called only for what the stand-in hasn't.
    // The game's runtimes are the exceptions, as each is used whole in
    // place of Reluva's: MSVCR71's stand-ins aren't added, and Reluva's
    // MSVCP71, a module rather than stand-ins, isn't loaded.
    for (const std::string &name : _options.ownDlls)
        if (!sameName(name, kRuntime) && !sameName(name, kCppLibrary) && _process->providesAny(name))
            _setUp = Error::fail("Reluva stands in for " + name + ", so its own file can't be used in its place");
}

GameProcess::~GameProcess() = default;

Error GameProcess::loadFile(const std::string &name, const x86::Win32Process::Module *&out) {
    const auto path = fs::findFile(_gameDir, name);
    if (!path)
        return Error::fail("No " + name + " in " + _gameDir.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("Cannot read " + path->string());
    if (name == kProgram) {
        // Its DLLs, loaded first, are kept out of its place.
        PeImage pe;
        if (!parsePe(file, pe) && !pe.pe32Plus)
            _process->setProgramArea(uint32_t(pe.imageBase), pe.imageSize);
    }
    if (Error e = _process->load(path->filename().string(), file, out))
        return Error::fail(name + ": " + e.message);
    _files.emplace_back(out, path->lexically_relative(_gameDir).generic_string());
    return Error::success();
}

std::vector<std::string> GameProcess::loadOrder() const {
    // Each DLL's imports, by the names given.
    std::vector<std::pair<std::string, std::vector<std::string>>> left;
    for (const std::string &name : _options.ownDlls) {
        std::vector<std::string> imports;
        std::vector<uint8_t> file;
        PeImage pe;
        if (const auto path = fs::findFile(_gameDir, name); path && readFile(*path, file) && !parsePe(file, pe))
            for (const PeImage::ImportedDll &dll : pe.imports)
                imports.push_back(x86::Win32Process::dllKey(dll.name));
        left.emplace_back(name, std::move(imports));
    }
    std::vector<std::string> order;
    while (!left.empty()) {
        // The first that imports from none of those left; the first, if
        // they import from each other.
        auto next = std::find_if(left.begin(), left.end(), [&](const auto &dll) {
            return std::none_of(left.begin(), left.end(), [&](const auto &other) {
                return std::count(dll.second.begin(), dll.second.end(), x86::Win32Process::dllKey(other.first));
            });
        });
        if (next == left.end())
            next = left.begin();
        order.push_back(next->first);
        left.erase(next);
    }
    order.emplace_back(kNetwork);
    return order;
}

Error GameProcess::load() {
    if (_setUp)
        return _setUp;
    if (_program)
        return Error::fail(std::string(kProgram) + " is loaded already");
    const std::vector<std::string> order = loadOrder();
    // Reluva's MSVCP71 binds to the C runtime, so it comes after the
    // game's msvcr71.dll if that's loaded, and before all the rest.
    auto cppLibraryAt = order.begin();
    if (const auto runtime =
            std::find_if(order.begin(), order.end(), [](const std::string &n) { return sameName(n, kRuntime); });
        runtime != order.end())
        cppLibraryAt = runtime + 1;
    for (auto name = order.begin();; ++name) {
        if (name == cppLibraryAt && !_ownCppLibrary) {
            if (Error e = x86::loadMsvcp71(*_process, _cppLibrary))
                return Error::fail("Reluva's MSVCP71.dll: " + e.message);
            _dlls.push_back(_cppLibrary);
        }
        if (name == order.end())
            break;
        const x86::Win32Process::Module *m = nullptr;
        if (Error e = loadFile(*name, m))
            return e;
        _dlls.push_back(m);
    }
    return loadFile(kProgram, _program);
}

Error GameProcess::start(uint32_t &exitCode) {
    exitCode = 0;
    if (!_program)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    for (const x86::Win32Process::Module *dll : _dlls)
        if (Error e = _process->attach(*dll))
            return e;
    return _process->run(*_program, exitCode);
}

void GameProcess::hostClockFromNow() {
    if (_options.hostClock || _hostFrom.load(std::memory_order_acquire))
        return;
    // Its milliseconds go on from where they are, so the program sees no
    // step back or jump.
    _hostBase = _cpu->executed() / kInstructionsPerMs + _idleMs;
    _hostAt = std::chrono::steady_clock::now();
    _hostFrom.store(true, std::memory_order_release);
}

std::string GameProcess::fileOf(const x86::Win32Process::Module &module) const {
    for (const auto &[m, file] : _files)
        if (m == &module)
            return file;
    return {};
}

bool GameProcess::within(const std::filesystem::path &folder, const std::filesystem::path &path) {
    std::error_code ec;
    const std::filesystem::path relative =
        std::filesystem::weakly_canonical(path, ec).lexically_relative(std::filesystem::weakly_canonical(folder, ec));
    return !relative.empty() && *relative.begin() != "..";
}

} // namespace reluva::stlegacy
