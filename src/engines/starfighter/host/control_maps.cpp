// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// LECGame.dll's CControllerMapper loads the maps, and puts one in force by
// CControllerMap::Apply (0x10081909, the map in ecx), which three of its
// functions call: PushMap (0x10082ef6, the mapper in esi), PopMap and
// ApplyMap. Each call goes by a few instructions of ours instead, which
// keep those registers. The mapper has its maps by name at +8, in a
// std::map of STLport's: docs/engines/starfighter/systems/controls.md.

#include "engines/starfighter/host/control_maps.h"

#include "common/fs.h"
#include "emulation/x86/win32.h"

#include <vector>

namespace reluva::starfighter {

namespace {

constexpr uint32_t kApply = 0x81909; // from the library's start, as the calls
constexpr uint32_t kPushMapCall = 0x82fe5;
constexpr uint32_t kCalls[] = {kPushMapCall, 0x8306f, 0x82dea};

// A node of the tree: its colour, parent, left, right, then the name (its
// start and end) and the map.
constexpr uint32_t kMaps = 8;
constexpr uint32_t kParent = 4;
constexpr uint32_t kLeft = 8;
constexpr uint32_t kRight = 12;
constexpr uint32_t kName = 16;
constexpr uint32_t kMap = 28;
constexpr size_t kMostMaps = 256; // the game has 11

} // namespace

bool ControlMaps::watch(x86::Win32Process &process, uint32_t base) {
    x86::Cpu &cpu = process.cpu();
    for (const uint32_t call : kCalls)
        if (cpu.read8(base + call) != 0xe8 || base + call + 5 + cpu.read32(base + call + 1) != base + kApply)
            return false;
    const uint32_t noted = process.memory().alloc(8);
    if (!noted)
        return false;
    for (const uint32_t call : kCalls) {
        std::vector<uint8_t> code = {0x89, 0x0d}; // mov [noted], ecx
        const auto word = [&code](uint32_t v) {
            for (int shift = 0; shift < 32; shift += 8)
                code.push_back(uint8_t(v >> shift));
        };
        word(noted);
        if (call == kPushMapCall) {
            code.insert(code.end(), {0x89, 0x35}); // mov [noted + 4], esi
            word(noted + 4);
        }
        const uint32_t at = process.memory().alloc(uint32_t(code.size()) + 5);
        if (!at)
            return false;
        code.push_back(0xe9); // jmp Apply
        word(base + kApply - (at + uint32_t(code.size()) + 4));
        for (size_t i = 0; i < code.size(); ++i)
            cpu.write8(at + uint32_t(i), code[i]);
        cpu.write32(base + call + 1, at - (base + call + 5));
    }
    _process = &process;
    _noted = noted;
    return true;
}

std::string ControlMaps::current() const {
    if (!_process)
        return {};
    const x86::Cpu &cpu = _process->cpu();
    const uint32_t map = cpu.read32(_noted);
    const uint32_t mapper = cpu.read32(_noted + 4);
    if (!map || !mapper)
        return {};
    std::vector<uint32_t> nodes = {cpu.read32(cpu.read32(mapper + kMaps) + kParent)};
    for (size_t i = 0; i < nodes.size() && i < kMostMaps; ++i) {
        const uint32_t node = nodes[i];
        if (!node)
            continue;
        if (cpu.read32(node + kMap) != map) {
            nodes.push_back(cpu.read32(node + kLeft));
            nodes.push_back(cpu.read32(node + kRight));
            continue;
        }
        std::string name;
        for (uint32_t at = cpu.read32(node + kName); at < cpu.read32(node + kName + 4) && name.size() < 64; ++at)
            name += char(cpu.read8(at));
        return fs::toLower(name.substr(0, name.find('.')));
    }
    return {};
}

bool ControlMaps::flight() const {
    const std::string map = current();
    if (map.empty())
        return false;
    for (const char *menu : {"menu", "confirm", "unlock", "trigger", "noinput"})
        if (map == menu)
            return false;
    return true;
}

} // namespace reluva::starfighter
