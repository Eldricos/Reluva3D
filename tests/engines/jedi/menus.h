// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The menus' files made up for tests: each picture a rectangle of a colour
// of its own; and a player who does things in the menus.

#include "common/events.h"
#include "common/headless_system.h"
#include "tests/engines/jedi/films.h"
#include "tests/engines/jedi/install.h"

#include <deque>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** The colours the menus write and mark with, as entries of the made-up palette. */
enum MadeUpColor : uint8_t { kLineColor = 1, kChosenColor, kBarColor, kUnfocusedColor, kNameColor, kEdgeColor };
constexpr uint8_t kMessageColor = 15;
/** What the letters of the made-up font measure; each is a full rectangle. */
constexpr int kLetterWidth = 5;
constexpr int kLetterHeight = 7;

/** A picture of an ANIM: where it goes and its colour; without a size it's there only to be counted. */
struct Rect {
    int left = 0;
    int top = 0;
    int w = 1;
    int h = 1;
    uint8_t color = 0;
};

inline Bytes makePictures(const std::vector<Rect> &rects) {
    std::vector<Bytes> frames;
    for (const Rect &r : rects)
        frames.push_back(makeDelta(r.left, r.top, r.w, r.h, r.color));
    return makeAnimation(frames);
}

/** The menus' FONT: all that can be typed. */
inline Bytes makeMenuFont() {
    constexpr int kCount = 95;
    Bytes out;
    put16(out, {' ', kCount, 8, kLetterHeight, kLetterHeight, 0});
    out.resize(out.size() + kCount, kLetterWidth);
    out.resize(out.size() + size_t(kCount) * kLetterHeight, 0xf8);
    return out;
}

inline Bytes makeMenuColors() {
    Bytes colors(256 * 3);
    const auto set = [&colors](int entry, uint8_t r, uint8_t g, uint8_t b) {
        colors[size_t(entry) * 3] = r;
        colors[size_t(entry) * 3 + 1] = g;
        colors[size_t(entry) * 3 + 2] = b;
    };
    for (int i = 0; i < 256; ++i)
        set(i, uint8_t(i), 0, 200);
    set(0, 0, 0, 0);
    set(kLineColor, 126, 126, 126);
    set(kChosenColor, 255, 255, 255);
    set(kBarColor, 0, 126, 0);
    set(kUnfocusedColor, 0, 84, 0);
    set(kNameColor, 168, 168, 168);
    set(kEdgeColor, 84, 84, 84);
    return makeColors(0, colors);
}

/** Where a button is in all of the made-up menus, by its place in a row at the bottom. */
inline Rect buttonAt(int place, uint8_t color) {
    return {10 + place * 40, 180, 30, 10, color};
}

/**
 * Adds what the menus need to a Dark Forces folder: pictures, lists of keys,
 * two missions and their briefings. A button up has colour 40 + its place in
 * the row, and 20 more when it's down.
 */
inline void makeMenus(const std::filesystem::path &dir) {
    const auto up = [](int place) { return buttonAt(place, uint8_t(40 + place)); };
    const auto down = [](int place) { return buttonAt(place, uint8_t(60 + place)); };
    const Rect whole = {0, 0, 320, 200, 32};
    const Rect window = {60, 40, 200, 100, 33};

    writeBytes(dir / "LFD" / "AGENTMNU.LFD", makeLfd({{"agentmnu.ANIM", makePictures({whole,
                                                                                      down(0),
                                                                                      up(0),
                                                                                      down(1),
                                                                                      up(1),
                                                                                      down(2),
                                                                                      up(2),
                                                                                      down(3),
                                                                                      up(3),
                                                                                      {20, 30, 120, 130},
                                                                                      {170, 30, 120, 130},
                                                                                      {280, 56, 6, 7, 80},
                                                                                      {280, 56, 6, 7, 81},
                                                                                      {280, 56, 6, 7, 82}})},
                                                      {"agentdlg.ANIM", makePictures({window,
                                                                                      {60, 40, 200, 100, 34},
                                                                                      {60, 40, 200, 100, 35},
                                                                                      up(4),
                                                                                      down(4),
                                                                                      up(5),
                                                                                      down(5),
                                                                                      up(4),
                                                                                      down(4),
                                                                                      up(5),
                                                                                      down(5),
                                                                                      {100, 84, 126, 14}})}}));

    std::vector<Rect> settings = {{60, 10, 200, 160, 36}, down(4), up(4), down(5), up(5)};
    for (int row = 0; row < 12; ++row)
        settings.push_back({160, 20 + row * 10, 90, 9, 37});
    // The values of all the rows are as wide as they're high, but for the colours: 100 and on.
    for (int value = 0; value < 34; ++value)
        settings.push_back({161, 21, 20, 6, uint8_t(100 + value)});
    settings.push_back({160, 20, 1, 9, 38});
    // The data pad: its frame, around what a page shows; then the buttons.
    std::vector<Rect> pad = {{0, 0, 320, 200, 32}, {0, 0, 320, 4, 34}};
    for (int button = 0; button < 14; ++button)
        for (const int color : {120, 140})
            pad.push_back({2 + button * 22, 180, 20, 10, uint8_t(color + button)});
    pad.insert(pad.end(), {{120, 176, 10, 2, 35}, {132, 176, 10, 2, 0}});
    writeBytes(dir / "LFD" / "MENU.LFD",
               makeLfd({{"menu.PLTT", makeMenuColors()},
                        {"font8.FONT", makeMenuFont()},
                        {"cursor.DELT", makeDelta(0, 0, 4, 4, kChosenColor)},
                        {"escmenu.ANIM", makePictures({window, down(0), up(0), down(1), up(1), down(2), up(2), down(3),
                                                       up(3), down(4), up(4)})},
                        {"yesno.ANIM", makePictures({window,
                                                     {60, 40, 200, 100, 34},
                                                     {60, 40, 200, 100, 35},
                                                     down(5),
                                                     up(5),
                                                     down(6),
                                                     up(6),
                                                     down(5),
                                                     up(5),
                                                     down(6),
                                                     up(6)})},
                        {"config.ANIM", makePictures(settings)},
                        {"joycalib.ANIM", makePictures({window,
                                                        {},
                                                        {100, 60, 20, 9, 91},
                                                        {100, 60, 20, 9, 90},
                                                        {100, 60, 20, 9, 92},
                                                        {},
                                                        {},
                                                        {},
                                                        {},
                                                        down(4),
                                                        up(4)})},
                        {"pda.ANIM", makePictures(pad)},
                        {"okaydlg.ANIM", makePictures({window, down(4), up(4), {70, 50, 60, 60}})}}));

    Bytes frame; // around the text, with nothing drawn but its first row
    put16(frame, {100, 20, 299, 159, 200 << 1, 100, 20});
    frame.resize(frame.size() + 200, 39);
    put16(frame, {0});
    std::vector<Bytes> briefing = {makeDelta(0, 0, 320, 200, 32), frame};
    for (int place = 0; place < 7; ++place)
        for (const Rect &r : {down(place), up(place)})
            briefing.push_back(makeDelta(r.left, r.top, r.w, r.h, r.color));
    Bytes text; // 200 rows, each of the colour of its number, from 50 on
    put16(text, {0, 0, 99, 199});
    for (int y = 0; y < 200; ++y) {
        put16(text, {100 << 1, 0, y});
        text.resize(text.size() + 100, uint8_t(50 + y));
    }
    put16(text, {0});
    writeBytes(dir / "LFD" / "DFBRIEF.LFD", makeLfd({{"brief.ANIM", makeAnimation(briefing)},
                                                     {"brief.PLTT", makeMenuColors()},
                                                     {"one.DELT", text},
                                                     {"two.DELT", makeDelta(0, 0, 100, 60, 44)}}));

    writeBytes(
        dir / "HOTKEYS.MSG",
        bytesOf("MSG 1.0\r\nMSGS 28\r\n100 0: \"nN\"\r\n110 0: \"rR\"\r\n120 0: \"dD<27>\"\r\n130 0: \"bB<13>\"\r\n"
                "140 0: \"<13>\"\r\n150 0: \"<27>\"\r\n160 0: \"yY\"\r\n170 0: \"nN<13><27>\"\r\n180 0: \"yY\"\r\n"
                "190 0: \"nN<13><27>\"\r\n200 0: \"oO<13>\"\r\n230 0: \"cC<27>\"\r\n240 0: \"eE\"\r\n"
                "250 0: \"mM\"\r\n260 0: \"hH\"\r\n310 0: \"aA\"\r\n320 0: \"nN\"\r\n330 0: \"rR<13><27>\"\r\n"
                "340 0: \"cC\"\r\n350 0: \"qQ\"\r\n410 0: \"yY\"\r\n430 0: \"yY\"\r\n420 0: \"nN<27>\"\r\n"
                "450 0: \"yY\"\r\n440 0: \"nN<27>\"\r\n500 0: \"oO<13><27>\"\r\n510 0: \"jJ\"\r\n"
                "600 0: \"oO<13><27>\"\r\nEND\r\n"));
    writeBytes(dir / "JEDI.LVL", bytesOf("LEVELS 2\r\nFirst Place, one, l:\\one\r\nNext Place, two, l:\\two\r\n"));
    writeBytes(dir / "BRIEFING.LST",
               bytesOf("BRF 1.0\r\nBRIEFS 2\r\nLEV: one LFD: dfbrief.lfd ANI: brief PAL: brief\r\n"
                       "LEV: two LFD: dfbrief.lfd ANI: brief PAL: brief\r\n"));
}

/** Someone in the menus, who does one thing after another. */
class MenuPlayer : public HeadlessSystem {
public:
    /** Presses keys, one after another. */
    MenuPlayer &press(std::initializer_list<uint32_t> keys) { return keysAre(EventType::kKeyDown, keys); }
    /** Lets go of them. */
    MenuPlayer &release(std::initializer_list<uint32_t> keys) { return keysAre(EventType::kKeyUp, keys); }
    /** Presses one with others held. */
    MenuPlayer &chord(uint32_t key, uint16_t mods) {
        Event e;
        e.type = EventType::kKeyDown;
        e.key = key;
        e.mods = mods;
        add(e);
        return *this;
    }
    MenuPlayer &type(const std::string &text) {
        Event e;
        e.type = EventType::kTextInput;
        text.copy(e.text, sizeof e.text - 1);
        add(e);
        return *this;
    }
    MenuPlayer &mouse(EventType what, int x, int y) {
        Event e;
        e.type = what;
        e.button = MouseButton::kLeft;
        e.mouseX = x;
        e.mouseY = y;
        add(e);
        return *this;
    }
    MenuPlayer &click(int x, int y) { return mouse(EventType::kMouseDown, x, y).mouse(EventType::kMouseUp, x, y); }
    MenuPlayer &joystick() {
        Event e;
        e.type = EventType::kJoyButtonDown;
        add(e);
        return *this;
    }
    MenuPlayer &wait(uint64_t ms) {
        _time += ms;
        return *this;
    }
    /** Looks at what's there after all that. */
    MenuPlayer &look(std::function<void()> what) {
        _actions.push_back({_time, {}, std::move(what)});
        return *this;
    }
    /** The colour at a place of the screen. */
    int at(int x, int y) const { return _screen.pixels[size_t(y) * size_t(_screen.w) + size_t(x)]; }
    bool idle() const { return _actions.empty(); }

    /** Closes the window once there's nothing more to do. */
    bool pollEvent(Event &event) override {
        while (!_actions.empty() && _actions.front().time <= getMillis()) {
            const Action action = std::move(_actions.front());
            _actions.pop_front();
            event = action.event;
            if (!action.look)
                return true;
            action.look();
        }
        if (!_actions.empty() || getMillis() < _time)
            return false;
        event = {};
        event.type = EventType::kQuit;
        return true;
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        _screen = screen;
    }

private:
    static constexpr uint64_t kPause = 200; // long enough for a button to come up again

    struct Action {
        uint64_t time;
        Event event;
        std::function<void()> look;
    };

    MenuPlayer &keysAre(EventType what, std::initializer_list<uint32_t> keys) {
        for (const uint32_t k : keys) {
            Event e;
            e.type = what;
            e.key = k;
            add(e);
        }
        return *this;
    }
    void add(const Event &event) {
        _actions.push_back({_time, event, nullptr});
        _time += kPause;
    }

    std::deque<Action> _actions;
    uint64_t _time = kPause; // when the next one is
    Surface _screen;
};

} // namespace reluva::test
