// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/host/game_process.h"

#include "engines/hasbroclassic/detection.h"
#include "engines/hasbroclassic/host/carrying.h"
#include "engines/hasbroclassic/host/leaving.h"
#include "engines/hasbroclassic/host/opening_movies.h"
#include "engines/hasbroclassic/host/saying_go.h"
#include "engines/hasbroclassic/host/second_chance.h"

#include "common/fs.h"
#include "common/stream.h"

#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace reluva::hasbroclassic {

namespace {

constexpr const char *kProgram = "ClassicCard.exe";
constexpr const char *kSmacker = "SMACKW32.DLL";
constexpr const char *kCdLabel = "PBCLASSIC";
constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED
constexpr uint32_t kCdDrive = 5;    // DRIVE_CDROM
constexpr uint32_t kMemory = 256u << 20;
constexpr uint32_t kNetworkMs = 10; // between the network's answers

constexpr const char *kRegistryKey = "HKEY_LOCAL_MACHINE\\Software\\Hasbro Interactive\\Classic";
// The settings it's played with. It was made for a screen of 256 colours,
// and in a window it expects a desktop of them.
constexpr std::pair<const char *, const char *> kSettings[] = {
    {"UseDirDraw", "TRUE"},   {"DirDrawFullScreen", "TRUE"},
    {"DirDrawBitDepth", "8"}, {"Display Resolution", "800 x 600"},
    {"INSTALLPATH", "C:\\"},
};

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, audio::Mixer *mixer, bool withCd,
                         std::shared_ptr<net::Sockets> sockets)
    : _dir(std::move(gameDir)) {
    _cpu = std::make_unique<x86::Cpu>(kMemory);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    // Its sound's threads wait on each other.
    _process->useHostThreads();
    _process->setProgram(kProgram, "C:\\");
    _process->timeStampFromClock();
    if (!saveDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(saveDir, ec);
    }
    _process->addDrive({'C', _dir, std::move(saveDir), kFixedDrive, "", 0x12345678});
    for (const auto &[name, value] : kSettings)
        _process->setRegistryString(kRegistryKey, name, value);
    std::string cd(kCdFolder);
    cd.pop_back();
    const auto cdDir = fs::findDirectory(_dir, cd);
    const bool hasCd = withCd && cdDir && fs::findFile(*cdDir, "Classic.pal");
    if (hasCd)
        _process->addDrive({'D', *cdDir, {}, kCdDrive, kCdLabel, 0x50424343});
    // Where it found its CD last, which it tries before it searches the
    // drives (0x403339): so it doesn't find the CD's folder on drive C:. It
    // only opens the file, which is empty on the CD, so with no CD its own
    // program does, and it plays without what the CD has.
    _process->setRegistryString(kRegistryKey, "PALFILE", hasCd ? "D:\\Classic.pal" : "C:\\ClassicCard.exe");

    x86::MediaLibraries::Machine machine;
    machine.waveMixer = mixer;
    _media = std::make_unique<x86::MediaLibraries>(*_process, machine);
    directX().formats = x86::DirectX::Formats::kPlain;
    directX().offerPalettized();
    _process->useEraGdi();
    // It maximizes its window, and takes the inside for its screen (0x418f72).
    _process->maximizeWindows = true;
    _process->provideXpCalls();
    // DirectSound by its class.
    directSound().provideVersion8();
    // Multiplayer asks for this machine's address, for TCP/IP play, before
    // it offers Hot Seat.
    _winsock = std::make_unique<x86::Winsock>(*_process, std::move(sockets));
    // DirectPlayCreate, by its number: only called to list the modems
    // (0x57550c), and there are none.
    constexpr uint32_t kUnavailable = 0x887700fa; // DPERR_UNAVAILABLE
    _process->provideStdcall("DPLAYX.dll", "#1", 3, [](x86::Cpu &) { return kUnavailable; });
    // The network is answered between the program's own calls too, as in a
    // movie, or the others would take it for lost.
    _process->onSlice = [this](x86::Cpu &) {
        const uint32_t now = _process->milliseconds();
        if (now - _networkAt < kNetworkMs)
            return;
        _networkAt = now;
        directPlay().update();
    };
}

Error GameProcess::load() {
    // The DLL first: the program imports from it.
    for (const auto &[name, module] : {std::pair{kSmacker, &_smacker}, std::pair{kProgram, &_exe}}) {
        const auto path = fs::findFile(_dir, name);
        if (!path)
            return Error::fail(std::string("No ") + name + " in " + _dir.string());
        std::vector<uint8_t> file;
        if (!readFile(*path, file))
            return Error::fail("Cannot read " + path->string());
        if (Error e = _process->load(name, file, *module))
            return Error::fail(std::string(name) + ": " + e.message);
    }
    // Another release's code may differ, and is left as it is.
    mendLeaving(*_cpu);
    mendCarrying(*_cpu);
    mendSayingGo(*_cpu);
    mendSecondChance(*_cpu);
    if (_skipOpeningMovies)
        skipOpeningMovies(*_cpu);
    return _process->attach(*_smacker);
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::hasbroclassic
