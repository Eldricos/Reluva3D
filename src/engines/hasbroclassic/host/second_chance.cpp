// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/host/second_chance.h"

#include "engines/hasbroclassic/host/program_code.h"

namespace reluva::hasbroclassic {

namespace {

constexpr uint8_t kTable[] = {0x8b, 0x8d, 0x68, 0xe8, 0xff, 0xff};         // mov ecx, [ebp-0x1798]
constexpr uint8_t kTurnOf[] = {0x0f, 0xbf, 0xb1, 0xa2, 0x28, 0x00, 0x00};  // movsx esi, word [ecx+0x28a2]
constexpr uint8_t kTakeOut[] = {0x8b, 0x95, 0x68, 0xe8, 0xff, 0xff,        // mov edx, [ebp-0x1798]
                                0x66, 0x8b, 0x82, 0xc0, 0x27, 0x00, 0x00}; // mov ax, [edx+0x27c0]
constexpr uint8_t kKindOf[] = {0x55, 0x8b, 0xec, 0x83, 0xec, 0x08};        // push ebp; mov ebp, esp; sub esp, 8
constexpr uint8_t kScoreIfPoints[] = {
    0x8b, 0x8d, 0x68, 0xe8, 0xff, 0xff,       // mov ecx, [ebp-0x1798]: the table
    0x0f, 0xbf, 0x81, 0xa2, 0x28, 0x00, 0x00, // movsx eax, word [ecx+0x28a2]: whose turn it is
    0x69, 0xc0, 0x80, 0x08, 0x00, 0x00,       // imul eax, eax, 0x880: a player's size
    0x01, 0xc8,                               // add eax, ecx
    0x0f, 0xbf, 0x91, 0xc0, 0x27, 0x00, 0x00, // movsx edx, word [ecx+0x27c0]: the card's place
    0xff, 0x74, 0x50, 0x04,                   // push dword [eax+edx*2+4]: the card, in the low word
    0xe8, 0x1b, 0xf9, 0xf4, 0xff,             // call kCardKind, which takes its argument off the stack
    0x8b, 0x8d, 0x68, 0xe8, 0xff, 0xff,       // mov ecx, [ebp-0x1798]
    0x66, 0x83, 0xf8, 0x01,                   // cmp ax, 1
    0x0f, 0x84, 0xcf, 0xc5, 0xf4, 0xff,       // je kScoreChosen
    0xe9, 0x97, 0xc6, 0xf4, 0xff,             // jmp kDiscardChosen
};

} // namespace

bool mendSecondChance(x86::Cpu &cpu) {
    static constexpr uint8_t kRoom[sizeof kScoreIfPoints] = {};
    if (!isAt(cpu, kChosenCard, kTable) || !isAt(cpu, kScoreChosen, kTurnOf) || !isAt(cpu, kDiscardChosen, kTakeOut) ||
        !isAt(cpu, kCardKind, kKindOf) || !isAt(cpu, kSecondChanceRoom, kRoom))
        return false;
    for (uint32_t i = 0; i < sizeof kScoreIfPoints; ++i)
        cpu.write8(kSecondChanceRoom + i, kScoreIfPoints[i]);
    constexpr uint8_t kJump = 0xe9;
    constexpr uint32_t kJumpSize = 5;
    cpu.write8(kChosenCard, kJump);
    cpu.write32(kChosenCard + 1, kSecondChanceRoom - (kChosenCard + kJumpSize));
    return true;
}

} // namespace reluva::hasbroclassic
