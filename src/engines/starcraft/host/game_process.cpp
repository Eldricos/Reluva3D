// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/starcraft/host/game_process.h"

#include "common/fs.h"
#include "common/stream.h"
#include "emulation/x86/msvcrt.h"

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>

namespace reluva::starcraft {

namespace {

constexpr const char *kProgram = "StarCraft.exe";
// What the program imports, each before the ones that need it.
constexpr const char *kLibraries[] = {"storm.dll", "Smackw32.dll"};
constexpr const char *kKey = "Software\\Blizzard Entertainment\\Starcraft";

// Where a release keeps what it's doing, each with an instruction that writes there, to know the release by.
struct State {
    uint32_t mission; // not 0 in a mission
    uint32_t missionSet;
    uint32_t menus; // how many of a mission's windows are open
    uint32_t menusRaised;
    // Two boxes that `menus` doesn't count, each not 0 while it's open.
    uint32_t outcome; // a victory or a defeat
    uint32_t outcomeSet;
    uint32_t waiting; // for a player in a network game
    uint32_t waitingSet;
    uint32_t typing; // to whom the message being typed goes; 0 for none
    uint32_t typingSet;
};
constexpr State kStates[] = {
    {0x650cdc, 0x4742e2, 0x65017c, 0x4b84b0, 0x6b0c44, 0x4c1f38, 0x65278c, 0x478819, 0x69f7f0, 0x4b6c85}, // 1.05
    {0x64fbdc, 0x4738e2, 0x64f084, 0x4b76b0, 0x6aeab4, 0x4c12c8, 0x6505fc, 0x477b79, 0x69d660, 0x4b5e6c}, // 1.04
    {0x633ebc, 0x46cb82, 0x633364, 0x4abe6d, 0x690eec, 0x4b3a38, 0x6348c0, 0x470c5d, 0x67fed8, 0x4aa66c}, // 1.00
};

// Where a release with Brood War asks for a campaign's CD.
struct DiscQuestion {
    uint32_t ask;
    uint32_t calls[3];
};
constexpr DiscQuestion kDiscQuestions[] = {
    {0x45eb30, {0x45a85d, 0x45a97a, 0x45aaa3}}, // 1.05
    {0x45e4d0, {0x45a23d, 0x45a35a, 0x45a483}}, // 1.04
};

} // namespace

GameProcess::GameProcess(const std::filesystem::path &install, const std::vector<std::filesystem::path> &cds,
                         const std::filesystem::path &saveFolder, audio::Mixer *mixer, const Network &network)
    : _install(install), _cds(cds.size()), _registryFile(saveFolder / "registry.txt"), _cpu(256u << 20),
      _process(_cpu, kProgram, true, true), _directX(_process), _directInput(_process), _directSound(_process),
      _joysticks(_process), _waveOut(_process, mixer), _winsock(_process, network.sockets) {
    // Otherwise battle.snp would call on the addresses Battle.net had in 1998.
    _winsock.ipxOnly = true;
    _winsock.address = network.address;
    _winsock.broadcastTo = network.broadcastTo;
    _winsock.log = network.log;
    std::error_code ec;
    std::filesystem::create_directories(saveFolder, ec);
    x86::Win32Process &p = _process;
    p.setProgram(kProgram, "C:\\");
    p.setCommandLine(kProgram);
    p.addDrive({'C', install, saveFolder, 3, "DISK", 0x12345678});
    // Storm takes only a disc without Joliet's names for the game's (0x150128a5).
    for (size_t i = 0; i < cds.size(); ++i)
        p.addDrive({char('D' + i), cds[i], {}, 5, "STARCRAFT", 0xced0, false});
    loadRegistry();
    // The installer's; the program looks in both.
    for (const std::string root : {"HKEY_LOCAL_MACHINE\\", "HKEY_CURRENT_USER\\"}) {
        p.setRegistryString(root + kKey, "StarCD", "D:\\");
        p.setRegistryString(root + kKey, "InstallPath", "C:\\");
        p.setRegistryString(root + kKey, "Program", std::string("C:\\") + kProgram);
    }
    p.registryWritten = [this](const std::string &key, const std::string &name) {
        const std::pair<std::string, std::string> value(key, name);
        if (std::find(_registryNames.begin(), _registryNames.end(), value) == _registryNames.end())
            _registryNames.push_back(value);
        saveRegistry();
    };
    p.useHostThreads();
    p.useEraGdi();
    x86::addMsvcrt(p);
    x86::addCrtdll(p);
    _directX.modes.insert(_directX.modes.begin(), {{640, 480, 8}, {800, 600, 8}});
}

GameProcess::~GameProcess() = default;

Error GameProcess::loadModule(const std::string &name, const x86::Win32Process::Module *&module) {
    const auto path = fs::findFile(_install, name);
    if (!path)
        return Error::fail(name + " isn't in " + _install.string());
    std::vector<uint8_t> file;
    if (!readFile(*path, file))
        return Error::fail("can't read " + path->string());
    if (Error err = _process.load(name, file, module))
        return Error::fail(name + ": " + err.message);
    return Error::success();
}

Error GameProcess::load() {
    std::vector<const x86::Win32Process::Module *> libraries;
    for (const char *name : kLibraries) {
        const x86::Win32Process::Module *library = nullptr;
        if (Error err = loadModule(name, library))
            return err;
        libraries.push_back(library);
    }
    const x86::Win32Process::Module *exe = nullptr;
    if (Error err = loadModule(kProgram, exe))
        return err;
    // Storm reads its archives only when told it was loaded with the program (0x150252f0).
    for (const x86::Win32Process::Module *library : libraries)
        if (Error err = _process.attach(*library, x86::Win32Process::LoadedBy::kImports))
            return err;
    _exe = exe;
    if (_cds > 1)
        skipDiscSwaps();
    return Error::success();
}

// A campaign whose CD isn't the one open asks for it, and only then looks in
// every drive (1.05's 0x45a85d and the two after). With both CDs in drives the
// answer is known; it still asks if that finds nothing.
void GameProcess::skipDiscSwaps() {
    constexpr uint8_t kYes[] = {0xb0, 0x01, 0x90, 0x90, 0x90}; // mov al, 1
    for (const DiscQuestion &question : kDiscQuestions) {
        const bool here = std::ranges::all_of(question.calls, [&](uint32_t call) {
            return _cpu.read8(call) == 0xe8 && call + 5 + _cpu.read32(call + 1) == question.ask;
        });
        if (!here)
            continue;
        for (const uint32_t call : question.calls)
            for (uint32_t i = 0; i < std::size(kYes); ++i)
                _cpu.write8(call + i, kYes[i]);
        return;
    }
}

Error GameProcess::run(uint32_t &exitCode) {
    if (!_exe)
        return Error::fail(std::string(kProgram) + " isn't loaded");
    return _process.run(*_exe, exitCode);
}

bool GameProcess::takesCommands() const {
    // Each instruction is two bytes, then the address it writes to.
    const auto writes = [&](uint32_t instruction, uint32_t to) { return _cpu.read32(instruction + 2) == to; };
    for (const State &state : kStates)
        if (writes(state.missionSet, state.mission) && writes(state.menusRaised, state.menus) &&
            writes(state.outcomeSet, state.outcome) && writes(state.waitingSet, state.waiting) &&
            writes(state.typingSet, state.typing))
            return _cpu.read8(state.mission) != 0 && _cpu.read8(state.menus) == 0 && _cpu.read8(state.outcome) == 0 &&
                   _cpu.read8(state.waiting) == 0 && _cpu.read8(state.typing) == 0;
    return false;
}

// A value a line: its key, name, type and bytes in hex, separated by tabs.
void GameProcess::loadRegistry() {
    std::ifstream file(_registryFile);
    std::string line;
    while (std::getline(file, line)) {
        std::vector<std::string> fields(1);
        for (const char c : line) {
            if (c == '\t')
                fields.emplace_back();
            else
                fields.back() += c;
        }
        if (fields.size() != 4)
            continue;
        std::vector<uint8_t> data;
        for (size_t i = 0; i + 1 < fields[3].size(); i += 2)
            data.push_back(uint8_t(std::strtoul(fields[3].substr(i, 2).c_str(), nullptr, 16)));
        _registryNames.emplace_back(fields[0], fields[1]);
        _process.setRegistryValue(fields[0], fields[1], uint32_t(std::strtoul(fields[2].c_str(), nullptr, 10)),
                                  std::move(data));
    }
}

void GameProcess::saveRegistry() const {
    std::ofstream file(_registryFile);
    for (const auto &[key, name] : _registryNames) {
        uint32_t type = 0;
        const auto value = _process.registryValue(key, name, &type);
        if (!value)
            continue;
        file << key << '\t' << name << '\t' << type << '\t';
        for (const uint8_t byte : *value)
            file << "0123456789abcdef"[byte >> 4] << "0123456789abcdef"[byte & 15];
        file << '\n';
    }
}

} // namespace reluva::starcraft
