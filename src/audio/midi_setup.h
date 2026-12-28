// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/state.h"

#include <array>
#include <cstdint>
#include <vector>

namespace reluva::audio {

/**
 * What a synthesizer has been told that lasts past a note: each
 * channel's program, controllers and pitch bend, and the exclusive
 * messages, so a fresh synthesizer can be told them again, as a saved
 * machine's is when it's loaded (docs/common/state.md). Held notes
 * aren't kept: they'd sound again from their start.
 */
class MidiSetup {
public:
    /** A message sent: its status byte in bits 0-7, then its data bytes. */
    void note(uint32_t message);
    void noteExclusive(const std::vector<uint8_t> &message);
    /** The messages that set a synthesizer up as this says: the exclusive ones, then each channel's. */
    std::vector<uint32_t> channelMessages() const;
    const std::vector<std::vector<uint8_t>> &exclusives() const { return _exclusives; }
    void sync(SavedState &s);

private:
    static constexpr size_t kKeptExclusives = 64;                  // the latest, more than a game's set-up sends
    std::array<std::array<int16_t, 128>, 16> _controls = filled(); // -1: never sent
    std::array<int16_t, 16> _programs = filledChannels();
    std::array<int32_t, 16> _bends = filledBends();
    std::vector<std::vector<uint8_t>> _exclusives;

    static std::array<std::array<int16_t, 128>, 16> filled();
    static std::array<int16_t, 16> filledChannels();
    static std::array<int32_t, 16> filledBends();
};

} // namespace reluva::audio
