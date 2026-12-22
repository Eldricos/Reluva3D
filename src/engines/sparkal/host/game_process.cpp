// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/sparkal/host/game_process.h"

#include "graphics/gpu_compute.h"
#include "graphics/gpu_compute_record.h"

#include "common/fs.h"
#include "common/stream.h"

#include <chrono>
#include <system_error>
#include <vector>

namespace reluva::sparkal {

namespace {

constexpr const char *kProgram = "Streets.exe";
constexpr const char *kSmacker = "SMACKW32.DLL";

// What the program asks of Windows that no other game here does.
void addStandIns(x86::Win32Process &process, bool glide) {
    // Asked only for the largest format a codec has, to size its buffers
    // (0x51caa0); MS ADPCM's, with its seven coefficients, is 50 bytes.
    process.provideStdcall("MSACM32.dll", "acmMetrics", 3, [](x86::Cpu &thread) {
        constexpr uint32_t kMaxSizeFormat = 50; // ACM_METRIC_MAX_SIZE_FORMAT
        if (thread.arg(1) != kMaxSizeFormat)
            return 8u; // MMSYSERR_NOTSUPPORTED
        thread.write32(thread.arg(2), 50);
        return 0u;
    });
    // No Voodoo board: the program draws with its own software renderer.
    if (!glide)
        process.provideStdcall("glide2x.dll", "_grSstQueryBoards@4", 1, [](x86::Cpu &thread) {
            thread.write32(thread.arg(0), 0);
            return 1u;
        });
}

} // namespace

GameProcess::GameProcess(const std::filesystem::path &gameDir, const std::filesystem::path &saveFolder,
                         const std::string &commandLine, Renderer renderer)
    : _dir(gameDir), _cpu(std::make_unique<x86::Cpu>(256u << 20)) {
    // The careers' folder, which the installer makes empty (setup\SETUP.INS)
    // and an import has no file in: a career is written there as New Game
    // starts it (0x5727c0), and can't be in a folder that isn't there.
    std::error_code ec;
    std::filesystem::create_directories(saveFolder / "games" / "careers", ec);
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, true, true);
    x86::Win32Process &p = *_process;
    p.setProgram(kProgram, "C:\\");
    // -o2 is the program's own switch for its OpenGL renderer (0x470b46);
    // nothing else chooses it.
    std::string args = renderer == Renderer::kOpenGl ? "-o2" : "";
    if (!commandLine.empty())
        args += (args.empty() ? "" : " ") + commandLine;
    if (!args.empty())
        p.setCommandLine(std::string(kProgram) + " " + args);
    // An import is an install with the CD's data folders beside it, so
    // the one folder is both the install and the disc.
    p.addDrive({'C', gameDir, saveFolder, 3, "", 0x12345678});
    p.addDrive({'D', gameDir, {}, 5, "STREETS", 0x2f3e4d5c});
    // Its text in its own Haettenschweiler and in Arial, as the recordings
    // show it.
    p.trueTypeText = true;
    // Smacker's and the program's threads each on a thread of this machine.
    p.useHostThreads();
    // The network thread runs below normal priority and never waits
    // (0x492f30), and the main thread doesn't either. How often Windows 95
    // let it on is not known: 20 ms keeps network play moving (guessed).
    p.starvedAfter = 20;
    _directX = std::make_unique<x86::DirectX>(p);
    // The intro, the menus and the software renderer are 8-bit colour.
    _directX->modes.insert(_directX->modes.begin(), {{640, 480, 8}, {800, 600, 8}, {1024, 768, 8}});
    const bool glide = renderer == Renderer::kGlide;
    _directSound = std::make_unique<x86::DirectSound>(p);
    _directInput = std::make_unique<x86::DirectInput>(p);
    _joysticks = std::make_unique<x86::Joysticks>(p);
    _directPlay = std::make_unique<x86::DirectPlay>(p);
    // The network answered between the program's own calls to DirectPlay
    // too, so players can join a host whose menus aren't asking.
    p.onSlice = [this](x86::Cpu &c) {
        if (!_mirrorSet.load(std::memory_order_relaxed))
            mirrorOn(c);
        const int64_t now =
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
                .count();
        int64_t last = _networkAt.load();
        if (now - last >= 20 && _networkAt.compare_exchange_strong(last, now))
            _directPlay->update();
    };
    addStandIns(p, glide);
    if (glide) {
        // A Voodoo Graphics board, the 3dfx card of the game's year (1997).
        _glide = std::make_unique<glide::Glide2Dll>(*_cpu, p.memory(), glide::voodoo1Board());
        _glide->readFile = [&p](const std::string &path, std::vector<uint8_t> &bytes) {
            return readFile(p.hostPath(path, false), bytes);
        };
        _glide->provideTo(p);
    }
    // A window of 5:6:5 colour and 16-bit depth, double-buffered, as the
    // program asks for one in the 16-bit display mode it sets (0x539c40,
    // 0x53a764).
    if (renderer == Renderer::kOpenGl)
        _openGl = std::make_unique<gl::OpenGLDll>(p);
}

bool GameProcess::drawGlideOnGpu(std::string &error, std::function<void(const glide::FrameComparison &)> onComparison,
                                 const std::filesystem::path &record) {
    if (!_glide) {
        error = "no 3dfx board";
        return false;
    }
    std::unique_ptr<gfx::Compute> gpu = gfx::createCompute(error);
    if (!gpu)
        return false;
    const std::string device = gpu->deviceName();
    if (!record.empty()) {
        gpu = gfx::makeRecordingCompute(std::move(gpu), record, uint64_t(1) << 30, error);
        if (!gpu)
            return false;
    }
    gfx::Compute *const compute = gpu.get();
    std::unique_ptr<glide::Renderer> renderer = glide::makeGpuRenderer(std::move(gpu), error, &_glideBatches);
    if (!renderer)
        return false;
    _glideDrawnBy = "the GPU (" + device + ")";
    _glideGpu = compute;
    if (onComparison) {
        renderer = glide::makeComparingRenderer(std::move(renderer), std::move(onComparison));
        _glideDrawnBy += ", compared with software";
    }
    _glide->core().pipeline().setRenderer(std::move(renderer));
    return true;
}

GameProcess::~GameProcess() = default;

void GameProcess::mirrorOn(x86::Cpu &c) {
    // The drive's view (0x6ef44c, made at start-up by 0x451060) shows the
    // rear-view mirror while its field 4 isn't 0, and M flips it. Its
    // constructor leaves it as the heap had it: not 0 on Windows, where the
    // mirror is on at the first drive, and 0 in the emulator's heap. Set
    // once, as Windows' memory had it, and only in a view of this release's
    // class (vtable 0x5c3e1c, 0x451413).
    const uint32_t view = c.valid(0x6ef44c, 4) ? c.read32(0x6ef44c) : 0;
    if (!view || !c.valid(view, 8))
        return;
    if (c.read32(view) == 0x5c3e1c && c.read32(view + 4) == 0)
        c.write32(view + 4, 1);
    _mirrorSet = true;
}

Error GameProcess::load() {
    std::vector<uint8_t> file;
    const x86::Win32Process::Module *smack = nullptr;
    // The DLL first: the program imports from it.
    for (const char *name : {kSmacker, kProgram}) {
        const auto path = fs::findFile(_dir, name);
        if (!path)
            return Error::fail(std::string(name) + " isn't in " + _dir.string());
        if (!readFile(*path, file))
            return Error::fail("can't read " + path->string());
        const x86::Win32Process::Module *m = nullptr;
        if (Error e = _process->load(name, file, m))
            return Error::fail(std::string(name) + ": " + e.message);
        (name == kSmacker ? smack : _exe) = m;
    }
    return _process->attach(*smack);
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process->run(*_exe, exitCode);
}

} // namespace reluva::sparkal
