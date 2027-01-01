// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/cpu.h"

#include <cstdint>

namespace reluva::hasbroclassic {

/** Where ClassicCard.exe's Free Parking scores the card another player chose for a Second Chance card. */
constexpr uint32_t kChosenCard = 0x4eb37e;
/** Where it goes on to score that card, with the table in ECX. */
constexpr uint32_t kScoreChosen = 0x4eb384;
/** Where, the card scored, it takes it out of the hand and discards it. */
constexpr uint32_t kDiscardChosen = 0x4eb451;
/** A card's kind: 1 for points, 2 for the meter, 3 special. */
constexpr uint32_t kCardKind = 0x4ee6c0;
/** Room after the end of its code, past what mendSayingGo() puts there. */
constexpr uint32_t kSecondChanceRoom = 0x59ed80;

/**
 * Has Free Parking in ClassicCard.exe, loaded in `cpu`'s memory, treat a card
 * that another player chose for a Second Chance card as that player's own
 * copy does: one that isn't a point card is discarded and scores nothing.
 * The original's adds the special card's number to the score, which then
 * differs between the copies in a game over a network.
 * @return False, changing nothing, where its code isn't as expected.
 */
bool mendSecondChance(x86::Cpu &cpu);

} // namespace reluva::hasbroclassic
