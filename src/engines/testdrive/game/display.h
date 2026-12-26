// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The game's window, the clock it goes by and what the player does in it:
// docs/engines/testdrive/systems/screens.md.

#include "audio/pc_speaker.h"
#include "common/events.h"
#include "common/system.h"
#include "common/types.h"
#include "engines/testdrive/game/canvas.h"
#include "engines/testdrive/game/player_input.h"
#include "engines/testdrive/game/sound.h"
#include "engines/testdrive/game_data.h"

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string>

namespace reluva::testdrive {

/** The setting for how tall the picture is: kSquarePixels, or else as a screen of the time had it, 4 by 3. */
inline constexpr const char *kPictureShape = "picture_shape";
inline constexpr const char *kSquarePixels = "square";

/** A key typed, as DOS gives it: its letter, or for one that has none where it is on the keyboard, times 256. */
using DosKey = uint16_t;

namespace doskey {
constexpr DosKey kNone = 0;
constexpr DosKey kBackspace = 0x08;
constexpr DosKey kEnter = 0x0d;
constexpr DosKey kEscape = 0x1b;
constexpr DosKey kOther = 0x4700; ///< Home, which does what any key does.
constexpr DosKey kUp = 0x4800;
constexpr DosKey kLeft = 0x4b00;
constexpr DosKey kRight = 0x4d00;
constexpr DosKey kDown = 0x5000;
constexpr DosKey kInsert = 0x5200;
constexpr DosKey kDelete = 0x5300;
constexpr DosKey kClosed = 0xffff; ///< None: the player has closed the game.
} // namespace doskey

/**
 * The picture on the screen, which one screen of the game leaves to the
 * next, and the waits between its changes. It's shown as time passes, so
 * a wait has to follow each change. Once the player has closed the game no
 * wait takes any time, and those for a key give kClosed. The sound goes by
 * the same clock.
 */
class Display {
public:
    static constexpr int kWidth = 320;
    static constexpr int kHeight = 200;
    static constexpr int kTicksPerSecond = 100;

    /** Is given what the speaker is, once a tick. */
    using Speaker = std::function<void(const audio::SpeakerTone &)>;

    /**
     * `system` and `data` have to outlive this.
     * @param settings The game's, for its controls and kPictureShape.
     */
    Display(System &system, const GameData &data, Speaker speaker = {},
            const std::map<std::string, std::string> &settings = {});

    /** Opens the window. */
    Error open();
    bool isClosed() const { return _isClosed; }

    Canvas &screen() { return _screen; }
    Sound &sound() { return _sound; }
    PlayerInput &input() { return _input; }

    /** Starts a wait of so many ticks, 100 a second, in place of the one there was. */
    void startWait(int ticks) { _waitEnd = _tick + uint64_t(ticks); }
    /** The last key typed since it was last asked, or the next until that wait's end; kNone if there's none. */
    DosKey waitForKey();
    /** Until that wait's end. A key typed meanwhile is kept. */
    void waitOut();
    void pause(int ticks);
    /** For as long as it takes. */
    DosKey waitForAnyKey();
    /** Forgets the keys typed so far. */
    void dropKeys();
    /** Whether keys come by the letters they make, as for typing a name, and none is lost to the next. */
    void setTyping(bool isTyping);

    /** For a drive, which has its own way with input: waits for the next tick. False once the game is closed. */
    bool waitForTick();
    /** The next thing the player has done, but for closing the game; false if there's none. */
    bool nextInput(Input &input);
    /** Turns the sound on or off, if that's what it's for. Whether it was. */
    bool takeSound(const Input &input);

private:
    void takeKeys();
    void takeInput(const Input &input);
    DosKey keyOf(const Input &input) const;
    void show();

    System &_system;
    const GameData &_data;
    Canvas _screen;
    Sound _sound;
    Speaker _speaker;
    PlayerInput _input;
    bool _isSquare;   ///< Its pixels are, and not taller as on a screen of the time.
    Surface _picture; ///< What's shown.
    uint64_t _tick = 0;
    uint64_t _start = 0;   ///< When the first tick was, by the system's clock.
    uint64_t _shownAt = 0; ///< The tick it was last shown at.
    uint64_t _waitEnd = 0;
    uint64_t _polledAt = 0; ///< The tick the controllers were last looked at.
    std::deque<DosKey> _keys;
    bool _isTyping = false;
    bool _isPaused = false;
    bool _isClosed = false;
};

} // namespace reluva::testdrive
