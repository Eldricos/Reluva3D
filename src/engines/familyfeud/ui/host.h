// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/familyfeud/formats/program.h"

#include <cstdint>
#include <optional>

namespace reluva::familyfeud {

/** What the player pressed: a character, or one of these. */
using Key = int;
constexpr Key kBackspaceKey = 8;
constexpr Key kReturnKey = 13;
constexpr Key kEscapeKey = 27;
constexpr Key kSoundKey = 0x100; // F1, but for the player's own bindings
constexpr Key kUpKey = 0x101;
constexpr Key kDownKey = 0x102;
constexpr Key kOtherKey = 0x103; // one that's none of what's asked for

/** What the game waits for a key for, as the player may bind one thing to several. */
enum class Asked {
    kAnything,
    kChoice, // 1 or 2, yes or no
    kChampion,
    kRing,
    kLine // text
};

/**
 * What the game's screens need around them: time, the keyboard and the
 * speaker. The game waits inside these calls, as the original does. Once the
 * player has left they come back at once, and whoever loops on them has to
 * ask left().
 */
class Host {
public:
    virtual ~Host() = default;

    /** Whether the player has left, for good. */
    virtual bool left() const = 0;

    /** Shows a picture for some sixteenths of a second, by the game's clock. */
    virtual void wait(const Surface &picture, int sixteenths) = 0;
    /** Shows a picture till a key is pressed, or takes one pressed before. */
    virtual Key key(const Surface &picture, Asked asked) = 0;
    /** Shows a picture and takes a key that's been pressed already, if there is one. The clock runs meanwhile. */
    virtual std::optional<Key> pressed(const Surface &picture, Asked asked) = 0;

    /** Sounds a tune in place of any other. */
    virtual void play(TuneId tune) = 0;
    /** Stops the one that sounds. */
    virtual void silence() = 0;

    /**
     * The game's clock: 64 ticks a second from startClock(), and otherwise
     * the PC's own, 18.2 a second. Each start silences the speaker.
     */
    ///@{
    virtual void startClock() = 0;
    virtual void stopClock() = 0;
    virtual uint16_t ticks() const = 0;
    ///@}
};

} // namespace reluva::familyfeud
