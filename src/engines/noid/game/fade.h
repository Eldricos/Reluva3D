// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How one screen gives way to the next (docs/engines/noid/systems/screens.md).

#pragma once

#include "engines/noid/formats/picture.h"

#include <array>
#include <cstdint>

namespace reluva::noid {

/** The game's fades: the eleven it draws from, by the number drawn (02ba:0eb8), and the title's own. */
enum class FadeKind {
    kDissolve, ///< Specks all over.
    kRowsInward,
    kColumnsFalling, ///< Each at a speed that keeps changing.
    kInterleaved,    ///< Half of each row's pixels from the top, half from the bottom.
    kRowsOutward,
    kColumnsInward,
    kColumnsOutward,
    kColumnsRising,
    kRowsFromLeft,
    kRowsFromRight,
    kDiagonal, ///< From two corners.
    kTitle,    ///< Specks too, over all but the sides.
};
constexpr int kDrawnFades = 11;

/** One fade, a step at a time. */
class Fade {
public:
    /** To the screen `to`, which has to outlast it. `random` is the game's own generator's seed. */
    Fade(FadeKind kind, const Picture &to, uint32_t &random);

    /** Brings more of the new screen onto `screen`; false if there was no more to bring. */
    bool step(Picture &screen);
    /** Whether all of it is there. */
    bool done() const { return _step >= steps(); }
    /** How long to wait before each step, in microseconds. */
    int stepMicros() const;
    /** Whether a key ends it, with all of the new screen there at once. */
    bool endsOnKey() const { return _kind == FadeKind::kTitle || _kind == FadeKind::kColumnsOutward; }

private:
    int steps() const;
    int moreOf(int line, int length);
    void dissolve(Picture &screen);
    void dissolveCga(Picture &screen);
    void nextSpeck();
    void interleave(Picture &screen);

    FadeKind _kind;
    const Picture *_to;
    uint32_t *_random;
    int _step = 0;
    std::array<uint8_t, kScreenH> _lines{}; ///< How far each row or column has come, or the title's next speck in it.
    uint32_t _speck = 1;                    ///< Which speck the dissolve is at.
};

} // namespace reluva::noid
