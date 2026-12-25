// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/carmen/game_data.h"
#include "engines/carmen/render/canvas.h"
#include "engines/carmen/render/lettering.h"
#include "engines/carmen/ui/controls.h"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace reluva::carmen {

/**
 * Thrown out of whatever the game is at when it's to end, which the
 * original does from anywhere too, by leaving its program.
 */
struct Ending {
    Error why; // success if the player left
};

class Screen;

/**
 * A set of pictures in one of the screen's banks of colours, which is its
 * own while this lives. Its colours stay on the screen after that, until
 * another set takes the bank.
 */
class PictureBank {
public:
    PictureBank(Screen &screen, int bank, std::vector<Picture> pictures);
    ~PictureBank();
    PictureBank(PictureBank &&other) noexcept;
    PictureBank(const PictureBank &) = delete;
    PictureBank &operator=(const PictureBank &) = delete;
    PictureBank &operator=(PictureBank &&) = delete;

    /** A picture by its place in the set, in the screen's colours. */
    const Picture &operator[](int i) const { return _pictures.at(size_t(i)); }
    int count() const { return int(_pictures.size()); }
    /** Turns so many of the pictures round, from left to right. */
    void mirror(int first, int count);
    /** One of the set's 16 colours as the screen numbers it. */
    uint8_t color(int color) const { return uint8_t(_bank * kColors + color); }

private:
    Screen *_screen;
    int _bank;
    std::vector<Picture> _pictures;
};

/**
 * What the player sees, and the time it takes: the picture, its 256
 * colours in 16 banks, the pointer, and every wait the game makes, in its
 * own ticks of 1/72 of a second. While it waits the picture is shown, the
 * player's doings are taken in, and whatever moves by itself does.
 */
class Screen {
public:
    /** @param settings The player's, with the controls as they've bound them. */
    Screen(System &sys, const GameData &data, const std::map<std::string, std::string> &settings);

    /** Opens the window's picture, black. */
    Error open();

    const GameData &data() const { return _data; }
    const Font &font() const { return _data.program().font(); }
    /** The picture on the screen; what's drawn on it shows from the next wait on. */
    Canvas &canvas() { return _canvas; }

    // Colours. The first 16 are the program's own.

    void setColor(int color, Color to) { _colors[size_t(color)] = to; }
    Color color(int color) const { return _colors[size_t(color)]; }
    /** Sets the first 16 back to the program's. */
    void restoreColors();
    /** Brings the colours given down to black, all in step. */
    void fadeOut(const std::vector<int> &colors);

    /**
     * Loads a set of pictures, its colours into a bank: 1 to 8, or 0 for
     * the first that's free of the rest. A set without colours is in the
     * program's.
     */
    PictureBank load(DataFile file, uint16_t set, int bank = 0);
    /** The same for one picture that isn't in a set. */
    PictureBank loadOne(DataFile file, uint16_t picture, int bank);

    // Time, in ticks.

    /** The time when a wait started now ends. */
    uint64_t after(int ticks) const { return now() + uint64_t(ticks); }
    bool over(uint64_t time) const { return now() >= time; }
    /** Waits till a time, or till the player cancels. */
    void waitTill(uint64_t time);
    void wait(int ticks) { waitTill(after(ticks)); }

    /** What's done while the game waits, over and over; it gives what the player did, by poll(). */
    using Idle = std::function<Input()>;
    /** Has `idle` done from now on, or only poll() if it's none, and gives what was till now. */
    Idle setIdle(Idle idle);
    Input idle() { return _idle ? _idle() : poll(); }

    /**
     * Shows the picture as it is, and gives the next thing the player did;
     * if nothing, that's after a tick.
     */
    Input poll();

    /** Has the keys type (Controls::type), or work the game again. */
    void type(bool on);
    /** What has been typed since it was last asked for (Controls::typed). */
    std::string typed() { return _controls.typed(); }

    /** Changes the picture to another, or a part of it, a fifth of its rows at a time. */
    void reveal(const Canvas &to, const Rect &area = kWholeScreen);

    // The pointer.

    /** Shows the pointer or not, and gives whether it was. */
    bool showPointer(bool shown);
    bool pointerShown() const { return _pointerShown; }
    Point pointer() const { return _controls.pointer(); }
    void movePointer(Point to) { _controls.movePointer(to); }

private:
    friend class PictureBank;

    uint64_t now() const;
    PictureBank bankOf(std::vector<Picture> pictures, const std::optional<Colors> &colors, int bank);
    void present();
    void drawPointer();

    System &_sys;
    const GameData &_data;
    Controls _controls;
    Canvas _canvas;
    std::array<Color, 256> _colors{};
    uint16_t _banks = 0; // a bit for each that's in use
    Idle _idle;
    bool _pointerShown = false;

    // What's in the window now.
    Surface _frame;
    Surface _shown;
    std::array<Color, 256> _shownColors{};
};

/** Has the keys type, till this goes. */
class Typing {
public:
    explicit Typing(Screen &screen) : _screen(screen) { _screen.type(true); }
    ~Typing() { _screen.type(false); }
    Typing(const Typing &) = delete;
    Typing &operator=(const Typing &) = delete;

private:
    Screen &_screen;
};

/** Has something done while the game waits, till this goes. */
class WhileWaiting {
public:
    WhileWaiting(Screen &screen, Screen::Idle idle) : _screen(screen), _before(screen.setIdle(std::move(idle))) {}
    ~WhileWaiting() { _screen.setIdle(std::move(_before)); }
    WhileWaiting(const WhileWaiting &) = delete;
    WhileWaiting &operator=(const WhileWaiting &) = delete;

private:
    Screen &_screen;
    Screen::Idle _before;
};

} // namespace reluva::carmen
