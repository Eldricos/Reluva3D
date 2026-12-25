// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The tunes (TDSND.SND): docs/engines/testdrive/formats/tdsnd-snd.md.

#include "common/types.h"

#include <cstdint>
#include <span>
#include <string>
#include <vector>

namespace reluva::testdrive {

/** A note, or what else is done between them. */
struct TuneStep {
    /** What a step is, and which of the fields below it uses. */
    enum class Kind {
        kNote,      ///< `note` for `ticks`.
        kGap,       ///< Notes from here on end early, by their length divided by 2 to the power of `shift`; 0: not.
        kRepeat,    ///< What's up to `level`'s kRepeatEnd is played `times` more.
        kRepeatEnd, ///< Of `level`, there being three, each inside another.
        kLeave,     ///< On to the end of `level`'s repeat, if this is its last time.
    };
    Kind kind = Kind::kNote;
    int note = 0;  ///< 0 for silence, 1 and up by semitones: a place in Program::noteDivisors.
    int ticks = 0; ///< A hundredth of a second each.
    int shift = 0;
    int level = 0;
    int times = 0;
};

/** One tune. */
struct Tune {
    std::string name;
    std::vector<TuneStep> steps;
};

/** Reads the tunes; fails if one doesn't come to its end, or holds what isn't a step. */
Error readTunes(std::span<const uint8_t> file, std::vector<Tune> &out);

} // namespace reluva::testdrive
