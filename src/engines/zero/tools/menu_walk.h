// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "audio/mixer.h"
#include "engines/zero/swbf/game.h"

#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

namespace reluva::zero::tools {

/** Walks the menus without a window, a step at a time. */
class MenuWalk {
public:
    /**
     * Both must outlive it.
     * @param frame What a frame is, if it's more than this game's own.
     */
    MenuWalk(swbf::Game &game, audio::Mixer &mixer, std::function<void()> frame = {});

    /**
     * Takes a step: "enter", "esc", "up" and so on, or a letter, a key,
     * held from "+tab" to "-tab"; "x,y" a click there; "=text" typed; "~screen" waits for one; "!code"
     * runs a script; a number waits so many seconds; "?" lists the texts
     * shown; "*seed" does many things by chance, to find the scripts'
     * errors. "win", "lose" and "leave" do the last key or click again and
     * again until a battle begins, and go through that to the menus after
     * it. "win:enter/10,20" does those named, one after another.
     * @return Whether it could be done.
     */
    bool step(const std::string &step);
    void frame() { _frame(); }

    /** What shows: the screen, and a popup or an error over it. */
    std::string shown() const;
    /** Prints the texts on the screen and where: "x,y text". */
    void list() const;
    /** What went wrong in the scripts, those of the battles too. */
    std::set<std::string> problems() const;

private:
    struct Shown {
        int x = 0;
        int y = 0;
        std::string text;
    };

    std::vector<Shown> texts() const;
    static void listIn(const InterfaceObject &object, std::vector<Shown> &out);
    void wander(uint32_t seed);
    static uint32_t keyNamed(const std::string &name);
    void press(uint32_t key);
    void turnKey(uint32_t key, bool down);
    void click(int x, int y);
    bool waitFor(const std::string &screen);
    bool enterBattle();
    bool fight(const std::string &how);

    swbf::Game &_game;
    audio::Mixer &_mixer;
    std::function<void()> _frame;
    std::string _last = "enter";
    std::vector<std::string> _again; // done until a battle begins
    std::set<std::string> _problems;
};

} // namespace reluva::zero::tools
