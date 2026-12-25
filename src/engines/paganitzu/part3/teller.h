// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/ui/storyteller.h"

#include <cstdint>
#include <span>

namespace reluva::paganitzu::part3 {

/**
 * What the two halves of Part 3's ending are told with, more than the
 * other parts have: its fades, and figures cut out with a mask
 * (docs/engines/paganitzu/systems/ending.md#part-3s). The scene must
 * outlive it.
 */
class Teller : protected Storyteller {
protected:
    explicit Teller(Scene &scene);

    /** Waits; a key ends it, as it does each wait of the original's that nothing moves in. */
    void rest(int seconds);
    void restFor(int ticks);
    /** The same till so many seconds after `start`, which no key ends. */
    void hold(uint64_t start, int seconds);
    void waitForAnyKey();
    /** The three pages under "The End", each till a key. */
    void lastPages();

    /** Types a message, rests, and takes it away as it came. */
    void tell(int message, int seconds);
    std::span<const MessageLine> lines(int message) const;

    /** Yellow alone, which the texts are in, to black and back. */
    ///@{
    void hideYellow();
    void showYellow();
    ///@}
    /** Every colour to white, and back to its own. */
    ///@{
    void flashToWhite();
    void flashBack();
    ///@}

    /** A picture out of a sheet of them. */
    static Surface piece(const Surface &sheet, Rect area);
    /** A figure without its background: `mask` is white where it is, and `picture` has its colours' opposites. */
    static void figure(Painter &onto, const Surface &picture, const Surface &mask, Point at);

    static constexpr int kPressAnyKey = 713;

    Painter &_page;
};

} // namespace reluva::paganitzu::part3
