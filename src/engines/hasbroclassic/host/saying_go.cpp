// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/host/saying_go.h"

#include <cstddef>

namespace reluva::hasbroclassic {

namespace {

constexpr uint8_t kPressed[] = {0xe8, 0xf0, 0x51, 0x00, 0x00}; // call kSayGo
constexpr uint8_t kLook[] = {
    0x51,                         // push ecx
    0x8b, 0x4d, 0xf8,             // mov ecx, [ebp-8]
    0xe8, 0x6b, 0xfc, 0xff, 0xff, // call kIsElsewhere, which takes its argument off the stack
};
constexpr uint8_t kTurnOf[] = {0xb9, 0xd8, 0x1a, 0x6f, 0x00}; // mov ecx, kSeats
constexpr uint8_t kGoUnlessElsewhere[] = {
    0x51,                         // push ecx
    0x66, 0x8b, 0x41, 0x06,       // mov ax, [ecx+6]: whose turn it is
    0x50,                         // push eax
    0xb9, 0xd8, 0x1a, 0x6f, 0x00, // mov ecx, kSeats
    0xe8, 0x82, 0xb5, 0xfb, 0xff, // call kIsElsewhere
    0x59,                         // pop ecx
    0x84, 0xc0,                   // test al, al
    0x75, 0x05,                   // jnz to the ret
    0xe9, 0x7f, 0x17, 0xf9, 0xff, // jmp kSayGo
    0xc3,                         // ret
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

bool mendSayingGo(x86::Cpu &cpu) {
    static constexpr uint8_t kRoom[sizeof kGoUnlessElsewhere] = {};
    if (!isAt(cpu, kGoPressed, kPressed) || !isAt(cpu, kAnyElsewhere, kLook) || !isAt(cpu, kCardPressed, kTurnOf) ||
        !isAt(cpu, kGoRoom, kRoom))
        return false;
    for (uint32_t i = 0; i < sizeof kGoUnlessElsewhere; ++i)
        cpu.write8(kGoRoom + i, kGoUnlessElsewhere[i]);
    constexpr uint32_t kCallSize = 5;
    cpu.write32(kGoPressed + 1, kGoRoom - (kGoPressed + kCallSize));
    return true;
}

} // namespace reluva::hasbroclassic
