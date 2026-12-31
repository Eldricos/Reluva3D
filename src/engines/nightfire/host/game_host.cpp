// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nightfire/host/game_host.h"

#include "common/fs.h"
#include "common/stream.h"
#include "emulation/x86/cpu.h"
#include "emulation/x86/media_libraries.h"
#include "emulation/x86/msvcrt.h"
#include "emulation/x86/win32.h"
#include "emulation/x86/winsock.h"
#include "engines/nightfire/host/offline_network.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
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
// The host block the start copies (0x43094c24): 24 dwords. The first two
// aren't read; +0x08 is a byte, set for a dedicated server; +0x0c to +0x14
// are renderer objects; the rest are the launcher's functions.
constexpr uint32_t kHostBlockSize = 0x60;
constexpr uint32_t kFirstRenderer = 0x0c;
constexpr uint32_t kFirstCallback = 0x18;
// Enough of a table for the renderer's calls the engine makes (the
// furthest found is under 0x200 bytes in).
constexpr int kObjectSlots = 128;

std::string hex(uint32_t v) {
    char text[16];
    std::snprintf(text, sizeof text, "0x%x", v);
    return text;
}

} // namespace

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
    _media = std::make_unique<x86::MediaLibraries>(p, x86::MediaLibraries::Machine{});
    _network = std::make_shared<OfflineNetwork>();
    _winsock = std::make_unique<x86::Winsock>(p, _network);
    p.provideXpCalls();
    seedRegistry(p, _options.display);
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

GameHost::~GameHost() = default;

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

uint32_t GameHost::missingObject(const std::string &code, const std::string &what, int slots) {
    x86::Arena &arena = _process->memory();
    const uint32_t table = arena.alloc(uint32_t(slots) * 4);
    for (int i = 0; i < slots; ++i)
        _cpu->write32(table + uint32_t(i) * 4, missing(code, what + " slot " + hex(uint32_t(i) * 4)));
    const uint32_t object = arena.alloc(16);
    _cpu->write32(object, table);
    return object;
}

uint32_t GameHost::launch() {
    // Each DllMain as the launcher's loads would run them, and what it does
    // after each load (inferred from what the DLLs expect of their caller:
    // docs/engines/nightfire/research/modules.md).
    for (const Module *m : _launcherModules) {
        if (Error e = _process->attach(*m)) {
            if (_stop.code.empty())
                _stop = {"dllmain", e.message};
            _cpu->abort(e.message);
            return 0;
        }
        const std::string name = fs::toLower(m->name);
        if ((name == "platform.dll" && !startMemoryBank(*m)) || (name == "gui.dll" && !startMenus(*m)))
            return 0;
        if (name == "engine.dll")
            return startEngine(*m) ? 1 : 0;
    }
    return 0;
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
    const uint32_t block = arena.alloc(kGuiBlockSize);
    _cpu->write32(block, kGuiVersion);
    _cpu->write32(block + 4, kGuiBlockSize);
    for (uint32_t at = 8; at < kGuiBlockSize; at += 4)
        _cpu->write32(block + at, missing("menu", "menus' host block +" + hex(at)));
    if (!callGuest(_cpu->read32(table + kGuiInit), {block}, result))
        return false;
    if (!result) {
        stop("api", "GUI.dll's Init refused its host block");
        return false;
    }
    return true;
}

bool GameHost::startEngine(const Module &engine) {
    x86::Arena &arena = _process->memory();
    const uint32_t api = engine.exportAddress("Sys_EngineAPI");
    if (!api) {
        stop("api", "engine.dll has no Sys_EngineAPI");
        return false;
    }
    const uint32_t table = arena.alloc(kApiSize);
    uint32_t result = 0;
    if (!callGuest(api, {kApiVersion, kApiSize, table}, result))
        return false;
    if (!result) {
        stop("api", "Sys_EngineAPI refused version 1 and size " + hex(kApiSize));
        return false;
    }
    const uint32_t block = arena.alloc(kHostBlockSize);
    for (uint32_t at = kFirstRenderer; at < kFirstCallback; at += 4)
        _cpu->write32(block + at, missingObject("renderer", "renderer object +" + hex(at), kObjectSlots));
    for (uint32_t at = kFirstCallback; at < kHostBlockSize; at += 4)
        _cpu->write32(block + at, missing("host", "host block +" + hex(at)));
    const uint32_t window = arena.alloc(4); // the window's handle: none yet
    // The last, a second folder to search before the install, isn't used
    // when empty (0x43040f02).
    if (!callGuest(_cpu->read32(table + kStartEntry),
                   {text(_options.commandLine), _heapBase, _heapSize, block, window, 0, 0, text("")}, result))
        return false;
    if (!callGuest(_cpu->read32(table + kSecondStageEntry), {}, result))
        return false;
    stop("started", "the start and its second stage returned");
    return true;
}

GameHost::Stop GameHost::start() {
    const uint32_t size = std::min(_options.heapMb, Layout::kHeapMbMost) << 20;
    if (_process->memory().claim(Layout::kHeapBase, size))
        _heapBase = Layout::kHeapBase, _heapSize = size;
    const uint32_t launcher = _cpu->addNative("nightfire host: the launcher", [this](x86::Cpu &c) {
        c.reg[x86::Cpu::EAX] = launch();
        return 0u;
    });
    uint32_t exitCode = 0;
    const Error e = _process->runWithoutExe({}, launcher, {}, exitCode);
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

uint64_t GameHost::instructions() const {
    return _cpu->executed();
}

size_t GameHost::datagramsLost() const {
    return _network->datagramsLost();
}

std::pair<uint32_t, uint32_t> GameHost::heap() const {
    return {_heapBase, _heapSize};
}

} // namespace reluva::nightfire
