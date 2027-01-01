// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/host/game_process.h"

#include "engines/lithtech/detection.h"

#include "common/fs.h"
#include "common/stream.h"
#include "common/text.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <system_error>
#include <vector>

namespace reluva::lithtech {

namespace {

constexpr const char *kProgram = "client.exe";
constexpr const char *kMiles = "mss32.dll";
// Where the program sees the game. Not a drive's root, which the engine
// takes for no folder at all: what it wrote is then never read (running.md).
constexpr const char *kFolder = "MiniGolf";
constexpr const char *kFolderPath = "C:\\MiniGolf\\";
// What MiniGolf.exe starts it with (running.md).
constexpr const char *kCommandLine = R"(C:\MiniGolf\CLIENT.EXE -windowtitle "Mini-Golf Megaworld" -exedir C:\MiniGolf )"
                                     R"(-rez C:\MiniGolf\Music.rez -rez C:\MiniGolf\MiniGolf.rez -rez C:\MiniGolf)";
constexpr uint32_t kMemoryMb = 512;
constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED
// The priority the program gives the threads that load its files
// (0x1cde893), and the one they get.
constexpr int kIdlePriority = -15;
constexpr int kLoaderPriority = 1;
// Where client.exe looks at how often it has pushed an object off a corner
// by one unit, to stop at five tries (cmp ebp, 5), and the tries it gets.
constexpr uint32_t kPushChecks[] = {0x1cb9251, 0x1cb9266};
constexpr uint8_t kPushCheck[] = {0x83, 0xfd, 5};
constexpr uint8_t kPushes = 64;
// In cshell.dll, from its start: code that loads the address of the client
// shell's own record (mov ecx, [...]), and code that reads from that how
// the game stands (mov eax, [eax + 0x2780]).
constexpr const char *kShell = "cshell.dll";
constexpr uint32_t kShellLoad = 0x6c416;
constexpr uint8_t kShellLoadCode[] = {0x8b, 0x0d};
constexpr uint32_t kStateRead = 0x5577a;
constexpr uint8_t kStateReadCode[] = {0x8b, 0x80, 0x80, 0x27, 0, 0};
constexpr uint32_t kState = 0x2780;
constexpr uint32_t kPlaying = 1;
constexpr uint32_t kWmSysCommand = 0x112;
constexpr uint32_t kScClose = 0xf060;

} // namespace

GameProcess::GameProcess(const std::filesystem::path &gameDir, std::filesystem::path saveDir)
    : _dir(gameFolder(gameDir)) {
    _cpu = std::make_unique<x86::Cpu>(kMemoryMb << 20);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    x86::Win32Process &p = *_process;
    p.useHostThreads();
    p.setProgram(kProgram, kFolderPath);
    p.setCommandLine(kCommandLine);
    p.timeStampFromClock();
    p.screenWidth = 1024;
    p.screenHeight = 768;
    // A loader answers a request, then takes it off its queue; a main
    // thread that looks between the two waits forever for an answer it has
    // had (running.md). Above the main thread's priority, a loader does
    // both before the main thread runs.
    p.threadPriority = [](const x86::Win32Process::Thread &, int asked) {
        return asked == kIdlePriority ? kLoaderPriority : asked;
    };
    if (!saveDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(saveDir, ec);
    }
    p.addDrive({'C', _dir, std::move(saveDir), kFixedDrive, "", 0x12345678, kFolder});
    _media = std::make_unique<x86::MediaLibraries>(p, x86::MediaLibraries::Machine{});
    // Checked with these alone; what it would choose among them all isn't known.
    directX().formats = x86::DirectX::Formats::kPlain;
    p.moduleLoaded = [this](const x86::Win32Process::Module &m) {
        if (!text::equalsIgnoreCase(m.name, kShell) || m.size < kShellLoad + 6)
            return;
        const uint8_t *code = _cpu->bytes() + m.base;
        if (std::equal(std::begin(kShellLoadCode), std::end(kShellLoadCode), code + kShellLoad) &&
            std::equal(std::begin(kStateReadCode), std::end(kStateReadCode), code + kStateRead))
            _shellAt = _cpu->read32(m.base + kShellLoad + 2);
    };
    p.provideXpCalls();
    p.useEraGdi();
    _sockets = std::make_unique<x86::Winsock>(p, nullptr); // it starts them, and there's no network
}

Error GameProcess::load() {
    auto load = [this](const char *name, const x86::Win32Process::Module *&module) {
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
    const x86::Win32Process::Module *miles = nullptr;
    if (Error e = load(kMiles, miles))
        return e;
    if (Error e = load(kProgram, _exe))
        return e;
    pushHarder();
    return Error::success();
}

// Five units don't free a ball that went further into a corner in one
// frame. The program then puts it back where it was, still at speed, and
// does the same for ever: the putt never ends (running.md).
void GameProcess::pushHarder() {
    const uint32_t end = _exe->base + _exe->size;
    for (const uint32_t at : kPushChecks) {
        if (at < _exe->base || at + sizeof(kPushCheck) > end)
            continue;
        if (!std::equal(std::begin(kPushCheck), std::end(kPushCheck), _cpu->bytes() + at))
            continue;
        _cpu->write8(at + 2, kPushes);
        _cpu->noteWrite(at + 2, 1);
    }
}

bool GameProcess::playing() {
    x86::Cpu &cpu = *_cpu;
    return _shellAt && cpu.valid(cpu.read32(_shellAt), kState + 4) &&
           cpu.read32(cpu.read32(_shellAt) + kState) == kPlaying;
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

void GameProcess::close() {
    _process->postMessage(_process->mainWindow(), kWmSysCommand, kScClose, 0);
}

} // namespace reluva::lithtech
