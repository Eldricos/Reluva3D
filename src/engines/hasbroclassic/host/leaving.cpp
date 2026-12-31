// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/host/leaving.h"

namespace reluva::hasbroclassic {

bool mendLeaving(x86::Cpu &cpu) {
    static constexpr uint8_t kExpected[] = {
        0x0f, 0xbf, 0x45, 0xfc,                         // movsx eax, word [ebp-4]
        0x83, 0x3c, 0x85, 0x40, 0xb9, 0x5b, 0x00, 0x00, // cmp dword [eax*4+0x5bb940], 0
        0x75, 0x02,                                     // jne past the next
        0xeb, 0x9b,                                     // jmp to the next one on the screen
        0x0f, 0xbf, 0x4d, 0xec,                         // movsx ecx, word [ebp-0x14]
        0x6b, 0xc9, 0x16,                               // imul ecx, 0x16
        0x66, 0x8b, 0x91, 0xe0, 0xc7, 0x62, 0x00,       // mov dx, [ecx+0x62c7e0]
        0x66, 0x89, 0x55, 0xfc,                         // mov [ebp-4], dx
    };
    constexpr uint32_t kCheck = 16; // bytes of the check, before the reading
    constexpr uint32_t kReading = sizeof kExpected - kCheck;
    if (!cpu.valid(kPictureCheck, sizeof kExpected))
        return false;
    for (uint32_t i = 0; i < sizeof kExpected; ++i)
        if (cpu.read8(kPictureCheck + i) != kExpected[i])
            return false;
    for (uint32_t i = 0; i < kReading; ++i)
        cpu.write8(kPictureCheck + i, kExpected[kCheck + i]);
    for (uint32_t i = 0; i < kCheck; ++i)
        cpu.write8(kPictureCheck + kReading + i, kExpected[i]);
    // The jump goes to the same place, from further on.
    cpu.write8(kPictureCheck + sizeof kExpected - 1, uint8_t(kExpected[kCheck - 1] - kReading));
    return true;
}

} // namespace reluva::hasbroclassic
