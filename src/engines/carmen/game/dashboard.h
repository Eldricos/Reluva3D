// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/audio/sounds.h"
#include "engines/carmen/formats/program.h"
#include "engines/carmen/formats/text.h"
#include "engines/carmen/game/chance.h"
#include "engines/carmen/game/screen.h"
#include "engines/carmen/ui/windows.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>

namespace reluva::carmen {

/** The Chronoskimmer's four large buttons, from the left. */
enum LargeButton { kTravel, kSearch, kData, kAbort, kLargeButtons };

/** How many small buttons there are beside its panel: the one at the bottom, which goes back or on, then from the top. */
constexpr int kSmallButtons = 6;

/** What's given instead of a button if none was pressed. */
constexpr int kNoButton = -1;

/** Where the Chronoskimmer's view is on the screen. */
constexpr Rect kView{8, 32, 144, 183}; // DS:29ee

/**
 * What an agent has before them in the Chronoskimmer: its view, its panel
 * with six buttons beside it, its four large buttons, lamps, clocks and
 * the plate with the country's name.
 */
class Dashboard {
public:
    static constexpr int kLamps = 4;

    Dashboard(Screen &screen, Sounds &sounds, Chance &chance, Windows &windows);

    Screen &screen() const { return _screen; }
    Sounds &sounds() const { return _sounds; }
    Chance &chance() const { return _chance; }
    const Program &program() const { return _screen.data().program(); }

    /** One of its parts, by its place in their set. */
    const Picture &part(int i) const { return _parts[i]; }

    /** What the texts on the panel call the agent, the thief and the rest. */
    Names &names() { return _names; }

    // The instruments, each as it is now on the screen, or on a picture that's got ready out of sight.

    void drawCountry(Canvas &canvas, const std::string &name) const;
    void drawYear(Canvas &canvas, int year) const;
    /** @param hours The clock is blank without. */
    void drawHours(Canvas &canvas, std::optional<int> hours) const;
    void drawButton(Canvas &canvas, int button, bool pressed, bool lit) const;
    void drawLamp(Canvas &canvas, int which, bool lit) const;

    void showHours(std::optional<int> hours) { drawHours(_screen.canvas(), hours); }
    /** Has the hours run up from none. */
    void countHours(int hours);
    /** Has the year run through others, then stop at this one. */
    void rollYear(int year);
    /** Turns the lamp of one of the large buttons off, or of all. */
    ///@{
    void turnOff(int button) { drawButtonLamp(_screen.canvas(), button, false, false); }
    void turnOff();
    ///@}
    /**
     * Lights four of its lamps one after another.
     * @param button Whose lamps, or kNoButton for any.
     */
    void blink(int button = kNoButton, bool aloud = true);
    /** Lights all lamps at once, four times, with an alarm. */
    void soundAlarm();
    /** What's heard as something has slid into place. */
    void click();
    /** Plays a sound to its end. */
    void playThrough(uint16_t sound);

    // The view.

    /** Has it show a picture from now on, whenever it's shown; it keeps the picture's colours. */
    void setView(PictureBank picture);
    /** The same for what's drawn on the canvas where the view is. */
    void setView(const Canvas &view) { _view = view; }
    const Canvas &view() const { return _view; }
    /** Changes it to black, or back to its picture, a few rows at a time. */
    ///@{
    void clearView();
    void restoreView();
    ///@}
    /** Takes the machine to a country with all the noise it makes. What's to be in the view has been set. */
    void leap(const std::string &country);
    /**
     * Shakes a part of the screen, and changes it to another picture on the way.
     * @param changes Which rows of it change.
     * @param country Whose name comes on the plate, if any does.
     */
    void shake(const Rect &area, const Rect &changes, const Canvas &to, const std::string *country = nullptr);

    // The panel.

    void clearPanel();
    /** Writes a text on it, and no more than that, after its lamps have blinked. */
    void say(std::string_view text, Along across = Along::kStart, Along down = Along::kStart);
    /** Says something till the player goes on. */
    void tell(std::string_view text);
    /** Writes one at once. */
    void write(std::string_view text, Along across = Along::kStart, Along down = Along::kStart);
    /** Says something in the middle of it, and waits for so many ticks. */
    void announce(Text text, int ticks = 0);
    const std::string &text(Text id) const { return program().text(id); }
    /** Tells the player of something that went wrong, in a window. */
    void warn(const Error &error) { _windows.message(error.message); }
    /** Writes what one of the small buttons is for beside it. */
    void label(int button, const std::string &words);
    /** The same for something that it changes, with what that is now, if anything. */
    void labelSetting(int button, const std::string &name, const std::string &value);
    /** Shows a menu on the panel, and nothing else. */
    ///@{
    void showMenu(std::span<const std::string> words);
    void showMenu(Menu id, int page = 0) { showMenu(program().menu(id, page)); }
    ///@}

    // The buttons.

    /**
     * Has the player press one of the small buttons, or a large one, if
     * they have a mouse to do it with.
     * @param current The small one that the arrow keys start from.
     * @return Its place, the large ones' after the small, or kNoButton if they cancelled.
     */
    int choose(int current);
    /** The same, but the arrow keys go to the large ones, and their places come first. */
    int chooseLarge(int current);
    /** Shows a small button pressed. */
    void pressSmall(int button);
    /** Shows a large one pressed, and gives it. @param stays Whether it stays lit. */
    int pressLarge(int button, bool stays = true);
    /** What the player went on with from a menu: one of the small buttons, or a large one, or back with neither. */
    struct Choice {
        int small = 0;
        int large = kNoButton;
    };
    /** Has the player press one of the small buttons, or a large one, and shows it. @see choose() */
    Choice pick(int current);
    /** Labels the bottom button, and waits for it; the others do nothing. */
    void waitToContinue();
    /** The same, but a large button is taken too, and given. */
    int waitForAny(const std::string &words);
    /** Has the player type something on a white line of it. @see Windows::type() */
    std::string type(const Rect &area, int most, int margin) { return _windows.type(area, most, margin); }
    /** Has the player answer a question with one of two buttons. */
    bool ask(Text yes, Text no);

private:
    void drawButtonLamp(Canvas &canvas, int button, bool pressed, bool lit) const;

    Screen &_screen;
    Sounds &_sounds;
    Chance &_chance;
    Windows &_windows;
    PictureBank _parts;
    Names _names;
    std::optional<PictureBank> _picture; // the view's
    Canvas _view;
};

} // namespace reluva::carmen
