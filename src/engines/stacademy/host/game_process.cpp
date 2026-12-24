// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stacademy/host/game_process.h"

#include "engines/stacademy/detection.h"

#include "common/fs.h"
#include "common/stream.h"

#include <array>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

namespace reluva::stacademy {

namespace {

constexpr uint32_t kFixedDrive = 3; // DRIVE_FIXED
constexpr uint32_t kCdDrive = 5;    // DRIVE_CDROM
constexpr uint32_t kMemory = 256u << 20;
constexpr uint32_t kNetworkDown = 10091; // WSASYSNOTREADY

// What the installer writes in the game's folder: its films and voices are
// on the CD.
constexpr const char *kSettingsFile = "sfa.cfg";
constexpr std::string_view kSettings = "moviePath=D:\nvoicePath=D:\n";

// The start of the function that asks for a CD, its number in ECX, and
// waits for it: a sub esp, then EDX and the registers kept, the number in
// EBX. The two programs have it at different places (0x43d980 in sfa.exe,
// 0x43e4f0 in sfad3d.exe).
constexpr std::array<uint8_t, 17> kDiscRequest = {0x81, 0xec, 0x50, 0x04, 0x00, 0x00, 0x89, 0x54, 0x24,
                                                  0x0c, 0x53, 0x56, 0x8b, 0xd9, 0x57, 0x55, 0xe8};
constexpr uint32_t kDiscRequestReplaced = 6; // its sub esp
constexpr uint8_t kDiscRequestArguments = 8; // bytes it pops
constexpr uint32_t kEax = 0;
constexpr uint32_t kEcx = 1;

// WSOCK32's functions the program imports, by ordinal, and how many
// arguments each takes: there's no network yet, so each fails.
constexpr std::pair<int, int> kWinsock[] = {{2, 3},  {3, 1},  {6, 3},  {9, 1},   {12, 1},  {17, 6},
                                            {20, 6}, {21, 5}, {23, 3}, {111, 0}, {115, 2}, {116, 0}};
constexpr int kWsaStartup = 115;

} // namespace

GameProcess::GameProcess(std::filesystem::path gameDir, std::filesystem::path saveDir, std::string program)
    : _dir(std::move(gameDir)), _saveDir(std::move(saveDir)), _program(std::move(program)) {
    _cpu = std::make_unique<x86::Cpu>(kMemory);
    _process = std::make_unique<x86::Win32Process>(*_cpu, _program, true, true);
    _process->useHostThreads();
    _process->setProgram(_program, "C:\\");
    if (!_saveDir.empty()) {
        std::error_code ec;
        // The installer makes savegame, and the program doesn't.
        std::filesystem::create_directories(_saveDir / "savegame", ec);
    }
    _process->addDrive({'C', _dir, _saveDir, kFixedDrive, "SFA", 0x12345678});
    insertDisc(1);
    _directX = std::make_unique<x86::DirectX>(*_process);
    _directX->modes.insert(_directX->modes.begin(), {{640, 480, 8}, {800, 600, 8}});
    _directInput = std::make_unique<x86::DirectInput>(*_process);
    _joysticks = std::make_unique<x86::Joysticks>(*_process);
    _directSound = std::make_unique<x86::DirectSound>(*_process);
    for (const auto &[ordinal, arguments] : kWinsock) {
        const uint32_t result = ordinal == kWsaStartup ? kNetworkDown : 0xffffffffu;
        _process->provideStdcall("WSOCK32.dll", "#" + std::to_string(ordinal), arguments,
                                 [result](x86::Cpu &) { return result; });
    }
}

bool GameProcess::insertDisc(int disc) {
    if (disc < 1 || disc > kDiscCount)
        return false;
    if (disc == _disc)
        return true;
    std::string folder = discPrefix(disc);
    folder.pop_back();
    const auto path = fs::findDirectory(_dir, folder);
    if (!path)
        return false;
    _process->addDrive({'D', *path, {}, kCdDrive, "SFACD_" + std::to_string(disc), 0x0ced0u + uint32_t(disc)});
    _disc = disc;
    return true;
}

Error GameProcess::load() {
    const auto path = fs::findFile(_dir, _program);
    if (!path)
        return Error::fail("No " + _program + " in " + _dir.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("Cannot read " + path->string());
    if (Error e = writeSettings())
        return e;
    if (Error e = _process->load(_program, file, _exe))
        return Error::fail(_program + ": " + e.message);
    return answerDiscRequests();
}

Error GameProcess::writeSettings() const {
    if (_saveDir.empty() || fs::findFile(_saveDir, kSettingsFile))
        return Error::success();
    const std::vector<uint8_t> text(kSettings.begin(), kSettings.end());
    if (!writeFile(_saveDir / kSettingsFile, text))
        return Error::fail("Cannot write " + (_saveDir / kSettingsFile).string());
    return Error::success();
}

Error GameProcess::answerDiscRequests() {
    x86::Cpu &c = *_cpu;
    uint32_t request = 0;
    for (uint32_t a = _exe->base; a + kDiscRequest.size() <= _exe->base + _exe->size && !request; ++a) {
        size_t same = 0;
        while (same < kDiscRequest.size() && c.read8(a + uint32_t(same)) == kDiscRequest[same])
            ++same;
        if (same == kDiscRequest.size())
            request = a;
    }
    if (!request)
        return Error::fail(_program + " isn't a release Reluva knows how to change CDs for.");
    const uint32_t native = c.addNative("disc request", [this](x86::Cpu &cpu) {
        cpu.reg[kEax] = insertDisc(int(cpu.reg[kEcx])) ? 1 : 0;
        return 0u;
    });
    // With the CD put in, it returns 1, as it does once the player has;
    // else it goes on to ask.
    std::vector<uint8_t> code = {
        0x51, 0x52, // push ecx; push edx
        0xe8, 0,
        0,    0,
        0,          // call native
        0x5a, 0x59, // pop edx; pop ecx
        0x85, 0xc0, // test eax, eax
        0x74, 0x03, // jz past the ret
        0xc2, kDiscRequestArguments,
        0, // ret 8
    };
    code.insert(code.end(), kDiscRequest.begin(), kDiscRequest.begin() + kDiscRequestReplaced);
    code.insert(code.end(), {0xe9, 0, 0, 0, 0}); // jmp back
    const auto size = uint32_t(code.size());
    const uint32_t at = _process->memory().alloc(size);
    if (!native || !at)
        return Error::fail("No memory for " + _program + "'s changes of CD");
    for (uint32_t i = 0; i < size; ++i)
        c.write8(at + i, code[i]);
    c.write32(at + 3, native - (at + 7));
    c.write32(at + size - 4, request + kDiscRequestReplaced - (at + size));
    c.write8(request, 0xe9);
    c.write32(request + 1, at - (request + 5));
    c.write8(request + 5, 0x90);
    return Error::success();
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(_program + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::stacademy
