// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/host/carrying.h"

#include <cstddef>

namespace reluva::hasbroclassic {

namespace {

constexpr uint8_t kSearch[] = {0x66, 0xc7, 0x45, 0xb4, 0x01, 0x00}; // mov word [ebp-0x4c], 1: the first board
constexpr uint8_t kFound[] = {
    0x0f, 0xbf, 0x45, 0xd0, // movsx eax, word [ebp-0x30]
    0x83, 0xf8, 0x65,       // cmp eax, 0x65
};
constexpr uint8_t kNoBoard[] = {
    0x66, 0xc7, 0x45, 0xd0, 0x00, 0x00, // mov word [ebp-0x30], 0
    0x66, 0xc7, 0x45, 0xb4, 0x01, 0x00, // mov word [ebp-0x4c], 1
    0xc3,                               // ret
};

template<size_t N>
bool isAt(const x86::Cpu &cpu, uint32_t at, const uint8_t (&bytes)[N]) {
    if (!cpu.valid(at, N))
        return false;
    for (uint32_t i = 0; i < N; ++i)
        if (cpu.read8(at + i) != bytes[i])
            return false;
    return true;
}

} // namespace

bool mendCarrying(x86::Cpu &cpu) {
    static constexpr uint8_t kRoom[sizeof kNoBoard] = {};
    if (!isAt(cpu, kBoardSearch, kSearch) || !isAt(cpu, kBoardFound, kFound) || !isAt(cpu, kAfterCode, kRoom))
        return false;
    for (uint32_t i = 0; i < sizeof kNoBoard; ++i)
        cpu.write8(kAfterCode + i, kNoBoard[i]);
    constexpr uint32_t kCallSize = 5;
    cpu.write8(kBoardSearch, 0xe8); // call
    cpu.write32(kBoardSearch + 1, kAfterCode - (kBoardSearch + kCallSize));
    cpu.write8(kBoardSearch + kCallSize, 0x90); // nop
    return true;
}

} // namespace reluva::hasbroclassic
