// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "common/system.h"
#include "engines/engine.h"
#include "engines/paganitzu/audio/speaker.h"
#include "engines/paganitzu/game/part_show.h"
#include "engines/paganitzu/formats/pictures.h"
#include "engines/paganitzu/ui/controls.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>

namespace reluva::paganitzu {

/**
 * The PC that a part's program finds itself on: its clock, its keys and
 * its speaker. The program holds everything while it waits, so each wait
 * here shows the screen and reads the player's controls meanwhile.
 *
 * A tick is one of the PC's clock, 18.2 a second, and BASIC's TIMER, which
 * the program waits by, moves with them. Once the player leaves, no wait
 * takes any time.
 */
class Console {
public:
    /** How many of the PC timer's clocks a tick is. */
    static constexpr uint64_t kTickClocks = 65536;

    /**
     * All must outlive it.
     * @param part The one (1-3) whose sounds it plays.
     * @param screen What's shown, as it is at the time.
     */
    Console(System &system, const GameTarget &target, int part, const Surface &screen, Display display = Display::kEga);
    ~Console();
    Console(const Console &) = delete;
    Console &operator=(const Console &) = delete;

    /** Opens the window; the game goes on without sound when there is none. */
    Error open();
    bool isLeaving() const { return _leaving; }

    /** The PC timer's clocks (audio::kPcTimerClock a second), and the ticks they make. */
    ///@{
    uint64_t clock() const;
    uint64_t tick() const { return clock() / kTickClocks; }
    ///@}
    void waitForClock(uint64_t clock);
    void waitForTick(uint64_t tick) { waitForClock(tick * kTickClocks); }
    /** Waits till so many ticks have come, the first of them perhaps at once. */
    void delay(int ticks) { waitForTick(tick() + uint64_t(ticks)); }
    /** For what the original does as fast as it can. Many in a row take as long as they say together, on any screen. */
    void pause(int milliseconds);
    enum class Answer { kNone, kSelect, kBack };
    /** Waits for a key that closes a box, for so many ticks at most, or for as long as it takes when 0. */
    Answer waitForKey(int ticks = 0);
    /** Goes on with such a wait, for a scene that moves meanwhile; a key pressed since the last one will do. */
    Answer waitOnForKey(int ticks) { return wait(ticks, false); }
    /** The same for any key, which goes on unless it goes back; one pressed before and not taken yet will do. */
    Answer nextKey(int ticks = 0);

    /** Which of EGA's colours each of the 16 is shown as, as PALETTE changes them; CGA can't. */
    ///@{
    using Colors = std::array<uint8_t, 16>;
    static constexpr Colors kOwnColors{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    void setColors(const Colors &colors);
    const Colors &colors() const { return _colors; }
    void setColor(int which, int shownAs);
    ///@}
    /** Which three colours CGA shows besides its background, as COLOR and SCREEN choose them. */
    ///@{
    enum class CgaColors { kBright, kPale, kPlay }; ///< Cyan, magenta and white, bright or not; green, red and brown.
    void setCgaColors(CgaColors colors);
    ///@}
    /** The background shown white, or black again. */
    void lightUp(bool on);

    void play(SoundEffect effect);
    void play(std::span<const Beep> beeps);
    /** Another of the game's programs starts (Speaker::startProgram). */
    void startProgram(bool soundsInBackground) { _speaker.startProgram(soundsInBackground); }
    bool isSoundOn() const { return _speaker.isOn(); }
    void setSoundOn(bool on) { _speaker.setOn(on); }

    Controls &controls() { return _controls; }
    /** Whether the player types text, for Controls::takeCharacter(). */
    void setTyping(bool on);

private:
    Answer wait(int ticks, bool forAnyKey);
    void readControls();
    void show(bool isLate);
    void showCgaColors(uint8_t background);

    System &_system;
    const GameTarget &_target;
    const Surface &_screen;
    audio::Mixer _mixer;
    Speaker _speaker;
    Controls _controls;
    Display _display;
    Colors _colors = kOwnColors;
    CgaColors _cgaColors = CgaColors::kPlay;
    bool _isHeard = false;
    bool _leaving = false;
    uint64_t _shownAt = 0; // in milliseconds
    uint64_t _due = 0;     // the clock the last wait was for
};

} // namespace reluva::paganitzu
