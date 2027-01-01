// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>

namespace reluva::hasbroclassic {

/** Where ClassicCard.exe's Cribbage, its Go button pressed, calls kSayGo. */
constexpr uint32_t kGoPressed = 0x52b304;
/** Says Go for the player whose turn it is; the table is in ECX. */
constexpr uint32_t kSayGo = 0x5304f9;
/** Where the seats are looked through for one that's elsewhere. */
constexpr uint32_t kAnyElsewhere = 0x55a67e;
/** Whether a seat is played at another computer; the seats are in ECX. */
constexpr uint32_t kIsElsewhere = 0x55a2f2;
/** The program's table of seats. */
constexpr uint32_t kSeats = 0x6f1ad8;
/** Where Cribbage, a card pressed, has whose turn it is looked up in kSeats. */
constexpr uint32_t kCardPressed = 0x52b2a1;
/** Room after the end of its code, past what mendCarrying() puts there. */
constexpr uint32_t kGoRoom = 0x59ed60;

/**
 * Keeps the Go button of ClassicCard.exe's Cribbage, loaded in `cpu`'s
 * memory, from working in the turn of a player at another computer. The
 * original's says Go for them: when they say it too, one of the two is taken
 * for a later Go, and the game can stop for good. Saying it for a player at
 * this computer, or for the computer itself, does no harm and still works.
 * @return False, changing nothing, where its code isn't as expected.
 */
bool mendSayingGo(x86::Cpu &cpu);

} // namespace reluva::hasbroclassic
