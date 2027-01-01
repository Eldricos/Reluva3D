// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ikusa/galaxyangel/host/screens.h"

namespace reluva::ikusa::galaxyangel {

namespace {

// Where the program (GA.exe) keeps its state
// (docs/engines/ikusa/games/galaxyangel/systems/running.md).
constexpr uint32_t kProgram = 0x4eac40; // a pointer to the whole program's object
constexpr uint32_t kProgress = 0x308;   // in it: a pointer to what's saved, past 0x90 of settings
constexpr uint32_t kTopScreen = 0x318;  // and to the last of its list of screens
constexpr uint32_t kScreenKind = 0x08;  // in a place of that list
constexpr uint32_t kScreenObject = 0x18;
constexpr uint32_t kScene = 0x90 + 8; // in what's saved

// A row of buttons (its methods from 0x401cd0).
constexpr uint32_t kRowState = 0x34;
constexpr uint32_t kRowWaits = 3; // for the mouse
constexpr uint32_t kRowCount = 0x3c;
constexpr uint32_t kRowFlags = 0x40;
constexpr uint32_t kRowPictures = 0x44;
constexpr uint32_t kHidden = 4;       // of a button's flags
constexpr uint32_t kPictureAt = 0x20; // left, top, right and bottom, in Iks2DGrp.dll's object

} // namespace

uint32_t readOr0(const x86::Cpu &cpu, uint32_t address) {
    return cpu.valid(address, 4) ? cpu.read32(address) : 0;
}

ShownScreen shownScreen(const x86::Cpu &cpu) {
    const uint32_t program = readOr0(cpu, kProgram);
    const uint32_t top = readOr0(cpu, program + kTopScreen);
    return {readOr0(cpu, top + kScreenKind), readOr0(cpu, top + kScreenObject),
            readOr0(cpu, readOr0(cpu, program + kProgress) + kScene)};
}

std::vector<ShownButton> shownButtons(const x86::Cpu &cpu, uint32_t row) {
    std::vector<ShownButton> out;
    if (!row || readOr0(cpu, row + kRowState) != kRowWaits)
        return out;
    const uint32_t count = readOr0(cpu, row + kRowCount);
    for (uint32_t i = 0; i < count && i < 64; ++i) {
        const uint32_t picture = readOr0(cpu, readOr0(cpu, row + kRowPictures) + 4 * i);
        if (!picture || readOr0(cpu, readOr0(cpu, row + kRowFlags) + 4 * i) & kHidden)
            continue;
        const auto side = [&](uint32_t n) { return int(readOr0(cpu, picture + kPictureAt + 4 * n)); };
        if (side(2) > side(0) && side(3) > side(1))
            out.push_back({i, (side(0) + side(2)) / 2, (side(1) + side(3)) / 2});
    }
    return out;
}

} // namespace reluva::ikusa::galaxyangel
