// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/noid/formats/picture.h"
#include "engines/noid/game/command.h"

#include <optional>

namespace reluva::noid {

/**
 * What a game in play needs of the world: keys, a joystick, and somebody to see to
 * what stops it for a while. Each of these returns when it's over, and
 * starts from the game's screen as it is then.
 */
class Host {
public:
    virtual ~Host() = default;

    /** The next key pressed, if there is one. */
    virtual std::optional<Command> key() = 0;
    /** How the joystick is held, with each button that was pressed since the last frame. */
    virtual Stick stick() = 0;
    /** Forgets the keys not taken yet, and the buttons. */
    virtual void dropKeys() = 0;
    /** Copies the game's screen to the Hercules, whose monitor shows nothing new until then (0069:1baf). */
    virtual void refresh() = 0;
    /** Waits for a key, and drops the others. */
    virtual void pause() = 0;
    /** Starts a tone, in Hz, or changes the one there is; and stops it. The game goes on. */
    ///@{
    virtual void tone(int pitch) = 0;
    virtual void quiet() = 0;
    ///@}
    /** Plays effect `n` of SOUNDS.SND, from 0. The game stands still for it. */
    virtual void effect(int n) = 0;
    /** Shows a box in the middle of the screen until a key is pressed, and takes it away. */
    virtual void box(const Picture &picture) = 0;
    /** The same for the computer's, where three figures are typed; the number they make, unless the player gave up. */
    virtual std::optional<int> accessCode(const Picture &picture) = 0;
    /**
     * Answers the Noid's phone, which goes off after `rounds` more of its
     * laughter. The player stands at `x`, on the storey whose top is `y`.
     */
    virtual void bomb(int x, int y, int rounds) = 0;
    /** The noise of a Noid Avoider. */
    virtual void avoider() = 0;
    /** A pizza is lost, and the Noid laughs, unless a key was pressed; whether it did, and is on the screen. */
    virtual bool lostPizza() = 0;
    /** Goes from the screen shown to a floor, with a song that starts there or, without one, the last that goes on. */
    virtual void arrive(const Picture &floor, std::optional<int> song) = 0;
    /** The last door opens, and leads to the last scene. */
    virtual void deliver(const Picture &scene) = 0;
    /** Shows the game's screen for a hundredth of a second, while the time left is counted. */
    virtual void count() = 0;
    virtual void gameOver(bool won) = 0;
};

} // namespace reluva::noid
