// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The sound card a hosted program can be told its machine has
// (docs/common/x86/dsound.md#the-card): what DirectSound says it mixes
// itself, and whether it has EAX and A3D.

#pragma once

#include <cstdint>
#include <span>
#include <string_view>

namespace reluva::x86 {

/** The sound_card setting's value for none: DirectSound's generic card. */
inline constexpr std::string_view kGenericSoundCard = "generic";

/** A card, as DirectSound describes it to a program (DirectSound::useCard). */
struct SoundCard {
    std::string_view id;   // the sound_card setting's value: "live"
    std::string_view name; // to list it by
    // Its secondary buffers' rates, in Hz, as GetCaps gives them. A program
    // may make buffers at others, which are mixed as any are.
    uint32_t lowestRate = 0;
    uint32_t highestRate = 0;
    uint32_t mixingBuffers = 0; // buffers it mixes itself, 3D ones among them
    uint32_t buffers3d = 0;     // of those, the most that are 3D
    bool eax = false;           // EAX 1.0's and 2.0's property sets
    bool a3d = false;           // Aureal's A3D, through DirectSound's class
};

/** The cards offered, in the order a list of them gives them. */
std::span<const SoundCard> soundCards();

/**
 * The card whose id is `id`.
 * @return Null for kGenericSoundCard, and for an id no card has.
 */
const SoundCard *findSoundCard(std::string_view id);

} // namespace reluva::x86
