// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "emulation/x86/win32.h"

#include <memory>

namespace reluva::audio {
class Mixer;
}

namespace reluva::x86 {

class SoundLines;

/**
 * Aureal's A3D 2 and 3 (the A3dApi COM class, through CoCreateInstance) for
 * the programs of 1998 to 2000 that use them, written from the SDKs' guides
 * and the interfaces their headers declare.
 *
 * A source's wave data lives in the process's memory, where the program
 * writes it (Lock, Unlock). Its play position follows the process's clock,
 * so its position, time and status move as they would, a source played once
 * stops at its end, and its wave events are passed as it goes. What it
 * plays is handed, as it's passed, to the mixer as a stream; positions in
 * 3D become a gain and a pan, and the polygons of an audio frame what's in
 * a source's way and what it's reflected by.
 */
class A3d {
public:
    /**
     * Stands in for the class in `process`, wrapping its createComObject:
     * other classes still go to the one set before. The volume is
     * `lines`'s wave line, or its own without.
     */
    explicit A3d(Win32Process &process, std::shared_ptr<SoundLines> lines = nullptr);
    ~A3d();

    // Where sound goes; none, and sources play in silence (their positions
    // still move).
    audio::Mixer *mixer = nullptr;
    /**
     * Whether the card does occlusion and reflections, as one with a Vortex
     * 2 does; without, a program is told it has neither.
     */
    bool geometry = false;
    /**
     * Placed sources heard as on headphones (audio::Binaural), each ear
     * as a head would bring the sound, in place of the speakers' pan.
     */
    bool headphones = false;
    /** Sources made so far, and those playing now. */
    ///@{
    size_t sourcesMade() const;
    size_t sourcesPlaying() const;
    ///@}

    struct State;

private:
    std::unique_ptr<State> _s;
};

} // namespace reluva::x86
