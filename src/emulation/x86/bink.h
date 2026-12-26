// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include <cstdint>
#include <memory>

namespace reluva::audio {
class Mixer;
} // namespace reluva::audio

namespace reluva::x86 {

class Win32Process;

/**
 * RAD Game Tools' Bink player, binkw32.dll, for programs that ship it: its
 * movies decoded by Reluva's Bink decoder (video/bink.h), their frames
 * copied out in the surface types a program asks for, timed by the
 * process's clock (docs/common/x86/bink.md). The functions stood in for are
 * those of the 1.8 DLL that a program of the time calls to play a movie
 * through Direct3D 9: open, wait, decode, copy, next, close, the volume and
 * the sound system.
 */
class Bink {
public:
    /**
     * Stands in for binkw32.dll in `process`. A movie's sound goes to
     * `mixer` once the program has set a sound system; none, and movies
     * are silent. Both have to outlive the program's use of it.
     */
    explicit Bink(Win32Process &process, audio::Mixer *mixer = nullptr);
    ~Bink();
    Bink(const Bink &) = delete;
    Bink &operator=(const Bink &) = delete;

    /** The surface types BinkCopyToBuffer takes, as RAD numbers them. */
    enum SurfaceType : uint32_t {
        k24 = 1,       // B, G, R
        k24R = 2,      // R, G, B
        k32 = 3,       // B, G, R, 255
        k32R = 4,      // R, G, B, 255
        k32A = 5,      // B, G, R, A
        k32Ra = 6,     // R, G, B, A
        k4444 = 7,     // A4R4G4B4
        k5551 = 8,     // A1R5G5B5
        k555 = 9,      // X1R5G5B5
        k565 = 10,     // R5G6B5
        kYuy2 = 13,    // Y0 U Y1 V
        kUyvy = 14,    // U Y0 V Y1
        kUnknown = ~0u // what BinkDX9SurfaceType gives a format it has none for
    };

private:
    struct State;
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
