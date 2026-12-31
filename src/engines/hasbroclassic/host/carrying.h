// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>

namespace reluva::hasbroclassic {

/** Where ClassicCard.exe starts to look for the board a card is carried over. */
constexpr uint32_t kBoardSearch = 0x4e2344;
/** Where it goes by what was found. */
constexpr uint32_t kBoardFound = 0x4e23a8;
/** The end of its code, with room after it to the end of the page. */
constexpr uint32_t kAfterCode = 0x59ed50;

/**
 * Lets a card be carried in ClassicCard.exe's Mille Bornes, loaded in
 * `cpu`'s memory. While one is, the program looks each turn for the board
 * it's over (0x4e2344), and with none goes by a number it never set: what
 * was left on the stack, which may still name the board of a turn before.
 * In Reluva it then sometimes stops, reading a board that isn't there. The
 * number is made 0, for no board, before it looks.
 * @return False, changing nothing, where its code isn't as expected.
 */
bool mendCarrying(x86::Cpu &cpu);

} // namespace reluva::hasbroclassic
