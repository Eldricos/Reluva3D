// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

namespace reluva::noid {

/** What a key asks of the game (0525:00eb). Up and Down climb by a door, and jump and roll elsewhere. */
enum class Command {
    kOther, ///< A key with no use in play: still a key to a screen that waits for one.
    kLeft,
    kRight,
    kUp,
    kDown,
    kJump, ///< The way the player faces, as kRoll.
    kJumpLeft,
    kJumpRight,
    kRoll,
    kRollLeft,
    kRollRight,
    kUse,     ///< A door or a phone.
    kAvoider, ///< Rids the floor of Noids, with one of the player's Noid Avoiders.
    kHelp,
    kPause,
    // What's heard, on and off:
    kMusic,
    kTones,     ///< The speaker's, but for a tune's.
    kClipTunes, ///< Whether a tune's notes are cut short.
    kSamples,   ///< The sampled sounds: effects and laughs.
    kAllSound,  ///< Music, tones and samples.
    kQuit,
    // One more of each, for a player who cheats:
    kMoreKeys,
    kMoreAvoiders,
    kMorePizzas,
};

/** How the joystick is held (0525:08fd): each way from -1 to 1, left and up below 0. */
struct Stick {
    float x = 0;
    float y = 0;
    bool button1 = false; ///< Jumps, or rolls with the stick down. With the other, a Noid Avoider.
    bool button2 = false; ///< A door or a phone.
};

} // namespace reluva::noid
