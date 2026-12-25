// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/netimmerse/alphateam/mission_progress.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace reluva::netimmerse::alphateam {

namespace {

// PE0300.DLL's header: when it was linked, and its size in memory.
constexpr uint32_t kLinked = 0x39a1ff91;
constexpr uint32_t kImageSize = 0xb5000;
constexpr uint32_t kAllocation = 0x10000; // it's mapped at a multiple of this
constexpr uint32_t kLookEvery = 50;       // frames, while it isn't there

// Its variables, from where it's mapped.
constexpr uint32_t kSpaceName = 0x9ee5c;  // (0x10020936)
constexpr uint32_t kSpace = 0x9ef30;      // (0x10044b14)
constexpr uint32_t kRunning = 0x9f03a;    // a byte (0x10044feb)
constexpr uint32_t kHintsLeft = 0x9f03c;  // (0x100588bd, 0x1004633a)
constexpr uint32_t kBehaviours = 0x9f674; // its behaviours' data (0x10045640)
// In the behaviours' data: a map with one entry, the interface's own.
constexpr uint32_t kInterfaces = 0x43c;
constexpr uint32_t kMapHead = 4;
constexpr uint32_t kMapSize = 0xc;
constexpr uint32_t kNodeValue = 0x10;
// In that entry.
constexpr uint32_t kReplay = 0x88;       // a byte (0x10045574)
constexpr uint32_t kHinting = 0x8b;      // a byte (0x1004662c)
constexpr uint32_t kMenuAsked = 0x6b0;   // the name of what it was asked for (0x1004a302)
constexpr uint32_t kMenusClosed = 0x6b9; // a byte (0x1004c721)
constexpr uint32_t kMenu = 0x6c0;        // its name (0x1004c72e)
constexpr uint32_t kEntrySize = 0x740;

constexpr int64_t kLastMission = 4070;
constexpr int64_t kLastTraining = 40;

// A mission's number, or nothing for the other spaces: the menus', the demos', the credits.
std::optional<int64_t> missionOf(const std::string &space) {
    if (space.size() != 5 || space[0] != 'M' ||
        !std::all_of(space.begin() + 1, space.end(), [](unsigned char c) { return std::isdigit(c); }))
        return std::nullopt;
    return std::strtoll(space.c_str() + 1, nullptr, 10);
}

} // namespace

const std::vector<std::string> &MissionProgress::facts() {
    static const std::vector<std::string> kFacts = {"mission", "tries", "hints", "solved", "streak", "failed"};
    return kFacts;
}

bool MissionProgress::find() {
    const auto isInterface = [this](uint32_t at) {
        if (!_cpu.valid(at, 0x40) || _cpu.read16(at) != 0x5a4d) // "MZ"
            return false;
        const uint32_t header = at + _cpu.read32(at + 0x3c);
        return _cpu.valid(header, 0x54) && _cpu.read32(header) == 0x4550 && _cpu.read32(header + 8) == kLinked &&
               _cpu.read32(header + 0x50) == kImageSize && _cpu.valid(at, kImageSize);
    };
    if (_interface && isInterface(_interface))
        return true;
    _interface = 0;
    if (_looks++ % kLookEvery != 0)
        return false;
    for (uint32_t at = kAllocation; _cpu.valid(at, kAllocation); at += kAllocation)
        if (isInterface(at)) {
            _interface = at;
            return true;
        }
    return false;
}

std::string MissionProgress::text(uint32_t address) const {
    constexpr size_t kLongest = 32;
    std::string text;
    for (; address && _cpu.valid(address, 1) && text.size() < kLongest; ++address) {
        const char c = char(_cpu.read8(address));
        if (!c)
            break;
        text += c;
    }
    return text;
}

std::optional<MissionProgress::State> MissionProgress::read() const {
    const uint32_t behaviours = _cpu.read32(_interface + kBehaviours);
    if (!behaviours || !_cpu.valid(behaviours + kInterfaces, kMapSize + 4))
        return std::nullopt;
    const uint32_t map = behaviours + kInterfaces;
    const uint32_t head = _cpu.read32(map + kMapHead);
    if (_cpu.read32(map + kMapSize) != 1 || !_cpu.valid(head, 4))
        return std::nullopt;
    const uint32_t first = _cpu.read32(head);
    if (!_cpu.valid(first, kNodeValue + 4))
        return std::nullopt;
    const uint32_t entry = _cpu.read32(first + kNodeValue);
    if (!entry || !_cpu.valid(entry, kEntrySize))
        return std::nullopt;
    State state;
    state.space = text(_cpu.read32(_interface + kSpaceName));
    state.object = _cpu.read32(_interface + kSpace);
    state.menu = text(_cpu.read32(entry + kMenu));
    state.menuUp = !_cpu.read8(entry + kMenusClosed);
    state.leaving = text(_cpu.read32(entry + kMenuAsked)) == "ExitViaPortal";
    state.running = _cpu.read8(_interface + kRunning) != 0;
    state.replay = _cpu.read8(entry + kReplay) != 0;
    state.hinting = _cpu.read8(entry + kHinting) != 0;
    state.hintsLeft = int32_t(_cpu.read32(_interface + kHintsLeft));
    return state;
}

bool MissionProgress::finished(const State &now) const {
    const auto mission = missionOf(_before.space);
    if (!mission || now.space == _before.space || !_before.running)
        return false;
    if (*mission == kLastMission)
        return now.space == "CREDITS";
    // The first training's tour goes on by itself. Skipped, or left, it goes by a menu.
    return *mission <= kLastTraining && !(_menuSeen && (_before.leaving || now.leaving));
}

void MissionProgress::solve(int64_t mission) {
    if (_solved == mission)
        return; // the menu again, after an instant replay
    _solved = mission;
    if (const Effort &effort = _efforts[mission]; mission > kLastTraining && effort.tries == 1 && effort.hints == 0)
        _streak.insert(mission);
}

void MissionProgress::update() {
    const auto read = find() ? this->read() : std::nullopt;
    if (!read)
        return;
    const State &now = *read;
    const auto mission = missionOf(now.space);
    if (const bool loaded = now.space != _before.space || now.object != _before.object; loaded || _begins) {
        // Another mission can follow at once: it begins a frame later, for the one solved to be judged.
        const bool done = loaded && finished(now);
        if (done) {
            solve(*missionOf(_before.space));
        } else if (mission) {
            // Started over, or left and come back to, a mission still has what was tried before.
            if (_solved)
                _efforts.erase(_solved);
            _solved = 0;
            _mission = *mission;
        }
        _begins = done;
        _menuSeen = false;
    }
    _menuSeen = _menuSeen || now.menuUp;
    if (mission) {
        Effort &effort = _efforts[*mission];
        if (now.running && !_before.running && !now.replay)
            ++effort.tries;
        if (_before.hinting && now.hintsLeft == _before.hintsLeft - 1)
            ++effort.hints;
        if (*mission > kLastTraining && (effort.tries > 1 || effort.hints > 0))
            _streak.clear();
        if (now.menu == "RewardMenu" && now.menuUp && !_before.menuUp)
            solve(*mission);
    }
    _before = now;
}

std::optional<int64_t> MissionProgress::fact(const std::string &name) const {
    if (!_interface)
        return std::nullopt;
    const auto effort = _efforts.find(_mission);
    if (name == "mission")
        return _mission;
    if (name == "tries")
        return effort == _efforts.end() ? 0 : effort->second.tries;
    if (name == "hints")
        return effort == _efforts.end() ? 0 : effort->second.hints;
    if (name == "solved")
        return _solved;
    if (name == "streak")
        return int64_t(_streak.size());
    if (name == "failed")
        return _before.menu == "AbortMenu" && _before.menuUp;
    return std::nullopt;
}

} // namespace reluva::netimmerse::alphateam
