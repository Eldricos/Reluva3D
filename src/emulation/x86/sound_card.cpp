// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "emulation/x86/sound_card.h"

#include <array>

namespace reluva::x86 {

namespace {

// Sources and how sure each number is: docs/common/x86/dsound.md#the-card.
constexpr std::array<SoundCard, 3> kCards = {{
    // An ISA card, with one stream from its DSP: DirectSound mixes
    // everything in software.
    {"sb16", "Creative Sound Blaster 16", 5000, 44100, 0, 0, false, false},
    {"live", "Creative Sound Blaster Live!", 4000, 48000, 64, 32, true, false},
    {"vortex2", "Aureal Vortex 2", 4000, 48000, 92, 76, false, true},
}};

} // namespace

std::span<const SoundCard> soundCards() {
    return kCards;
}

const SoundCard *findSoundCard(std::string_view id) {
    for (const SoundCard &card : kCards)
        if (card.id == id)
            return &card;
    return nullptr;
}

} // namespace reluva::x86
