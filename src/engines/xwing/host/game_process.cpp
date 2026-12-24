// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"

#include <algorithm>
#include <chrono>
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
// Where the check returns to when it only asks which CD is there, first
// about CD 1, then about CD 2: the CD stays the one it is. As the front
// end begins, and before each flight; elsewhere it wants the CD it names.
constexpr std::array<uint32_t, 6> kCdLooks = {0x55b252, 0x55b26f, 0x55b296, 0x55b2ab, 0x574b45, 0x574b60};

// The routine that reads the joystick for a frame of flight, release 1.0's,
// and its first instruction, mov eax, [whether there's a joystick].
constexpr uint32_t kFlightStick = 0x507820;
constexpr std::array<uint8_t, 5> kFlightStickStart = {0xa1, 0xc8, 0xd2, 0x76, 0x00};

// Whether the game draws with Direct3D, alone and in multiplayer, release
// 1.0's: use_3d_hardware1 and 2, as config.cfg is read (0x51df07, 0x51df2d).
constexpr std::array<uint32_t, 2> kDirect3D = {0xaf793c, 0xaf793d};

// Where release 1.0 has chosen flight's size, by its options, and goes on
// with it, by mov edx, [a constant]: the width in eax and in two variables,
// the height in ecx. How far the view is zoomed and how large its gauges
// are go by the option, not the width (0x5092e0).
constexpr uint32_t kSizeChosen = 0x504736;
constexpr std::array<uint8_t, 6> kSizeChosenStart = {0x8b, 0x15, 0x64, 0x70, 0x59, 0x00};
constexpr std::array<uint32_t, 2> kWidth = {0x906014, 0x5ecdd0};
constexpr int kWidest = 1600; // no view is set wider (0x507fc7)

int64_t nowMillis() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

// What the program asks for that isn't there to be had.
void addAbsent(x86::Win32Process &process) {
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
    _directX->modes = {{640, 480, 8},   {640, 480, 16},   {800, 600, 16},  {1024, 768, 16},
                       {1152, 864, 16}, {1280, 1024, 16}, {1600, 1200, 16}};
    _directX->timedVerticalBlank = true; // each frame of flight waits for one to begin (0x506ab6)
    _directInput = std::make_unique<x86::DirectInput>(p);
    _directSound = std::make_unique<x86::DirectSound>(p);
    _joysticks = std::make_unique<x86::Joysticks>(p);
    _directPlay = std::make_unique<x86::DirectPlay>(p);
    // Between the game's own calls to DirectPlay too, as while it loads.
    p.onSlice = [this](x86::Cpu &) {
        const int64_t now = nowMillis();
        int64_t last = _networkAt.load();
        if (now - last >= 20 && _networkAt.compare_exchange_strong(last, now))
            _directPlay->update();
    };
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

int GameProcess::widened(int height, int across, int down) {
    const int width = down > 0 ? (height * across / down + 1) / 2 * 2 : 0;
    return width <= kWidest ? width : 0;
}

void GameProcess::useWidescreen(int across, int down) {
    _across = across;
    _down = down;
    const std::vector<x86::DirectX::Mode> own = _directX->modes;
    for (const x86::DirectX::Mode &mode : own)
        if (const int width = widened(mode.height, across, down); width && mode.bits == 16)
            _directX->modes.push_back({width, mode.height, mode.bits});
}

void GameProcess::useDirect3D() {
    if (!_release10)
        return;
    for (uint32_t at : kDirect3D)
        if (!_cpu->read8(at))
            _cpu->write8(at, 1);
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
    // At the check, its argument follows the return address the trampoline
    // was reached with.
    hook(kCdCheck, kCdCheckStart, "CD check", [this](x86::Cpu &cpu) {
        if (std::find(kCdLooks.begin(), kCdLooks.end(), cpu.arg(0)) == kCdLooks.end())
            insertCd(cpu.arg(1) ? 2 : 1);
    });
    _release10 = hook(kFlightStick, kFlightStickStart, "flight stick", [this](x86::Cpu &) { _flewAt = nowMillis(); });
    if (_across)
        hook(kSizeChosen, kSizeChosenStart, "flight size", [this](x86::Cpu &cpu) {
            const int width = widened(int(cpu.reg[x86::Cpu::ECX]), _across, _down);
            if (!width)
                return;
            cpu.reg[x86::Cpu::EAX] = uint32_t(width);
            for (uint32_t at : kWidth)
                cpu.write32(at, uint32_t(width));
        });
    return _process->attach(*movies);
}

// A jump there leads to a trampoline, which makes the call, then runs the
// instruction the jump replaced and goes on.
bool GameProcess::hook(uint32_t address, std::span<const uint8_t> start, const char *name,
                       std::function<void(x86::Cpu &)> call) {
    x86::Cpu &c = *_cpu;
    const uint32_t size = uint32_t(start.size());
    for (uint32_t i = 0; i < size; ++i)
        if (!c.valid(address + i, 1) || c.read8(address + i) != start[i])
            return false;
    const uint32_t native = c.addNative(name, [call = std::move(call)](x86::Cpu &cpu) {
        call(cpu);
        return 0u;
    });
    const uint32_t trampoline = _process->memory().alloc(size + 10);
    if (!native || !trampoline)
        return false;
    c.write8(trampoline, 0xe8); // call the native
    c.write32(trampoline + 1, native - (trampoline + 5));
    for (uint32_t i = 0; i < size; ++i)
        c.write8(trampoline + 5 + i, start[i]);
    c.write8(trampoline + 5 + size, 0xe9); // back to the routine
    c.write32(trampoline + 6 + size, address + size - (trampoline + 10 + size));
    c.write8(address, 0xe9);
    c.write32(address + 1, trampoline - (address + 5));
    return true;
}

bool GameProcess::flying() const {
    constexpr int64_t kSlowestFrame = 500; // milliseconds
    const int64_t at = _flewAt;
    return at >= 0 && nowMillis() - at < kSlowestFrame;
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kXwaProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::xwing
