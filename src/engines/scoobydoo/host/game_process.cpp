// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/scoobydoo/host/game_process.h"

#include "engines/scoobydoo/detection.h"

#include "common/fs.h"
#include "common/stream.h"
#include "emulation/x86/content_patch.h"
#include "emulation/x86/directx/directx.h"

#include <system_error>

namespace reluva::scoobydoo {

namespace {

constexpr const char *kProgram = "Scooby.exe";
// The program finds its CD by this label, its string 475 (0x42abcc).
constexpr const char *kCdLabel = "JINX";
constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED
constexpr uint32_t kCdDrive = 5;    // DRIVE_CDROM

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, uint32_t memoryMb)
    : GameProcess(std::move(gameDir), std::move(saveDir), {}, memoryMb) {
}

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, ContentFolderStart content,
                         uint32_t memoryMb)
    : _dir(std::move(gameDir)), _patches(std::move(content.patches)) {
    _cpu = std::make_unique<x86::Cpu>(memoryMb << 20);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    // It makes threads (an event thread, a movie player's) that wait on
    // each other.
    _process->useHostThreads();
    _process->setProgram(kProgram, "C:\\");
    _process->timeStampFromClock();
    // It draws its view in WM_PAINT and waits for the first one, which
    // Windows sends when a window is first shown.
    _process->paintOnShow = true;
    // Its stage picks the cursor on WM_SETCURSOR (0x421539).
    _process->setCursorMessages = true;
    // It asks for 640 by 480 (running.md), and its frame window fills that.
    _process->screenWidth = 640;
    _process->screenHeight = 480;
    if (!saveDir.empty()) {
        std::error_code ec;
        std::filesystem::create_directories(saveDir, ec);
    }
    _process->addDrive({'C', _dir, std::move(saveDir), kFixedDrive, "", 0x12345678, content.layers});
    std::string cd(kCdFolder);
    cd.pop_back();
    if (const auto cdDir = fs::findDirectory(_dir, cd))
        _process->addDrive(
            {'D', *cdDir, {}, kCdDrive, kCdLabel, 0x4a494e58, driveLayers(content.layers, _dir, *cdDir)});
    _media = std::make_unique<x86::MediaLibraries>(*_process, x86::MediaLibraries::Machine{});
    // Checked with these alone; what it would choose among them all isn't known.
    _media->directX().formats = x86::DirectX::Formats::kPlain;
}

Error GameProcess::load() {
    const auto path = fs::findFile(_dir, kProgram);
    if (!path)
        return Error::fail(std::string("No ") + kProgram + " in " + _dir.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("Cannot read " + path->string());
    if (Error e = _process->load(kProgram, file, _exe))
        return Error::fail(std::string(kProgram) + ": " + e.message);
    // Agreed to with the release's bytes, as the game's folder has them;
    // before the program runs.
    if (Error e = x86::applyContentPatches(*_cpu, *_exe, "scooby.exe", file, _patches, [this](const std::string &line) {
            if (_process->output)
                _process->output(line);
        }))
        return e;
    if (soundStarted)
        hookSoundStarted();
    return Error::success();
}

// A sound object starting to play makes its stream (0x41c587, 0x41ae70),
// which a sounds file's list makes (0x41b320; thiscall, the list in ecx,
// then where the stream goes and the sound's entry). The list's file is
// at +0x5c, and keeps its number at +0x43c. A trampoline at the maker's
// start calls a native, runs the six bytes it replaced, and goes on.
void GameProcess::hookSoundStarted() {
    constexpr uint32_t kMaker = 0x41b320;
    static constexpr uint8_t kStart[] = {0x83, 0xec, 0x2c, // sub esp, 0x2c
                                         0x53,             // push ebx
                                         0x8b, 0xd9};      // mov ebx, ecx
    x86::Cpu &c = *_cpu;
    if (!c.valid(kMaker, sizeof kStart))
        return;
    for (uint32_t i = 0; i < sizeof kStart; ++i)
        if (c.read8(kMaker + i) != kStart[i])
            return;
    // cdecl, called from the trampoline: its return address, the maker's
    // caller's, then the maker's arguments.
    const uint32_t native = c.addNative("Scooby.exe sound started", [this](x86::Cpu &cpu) {
        const uint32_t list = cpu.reg[x86::Cpu::ECX];
        if (!cpu.valid(list + 0x5c, 4))
            return 0u;
        const uint32_t file = cpu.read32(list + 0x5c);
        if (cpu.valid(file + 0x43c, 2))
            soundStarted(cpu.read16(file + 0x43c), uint16_t(cpu.arg(2)));
        return 0u;
    });
    const uint32_t trampoline = _process->memory().alloc(16);
    if (!native || !trampoline)
        return;
    c.write8(trampoline, 0xe8); // call the native
    c.write32(trampoline + 1, native - (trampoline + 5));
    for (uint32_t i = 0; i < sizeof kStart; ++i)
        c.write8(trampoline + 5 + i, kStart[i]);
    c.write8(trampoline + 11, 0xe9); // jmp back after them
    c.write32(trampoline + 12, (kMaker + sizeof kStart) - (trampoline + 16));
    c.write8(kMaker, 0xe9); // jmp trampoline
    c.write32(kMaker + 1, trampoline - (kMaker + 5));
    c.write8(kMaker + 5, 0x90);
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::scoobydoo
