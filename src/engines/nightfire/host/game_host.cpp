// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nightfire/host/game_host.h"

#include "audio/mixer.h"
#include "common/fs.h"
#include "common/stream.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/directx/directx.h"
#include "emulation/x86/directx/dsound.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/time_split.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/winsock.h"
#include "engines/nightfire/host/offline_network.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace reluva::nightfire {

namespace {

using Module = x86::Win32Process::Module;

// The program the DLLs are told loaded them, and where: the install is
// drive C's root.
constexpr const char *kProgram = "Bond.exe";
constexpr const char *kFolder = "C:\\";
constexpr uint32_t kFixedDisk = 3;

// Platform.dll's memory banks' start (0x100010d0): stdcall, given where its
// result goes, the bank's size in bytes and a report file's name, which it
// doesn't keep. A result's first dword has its top bit set for success.
constexpr const char *kMembankInitialize = "?MembankInitialize@@YG?AVGbxResult@@HPBD@Z";
constexpr uint32_t kSucceeded = 0x80000000u;

// GUI_api's version and the size of its table (0x45014470): the version,
// the size, then Init, Shutdown and the menus' manager. Init takes a block
// of 16 dwords that starts with the same version and its own size.
constexpr uint32_t kGuiVersion = 1;
constexpr uint32_t kGuiApiSize = 0x14;
constexpr uint32_t kGuiInit = 0x08;
constexpr uint32_t kGuiBlockSize = 0x40;

// Sys_EngineAPI's version and the size of the table it fills (0x43095640).
constexpr uint32_t kApiVersion = 1;
constexpr uint32_t kApiSize = 0xb8;
// The table's entries the launcher calls to start the engine: the start
// (0x43094c10) and its second stage, which runs the config scripts
// (0x43094ee0).
constexpr uint32_t kStartEntry = 0x5c;
constexpr uint32_t kSecondStageEntry = 0x3c;
// Entries of the engine's table the launcher calls: adding console text
// (0x4303d820) and running a frame (0x43059090).
constexpr uint32_t kConsoleTextEntry = 0x2c;
constexpr uint32_t kFrameEntry = 0x50;
// What a frame says when the engine is quitting: 4 where it was told to
// say so, or a result of 3 (the demo's 0x4038a6-0x4038b0).
constexpr uint32_t kQuitState = 4;
constexpr uint32_t kQuitResult = 3;
// The host block the start copies (0x43094c24): 24 dwords. +0x08 is a
// byte, set for a dedicated server; from +0x20 are the launcher's functions.
constexpr uint32_t kHostBlockSize = 0x60;
constexpr uint32_t kFirstCallback = 0x20;
constexpr uint32_t kHostCheckDevice = 0x20;
constexpr uint32_t kHostEndCounts = 0x24;
constexpr uint32_t kHostNothing[] = {0x2c, 0x30, 0x34, 0x38, 0x4c};
constexpr uint32_t kHostLaunchGame = 0x44;
constexpr uint32_t kHostCdKey = 0x48;
constexpr uint32_t kHostPlayMovie = 0x50;
constexpr uint32_t kHostMenus = 0x5c;
// The engine entries GUI.dll's host block holds, by where in it: a
// material by its name (0x4500a74c; the engine's 0x430204b0 opens
// materials/<name>.rmt), one given a material and three bytes
// (0x4500aabf), one given what that returned (0x4500a979), console
// printing and text, a console variable's search, and the file helpers
// (a file loaded with its size, 0x4500194e, and let go, 0x4500182e). The
// demo's launcher fills its block so (0x402a8f-0x402b28).
constexpr std::pair<uint32_t, uint32_t> kGuiEngineEntries[] = {
    {0x10, 0x24}, {0x18, 0x1c}, {0x1c, 0x20}, {0x20, 0x34}, {0x24, 0x2c}, {0x28, 0x30},
    {0x2c, 0x10}, {0x30, 0xa4}, {0x34, 0xa8}, {0x38, 0xac}, {0x3c, 0xb0},
};
// Where it holds the renderer, its features and the maker of its video
// textures, which it calls with the renderer (0x4500c50c-0x4500c515).
constexpr uint32_t kGuiRender = 0x08;
constexpr uint32_t kGuiFeatures = 0x0c;
constexpr uint32_t kGuiVideoTexture = 0x14;
constexpr uint32_t kGuiManager = 0x10;
// RenderD3D.dll's objects' slots the launcher calls (thiscall). Its
// platform information's setters, and where it keeps the window.
constexpr uint32_t kPlatformMakeWindow = 0x00;
constexpr uint32_t kPlatformEndWindow = 0x04;
constexpr uint32_t kPlatformActivated = 0x0c;
constexpr uint32_t kPlatformWindow = 0x20;
// The renderer's: Direct3D made, the features taken, the device made.
constexpr uint32_t kRenderStart = 0x04;
constexpr uint32_t kRenderSetFeatures = 0x08;
// The features' setters of the display's width and height, which the
// demo's launcher's fallback to 640 by 480 tells apart (0x401a57-0x401aa4).
constexpr uint32_t kFeaturesSetWidth = 0x1c;
constexpr uint32_t kFeaturesSetHeight = 0x24;
constexpr uint32_t kFeaturesWidth = 640;
constexpr uint32_t kFeaturesHeight = 480;
constexpr uint32_t kRenderOpen = 0x10;
// Slots of the renderer's virtual base, which the engine calls through
// too (0x43051fd9-0x43052003): its table is at 0x44092ad0.
constexpr uint32_t kRenderBaseDrawLists = 0x00;
constexpr uint32_t kDrawLists = 6;
constexpr uint32_t kRenderBaseCheckDevice = 0x0c;
constexpr uint32_t kRenderBaseEndCounts = 0x10;
constexpr const char *kWindowClass = "Reluva Nightfire";
// The sound's mixing rate, a device's usual.
constexpr int kSoundRate = 44100;
constexpr uint32_t kPopupVisible = 0x90000000u; // WS_POPUP | WS_VISIBLE

std::string hex(uint32_t v) {
    char text[16];
    std::snprintf(text, sizeof text, "0x%x", v);
    return text;
}

} // namespace

bool usableCdKey(const std::string &key) {
    // The engine takes 1 to 255 bytes (0x43031721-0x43031732).
    constexpr size_t kMost = 255;
    if (key.empty() || key.size() > kMost)
        return false;
    const auto blank = [](char ch) { return uint8_t(ch) <= ' ' || ch == 0x7f; };
    return !blank(key.front()) && !blank(key.back());
}

GameHost::GameHost(Options options) : _options(std::move(options)) {
    _cpu = std::make_unique<x86::Cpu>(Layout::kMemory);
    _cpu->setInstructionLimit(_options.instructionLimit);
    // The stack at the top, so the bottom is the heap's.
    _process = std::make_unique<x86::Win32Process>(*_cpu, kProgram, false, true);
    x86::Win32Process &p = *_process;
    p.setProgram(kProgram, kFolder);
    p.setCommandLine(std::string(kProgram) + (_options.commandLine.empty() ? "" : " " + _options.commandLine));
    std::error_code ec;
    std::filesystem::create_directories(_options.saveFolder, ec);
    p.addDrive({'C', _options.install, _options.saveFolder, kFixedDisk, "", 0x12345678});
    p.useHostThreads();
    x86::addMsvcrt(p);
    if (_options.nativeVorbis)
        _vorbisFile.provide(p);
    if (_options.closesBehind)
        p.closeFilesBehind();
    _media = std::make_unique<x86::MediaLibraries>(p, x86::MediaLibraries::Machine{});
    x86::DirectX &directX = _media->directX();
    directX.provideDirect3D8();
    directX.direct3D8Caps = _options.caps;
    directX.drawThreads = _options.drawThreads;
    directX.presentLate = _options.presentLate;
    if (!_options.nativeBlocks)
        _cpu->jitOn = false;
    if (_options.measure) {
        _split = std::make_unique<x86::TimeSplit>();
        _cpu->split = _split.get();
        directX.measure();
    }
    // Audio.dll's DirectSoundCreate8: silent unless the sound is asked for.
    if (x86::DirectSound *sound = _media->directSound()) {
        sound->provideVersion8();
        if (_options.sound) {
            _mixer = std::make_unique<audio::Mixer>(kSoundRate);
            _mixer->playOutput(sound->output(), audio::SoundType::kEffects);
            // Counts underruns, the stale blocks heard as silence.
            sound->silenceStale();
        }
    }
    directX.presented = [this](const x86::DirectX::Frame &frame) {
        ++_presented;
        const x86::TimeSplit::Scope timed(_split.get(), x86::TimeSplit::kHost);
        if (_options.presented)
            _options.presented(frame);
    };
    _network = std::make_shared<OfflineNetwork>();
    _winsock = std::make_unique<x86::Winsock>(p, _network);
    p.provideXpCalls();
    seedRegistry(p, _options.display);
    // The renderer makes its device windowed, in a window of the display's
    // size, which a desktop smaller than it would cut down: one at least
    // as large, as the player's would be.
    p.screenWidth = std::max(p.screenWidth, int(_options.display.width));
    p.screenHeight = std::max(p.screenHeight, int(_options.display.height));
    p.placeMoved = [this](const std::string &, uint32_t wanted, uint32_t size) {
        return placeAbove(_process->memory(), wanted, size, _cpu->nativeBase() & ~0xffffu);
    };
    if (_options.instructionsPerMs) {
        const uint64_t perMs = _options.instructionsPerMs;
        p.milliseconds = [this, perMs] { return uint32_t(_cpu->executed() / perMs + _idleMs); };
        p.idleTick = [this] { ++_idleMs; };
        p.fixedDate = x86::Win32Process::kTestDate;
    }
    if (_options.log) {
        p.output = [this](const std::string &text) { _options.log("[program] " + text); };
        p.fileOpened = [this](const std::string &path, bool found) {
            _options.log(std::string(found ? "opened " : "not found ") + path);
        };
        _winsock->log = [this](const std::string &line) { _options.log("[winsock] " + line); };
    }
    p.countByModule();
}

GameHost::~GameHost() {
    endSound();
    // The split goes before the stand-ins, which may still use it as they go.
    _cpu->split = nullptr;
}

Error GameHost::load() {
    // engine.dll's place kept for it, so RenderD3D.dll, loaded first, is moved.
    x86::Arena &arena = _process->memory();
    const bool kept = arena.claim(Layout::kEngineBase, Layout::kEngineSize);
    for (const std::string &name : launcherModules()) {
        const auto path = fs::findFile(_options.install, name);
        if (!path)
            return Error::fail(name + " isn't in " + _options.install.string());
        std::vector<uint8_t> file;
        if (!readFile(*path, file))
            return Error::fail("can't read " + path->string());
        if (kept && name == "engine.dll")
            arena.free(Layout::kEngineBase);
        const Module *m = nullptr;
        if (Error e = _process->load(name, file, m))
            return Error::fail(name + ": " + e.message);
        if (fs::toLower(name) == "renderd3d.dll" &&
            !_textureBlocks.install(*_cpu, *m, _options.textureBlocks, _options.instructionsPerMs != 0) && _options.log)
            _options.log("RenderD3D.dll's block fits aren't the expected code: left to run");
        _launcherModules.push_back(m);
    }
    return Error::success();
}

GameHost::Stop GameHost::stopFor(const std::string &message) {
    if (message.find("isn't stood in for") != std::string::npos)
        return {"import", message};
    if (message.find("instruction limit") != std::string::npos)
        return {"limit", message};
    return {"fault", message};
}

void GameHost::stop(const std::string &code, const std::string &detail) {
    if (_stop.code.empty())
        _stop = {code, detail};
    _cpu->abort("stopped by the host: " + code + ": " + detail);
}

bool GameHost::callGuest(uint32_t function, const std::vector<uint32_t> &args, uint32_t &result) {
    if (Error e = _cpu->call(function, args, result)) {
        if (_stop.code.empty())
            _stop = stopFor(e.message);
        _cpu->abort(e.message);
        return false;
    }
    return true;
}

uint32_t GameHost::text(const std::string &s) {
    const uint32_t at = _process->memory().alloc(uint32_t(s.size()) + 1);
    _cpu->writeString(at, s, uint32_t(s.size()) + 1);
    return at;
}

uint32_t GameHost::missing(const std::string &code, const std::string &what) {
    return _cpu->addNative("nightfire host: " + what, [this, code, what](x86::Cpu &c) {
        stop(code, what + ", called from " + hex(c.read32(c.reg[x86::Cpu::ESP])));
        return 0u;
    });
}

uint32_t GameHost::launch() {
    // Each DllMain as the launcher's loads would run them, the memory bank
    // set up as soon as Platform.dll is, as every Gearbox module allocates
    // from it (inferred from what the DLLs expect of their caller:
    // docs/engines/nightfire/research/modules.md).
    const Module *render = nullptr;
    const Module *gui = nullptr;
    const Module *engine = nullptr;
    for (const Module *m : _launcherModules) {
        if (Error e = _process->attach(*m)) {
            if (_stop.code.empty())
                _stop = {"dllmain", e.message};
            _cpu->abort(e.message);
            return 0;
        }
        const std::string name = fs::toLower(m->name);
        if (name == "platform.dll" && !startMemoryBank(*m))
            return 0;
        if (name == "renderd3d.dll")
            render = m;
        else if (name == "gui.dll")
            gui = m;
        else if (name == "engine.dll")
            engine = m;
    }
    // Then in the order the demo's launcher calls them (its 0x403453-0x403633):
    // the engine's table and the GUI's, the renderer opened, the GUI
    // started with both, and the engine started.
    if (!render || !gui || !engine) {
        stop("api", "a launcher module didn't load");
        return 0;
    }
    if (!engineApi(*engine) || !openRenderer(*render) || !startMenus(*gui) || !startEngine())
        return 0;
    return runFrames() ? 1 : 0;
}

bool GameHost::startMemoryBank(const Module &platform) {
    const uint32_t init = platform.exportAddress(kMembankInitialize);
    if (!init) {
        stop("api", "Platform.dll has no MembankInitialize");
        return false;
    }
    const uint32_t gbxResult = _process->memory().alloc(8);
    const uint32_t size = std::min(_options.membankMb, Layout::kMembankMbMost) << 20;
    uint32_t result = 0;
    if (!callGuest(init, {gbxResult, size, text("")}, result))
        return false;
    if (!(_cpu->read32(gbxResult) & kSucceeded)) {
        stop("api", "MembankInitialize failed with " + hex(_cpu->read32(gbxResult)));
        return false;
    }
    return true;
}

bool GameHost::engineApi(const Module &engine) {
    const uint32_t api = engine.exportAddress("Sys_EngineAPI");
    if (!api) {
        stop("api", "engine.dll has no Sys_EngineAPI");
        return false;
    }
    _engineApi = _process->memory().alloc(kApiSize);
    uint32_t result = 0;
    if (!callGuest(api, {kApiVersion, kApiSize, _engineApi}, result))
        return false;
    if (!result) {
        stop("api", "Sys_EngineAPI refused version 1 and size " + hex(kApiSize));
        return false;
    }
    return true;
}

uint32_t GameHost::engineEntry(uint32_t offset) const {
    return _cpu->read32(_engineApi + offset);
}

bool GameHost::callMethod(uint32_t object, uint32_t slot, const std::vector<uint32_t> &args, uint32_t &result) {
    _cpu->reg[x86::Cpu::ECX] = object;
    return callGuest(_cpu->read32(_cpu->read32(object) + slot), args, result);
}

bool GameHost::openRenderer(const Module &render) {
    for (const auto &[name, at] : {std::pair{"CreateRender", &_createRender},
                                   {"CreateRenderFeatures", &_createFeatures},
                                   {"CreateRenderPlatformInfo", &_createPlatformInfo},
                                   {"CreateRenderMaterial", &_createMaterial},
                                   {"CreateRenderViewport", &_createViewport},
                                   {"CreateRenderVideoTexture", &_createVideoTexture}}) {
        *at = render.exportAddress(name);
        if (!*at) {
            stop("api", std::string("RenderD3D.dll has no ") + name);
            return false;
        }
    }
    if (!callGuest(_createRender, {}, _render) || !_render)
        return _render || (stop("api", "CreateRender failed"), false);
    if (!callGuest(_createFeatures, {_render}, _features) || !callGuest(_createPlatformInfo, {_render}, _platform))
        return false;
    if (!_features || !_platform) {
        stop("api", "RenderD3D.dll made no features or platform information");
        return false;
    }
    uint32_t result = 0;
    // The platform information's setters (0x44020ce0-0x44020d00): what makes
    // the window and takes it down, then what's told the window became active.
    if (!callMethod(_platform, kPlatformMakeWindow, {makeWindowCallback()}, result) ||
        !callMethod(_platform, kPlatformEndWindow, {missing("renderer", "the window's end")}, result) ||
        !callMethod(_platform, kPlatformActivated, {missing("renderer", "the window activated")}, result))
        return false;
    // Direct3D made, the features given, and the device made in the window
    // (0x440108a0, 0x440116d0, 0x44011160): each returns a byte, false on failure.
    if (!callMethod(_render, kRenderStart, {_platform}, result))
        return false;
    if (!(result & 0xff)) {
        stop("api", "the renderer couldn't start Direct3D 8");
        return false;
    }
    // The display's size, on the features before they're given, as the
    // demo's launcher sets it from the registry (0x40197b-0x401988). The
    // features start at 640 by 480 (the frames' size without it), which is
    // left as it is, so a run of the usual size calls nothing more.
    const Display &display = _options.display;
    if ((display.width != kFeaturesWidth || display.height != kFeaturesHeight) &&
        (!callMethod(_features, kFeaturesSetWidth, {display.width}, result) ||
         !callMethod(_features, kFeaturesSetHeight, {display.height}, result)))
        return false;
    if (!callMethod(_render, kRenderSetFeatures, {_features}, result) ||
        !callMethod(_render, kRenderOpen, {_platform}, result))
        return false;
    if (!(result & 0xff)) {
        stop("api", "the renderer couldn't open its device");
        return false;
    }
    _cpu->write32(_windowHandle, _cpu->read32(_platform + kPlatformWindow));
    // How many draw lists the renderer keeps, each drawn in its turn with a
    // viewport of its own: until it's told, it keeps none and refuses every
    // draw (0x44024160, 0x44024240). The demo's launcher gives 5 once the
    // device is open (0x401b36-0x401b4b); the retail engine sets lists 0
    // to 5 (0x430521e4-0x43052259) and the GUI draws into list 5
    // (0x45010540), so 6.
    if (!callMethod(renderBase(), kRenderBaseDrawLists, {kDrawLists}, result))
        return false;
    return true;
}

uint32_t GameHost::nothing(const std::string &what) {
    return _cpu->addNative("nightfire host: " + what, [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = 0;
        return 0u;
    });
}

uint32_t GameHost::renderBase() const {
    // Where the virtual base is, from the table of bases at +4 (0x43051fde).
    return _render + _cpu->read32(_cpu->read32(_render + 4) + 4) + 4;
}

uint32_t GameHost::renderBaseCall(const std::string &what, uint32_t slot) {
    return _cpu->addNative("nightfire host: " + what, [this, slot](x86::Cpu &c) {
        uint32_t result = 0;
        callMethod(renderBase(), slot, {}, result);
        c.reg[x86::Cpu::EAX] = result;
        return 0u;
    });
}

uint32_t GameHost::makeWindowCallback() {
    // cdecl: the platform information's +0x1c, whether full screen, and the
    // client area's size (0x44010b5c); the window's handle, 0 on failure.
    return _cpu->addNative("nightfire host: the renderer's window", [this](x86::Cpu &c) {
        const uint32_t width = c.arg(2);
        const uint32_t height = c.arg(3);
        c.reg[x86::Cpu::EAX] = makeWindow(width, height);
        return 0u;
    });
}

uint32_t GameHost::makeWindow(uint32_t width, uint32_t height) {
    x86::Win32Process &p = *_process;
    p.registerWindowClass(kWindowClass, p.provided("USER32.dll", "DefWindowProcA"));
    const uint32_t name = text(kWindowClass);
    uint32_t window = 0;
    // A popup the size of the picture, as the device is made full screen.
    if (!callGuest(p.provided("USER32.dll", "CreateWindowExA"),
                   {0, name, name, kPopupVisible, 0, 0, width, height, 0, 0, 0, 0}, window))
        return 0;
    return window;
}

bool GameHost::startMenus(const Module &gui) {
    x86::Arena &arena = _process->memory();
    const uint32_t api = gui.exportAddress("GUI_api");
    if (!api) {
        stop("api", "GUI.dll has no GUI_api");
        return false;
    }
    const uint32_t table = arena.alloc(kGuiApiSize);
    uint32_t result = 0;
    if (!callGuest(api, {kGuiVersion, kGuiApiSize, table}, result))
        return false;
    if (!result) {
        stop("api", "GUI_api refused version 1 and size " + hex(kGuiApiSize));
        return false;
    }
    _guiManager = _cpu->read32(table + kGuiManager);
    const uint32_t block = arena.alloc(kGuiBlockSize);
    _cpu->write32(block, kGuiVersion);
    _cpu->write32(block + 4, kGuiBlockSize);
    _cpu->write32(block + kGuiRender, _render);
    _cpu->write32(block + kGuiFeatures, _features);
    _cpu->write32(block + kGuiVideoTexture, _createVideoTexture);
    for (const auto &[at, entry] : kGuiEngineEntries)
        _cpu->write32(block + at, engineEntry(entry));
    if (!callGuest(_cpu->read32(table + kGuiInit), {block}, result))
        return false;
    if (!result) {
        stop("api", "GUI.dll's Init refused its host block");
        return false;
    }
    return true;
}

bool GameHost::startEngine() {
    x86::Arena &arena = _process->memory();
    // As the demo's launcher fills it (0x402950-0x402a49): its version and
    // size, then the renderer, its platform information and its features,
    // the renderer's makers of materials and viewports, and the launcher's
    // functions, which aren't given yet.
    const uint32_t block = arena.alloc(kHostBlockSize);
    _cpu->write32(block, 1);
    _cpu->write32(block + 4, kHostBlockSize);
    _cpu->write32(block + 0x0c, _render);
    _cpu->write32(block + 0x10, _platform);
    _cpu->write32(block + 0x14, _features);
    _cpu->write32(block + 0x18, _createMaterial);
    _cpu->write32(block + 0x1c, _createViewport);
    for (uint32_t at = kFirstCallback; at < kHostBlockSize; at += 4)
        _cpu->write32(block + at, missing("host", "host block +" + hex(at)));
    // Each frame's device check (TestCooperativeLevel, 0x440242a0) and the
    // end of its counts (0x440240c0), the renderer's own, as the demo's
    // launcher passes them on (0x4017f0, 0x401810).
    _cpu->write32(block + kHostCheckDevice, renderBaseCall("the device's check", kRenderBaseCheckDevice));
    _cpu->write32(block + kHostEndCounts, renderBaseCall("the counts' end", kRenderBaseEndCounts));
    // Those the demo's launcher does nothing in (0x401090-0x4010c0, 0x401050).
    for (uint32_t at : kHostNothing)
        _cpu->write32(block + at, nothing("host block +" + hex(at)));
    // A movie's play, given its path (0x4305615d): the demo's launcher has
    // the menus show it (0x401160). Skipped for now; the engine goes on
    // as if it had ended.
    _cpu->write32(block + kHostPlayMovie, nothing("a movie's play"));
    // Asked before a single-player game starts (0x4305a423, 0x4305ef0b),
    // which goes ahead on a true answer: the demo's launcher always gives
    // one (0x401000).
    _cpu->write32(block + kHostLaunchGame, _cpu->addNative("nightfire host: a game's launch", [](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = 1;
        return 0u;
    }));
    // The CD key (0x430316f7), the player's own, entered in Reluva
    // (docs/engines/nightfire/PLAN.md, Decisions): given a buffer of 256
    // bytes, where its length goes and a byte set for a dedicated server,
    // as the demo's launcher fills them (0x401010). The engine sends the
    // key's MD5 to its own server, which turns the local player away
    // without one (0x430317c3, 0x43084470), so start() refuses to go on
    // with none.
    _cpu->write32(block + kHostCdKey, _cpu->addNative("nightfire host: the CD key", [this](x86::Cpu &c) {
        const uint32_t room = c.arg(1);
        const std::string &key = _options.cdKey;
        const uint32_t length = room ? std::min(uint32_t(key.size()), room - 1) : 0;
        for (uint32_t i = 0; i < length; ++i)
            c.write8(c.arg(0) + i, uint8_t(key[i]));
        if (room)
            c.write8(c.arg(0) + length, 0);
        c.write32(c.arg(2), length);
        c.write8(c.arg(3), 0);
        c.reg[x86::Cpu::EAX] = length;
        return 0u;
    }));
    // The menus' manager, which the engine gives its menu actions to
    // (0x43058646-0x43058651): GUI.dll's, as its table gives it.
    _cpu->write32(block + kHostMenus, _guiManager);
    uint32_t result = 0;
    // The last, a second folder to search before the install, isn't used
    // when empty (0x43040f02).
    if (!callGuest(engineEntry(kStartEntry),
                   {text(_options.commandLine), _heapBase, _heapSize, block, _windowHandle, 0, 0, text("")}, result))
        return false;
    if (!callGuest(engineEntry(kSecondStageEntry), {}, result))
        return false;
    // The command line's "+" commands, each as console text, as the demo's
    // launcher does (0x402d40): the engine runs them at its next frame.
    if (_options.measure && !_options.map.empty())
        _mapCommand = snapshot();
    if (!_options.map.empty() &&
        !callGuest(engineEntry(kConsoleTextEntry), {text("map " + _options.map + "\n")}, result))
        return false;
    return true;
}

bool GameHost::runFrames() {
    if (_options.frames == 0) {
        stop("started", "the start and its second stage returned");
        return true;
    }
    const uint32_t state = _process->memory().alloc(4);
    uint32_t lastMs = _process->milliseconds();
    while (_presented < _options.frames) {
        const uint32_t now = _process->milliseconds();
        const float seconds = float(now - lastMs) / 1000.0f;
        lastMs = now;
        uint32_t bits = 0;
        std::memcpy(&bits, &seconds, 4);
        _cpu->write32(state, 1);
        uint32_t result = 0;
        // A float of the seconds since the last, whether it's a client, and
        // where it says it's quitting (the demo's 0x40385d-0x403860).
        if (!callGuest(engineEntry(kFrameEntry), {bits, 1, state}, result))
            return false;
        ++_engineFrames;
        if (_cpu->read32(state) == kQuitState || result == kQuitResult) {
            stop("exit", "the engine asked to quit");
            return false;
        }
    }
    stop("frames", std::to_string(_presented) + " frames presented");
    return true;
}

GameHost::Stop GameHost::start() {
    if (!usableCdKey(_options.cdKey))
        return {"cdkey", kNoCdKey};
    const uint32_t size = std::min(_options.heapMb, Layout::kHeapMbMost) << 20;
    if (_process->memory().claim(Layout::kHeapBase, size))
        _heapBase = Layout::kHeapBase, _heapSize = size;
    _windowHandle = _process->memory().alloc(4);
    const uint32_t launcher = _cpu->addNative("nightfire host: the launcher", [this](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = launch();
        return 0u;
    });
    uint32_t exitCode = 0;
    startSound();
    const Error e = _process->runWithoutExe({}, launcher, {}, exitCode);
    endSound();
    if (!_stop.code.empty())
        return _stop;
    if (_process->exited)
        return {"exit", "the process ended with " + hex(*_process->exited)};
    if (e)
        return stopFor(e.message);
    return {"returned", "the launcher's part returned " + hex(exitCode)};
}

std::vector<std::pair<std::string, uint32_t>> GameHost::modules() const {
    std::vector<std::pair<std::string, uint32_t>> all;
    for (const Module *m : _process->modules())
        all.emplace_back(m->name, m->base);
    return all;
}

std::vector<std::pair<std::string, uint64_t>> GameHost::instructionsByModule() const {
    return _process->instructionsByModule();
}

uint32_t GameHost::framesPresented() const {
    return _presented;
}

uint64_t GameHost::engineFrames() const {
    return _engineFrames;
}

uint64_t GameHost::instructions() const {
    return _cpu->executed();
}

size_t GameHost::datagramsLost() const {
    return _network->datagramsLost();
}

std::pair<uint32_t, uint32_t> GameHost::heap() const {
    return {_heapBase, _heapSize};
}

GateSnapshot GameHost::snapshot() const {
    GateSnapshot now;
    now.nanoseconds = uint64_t(
        std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
            .count());
    now.instructions = _cpu->executed();
    now.byModule = instructionsByModule();
    if (_split) {
        now.split = _split->spent();
        now.standIns = _split->labelled();
    }
    if (const x86::DirectX::Measures *m = direct3D()) {
        now.drawThreadNanoseconds = m->drawThreadNanoseconds;
        now.draws = m->draws;
        now.pixelShaderDraws = m->pixelShaderDraws;
        now.cubeDraws = m->cubeDraws;
        now.cubeTargetDraws = m->cubeTargetDraws;
    }
    now.mixNanoseconds = _mixNanoseconds;
    now.files = x86::Win32Process::fileWork();
    now.blockFits = _textureBlocks.counts().native;
    now.nativeCalls = _cpu->nativeCalls();
    if (x86::DirectSound *sound = _media->directSound(); sound && _mixer) {
        const x86::DirectSound::Freshness f = sound->freshness();
        now.underruns = f.underruns;
        now.staleAudible = f.staleAudible;
    }
    return now;
}

std::vector<std::string> GameHost::standInNames() const {
    std::vector<std::string> names(1);
    while (const std::string *name = _cpu->nativeNameAt(names.size() - 1))
        names.push_back(*name);
    return names;
}

x86::DirectX::DrawThreads GameHost::drawThreads() const {
    return _media->directX().drawThreads;
}

const x86::DirectX::Measures *GameHost::direct3D() const {
    return _media->directX().measures();
}

void GameHost::startSound() {
    if (_mixer && !_soundDevice.joinable())
        _soundDevice = std::thread([this] { takeSound(); });
}

void GameHost::endSound() {
    _soundEnds = true;
    if (_soundDevice.joinable())
        _soundDevice.join();
}

void GameHost::takeSound() {
    // A device's buffer's worth at a time, when it's due.
    constexpr auto kPeriod = std::chrono::milliseconds(10);
    constexpr int kFrames = kSoundRate / 100;
    std::vector<int16_t> buffer(size_t(kFrames) * 2);
    auto due = std::chrono::steady_clock::now();
    while (!_soundEnds) {
        due += kPeriod;
        std::this_thread::sleep_until(due);
        const auto from = std::chrono::steady_clock::now();
        _mixer->mix(buffer.data(), kFrames);
        _mixNanoseconds += uint64_t(
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() - from).count());
    }
}

} // namespace reluva::nightfire
