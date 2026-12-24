// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <memory>

namespace reluva::x86 {

class SoundLines;
class Win32Process;

/**
 * WINMM's mixer functions: the sound card's volume controls, as the
 * volume control program shows them (docs/common/x86/mixer-device.md).
 */
class MixerDevice {
public:
    /** What the card has. */
    struct Card {
        bool present = true; // else there's no mixer device
        bool wave = true;    // a line for waves
        bool midi = true;    // and for MIDI; the CD's is always there
    };
    /** Provides the functions to `process`, over these lines. */
    MixerDevice(Win32Process &process, std::shared_ptr<SoundLines> lines, const Card &card);
    ~MixerDevice();

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
