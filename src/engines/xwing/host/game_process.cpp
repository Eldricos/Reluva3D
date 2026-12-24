// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"

#include <system_error>
#include <utility>
#include <vector>

namespace reluva::xwing {

namespace {

// More than any machine of its time had: a mission holds every ship's models
// and pictures at once.
constexpr uint32_t kMemory = 256u << 20;
constexpr const char *kRegistryKey =
    "HKEY_LOCAL_MACHINE\\SOFTWARE\\LucasArts Entertainment Company LLC\\X-Wing Alliance\\v1.0";
constexpr std::array<const char *, size_t(kCdCount)> kCdLabels = {"XWA__DISK_1", "XWA_DISK_2"};

// The program's check that a CD is in its drive, release 1.0's, and its
// first instruction, mov al, [the drive's letter]. Its argument is 0 for
// CD 1, else CD 2: it opens that CD's DISK1.ID or DISK2.ID and a voice.
constexpr uint32_t kCdCheck = 0x52c730;
constexpr std::array<uint8_t, 5> kCdCheckStart = {0xa0, 0x77, 0xee, 0xa9, 0x00};

// What the program asks for that isn't there to be had.
void addAbsent(x86::Win32Process &process) {
    // DirectPlayCreate, by its ordinal (called at 0x532c7b): the game wants
    // IDirectPlay4 of it, which the emulator's DirectPlay hasn't.
    process.provideStdcall("DPLAYX.dll", "#1", 3, [](x86::Cpu &) { return 0x80004005u; }); // E_FAIL
    // The publisher's web page: no browser is opened.
    process.provideStdcall("SHELL32.dll", "ShellExecuteA", 6, [](x86::Cpu &) { return 31u; }); // SE_ERR_NOASSOC
}

} // namespace

GameProcess::GameProcess(const std::filesystem::path &install,
                         const std::array<std::filesystem::path, size_t(kCdCount)> &cds,
                         const std::filesystem::path &saveFolder, const std::string &commandLine)
    : _install(install), _cds(cds), _cpu(std::make_unique<x86::Cpu>(kMemory)) {
    std::error_code ec;
    std::filesystem::create_directories(saveFolder, ec);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kXwaProgram, true, true);
    x86::Win32Process &p = *_process;
    p.setProgram(kXwaProgram, "C:\\");
    p.setCommandLine(kXwaProgram + std::string(commandLine.empty() ? "" : " ") + commandLine);
    p.addDrive({'C', install, saveFolder, 3, "XWA", 0x12345678});
    if (!insertCd(1))
        insertCd(2);
    p.setRegistryString(kRegistryKey, "CD Path", "D:\\");
    p.setRegistryString(kRegistryKey, "Install Path", "C:\\");
    p.useHostThreads();
    // For DrawTextA, SetMapMode and Rectangle, with which it draws messages
    // straight on the screen (0x53fd4b).
    p.useEraGdi();
    _directX = std::make_unique<x86::DirectX>(p);
    _directX->modes = {{640, 480, 8},   {640, 480, 16},  {800, 600, 16},
                       {1024, 768, 16}, {1152, 864, 16}, {1600, 1200, 16}};
    _directX->timedVerticalBlank = true; // each frame of flight waits for one to begin (0x506ab6)
    _directInput = std::make_unique<x86::DirectInput>(p);
    _directSound = std::make_unique<x86::DirectSound>(p);
    _joysticks = std::make_unique<x86::Joysticks>(p);
    addAbsent(p);
}

GameProcess::~GameProcess() = default;

bool GameProcess::insertCd(int number) {
    if (number < 1 || number > kCdCount || _cds[size_t(number - 1)].empty())
        return false;
    if (number == _cdInDrive)
        return true;
    _process->addDrive(
        {'D', _cds[size_t(number - 1)], {}, 5, kCdLabels[size_t(number - 1)], 0x0ced0u + uint32_t(number)});
    _cdInDrive = number;
    return true;
}

Error GameProcess::loadModule(const char *name, const x86::Win32Process::Module *&module) {
    const auto path = fs::findFile(_install, name);
    if (!path)
        return Error::fail(std::string(name) + " isn't in " + _install.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("can't read " + path->string());
    if (Error e = _process->load(name, file, module))
        return Error::fail(std::string(name) + ": " + e.message);
    return Error::success();
}

Error GameProcess::load() {
    const x86::Win32Process::Module *movies = nullptr;
    if (Error e = loadModule("TGSMUSH.DLL", movies))
        return e;
    if (Error e = loadModule(kXwaProgram, _exe))
        return e;
    hookCdCheck();
    return _process->attach(*movies);
}

// The CD check starts by a jump to a trampoline, which puts the CD it asks
// for in the drive, as a player would have, then runs the instruction the
// jump replaced and goes on.
void GameProcess::hookCdCheck() {
    x86::Cpu &c = *_cpu;
    constexpr uint32_t kSize = uint32_t(kCdCheckStart.size());
    for (uint32_t i = 0; i < kSize; ++i)
        if (!c.valid(kCdCheck + i, 1) || c.read8(kCdCheck + i) != kCdCheckStart[i])
            return;
    // Called from the trampoline: its return address, the check's caller's,
    // then the check's argument.
    const uint32_t native = c.addNative("CD check", [this](x86::Cpu &cpu) {
        insertCd(cpu.arg(1) ? 2 : 1);
        return 0u;
    });
    const uint32_t trampoline = _process->memory().alloc(16);
    if (!native || !trampoline)
        return;
    c.write8(trampoline, 0xe8); // call the native
    c.write32(trampoline + 1, native - (trampoline + 5));
    for (uint32_t i = 0; i < kSize; ++i)
        c.write8(trampoline + 5 + i, kCdCheckStart[i]);
    c.write8(trampoline + 10, 0xe9); // back to the check
    c.write32(trampoline + 11, kCdCheck + kSize - (trampoline + 15));
    c.write8(kCdCheck, 0xe9);
    c.write32(kCdCheck + 1, trampoline - (kCdCheck + kSize));
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kXwaProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::xwing
