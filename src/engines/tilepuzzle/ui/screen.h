// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/system.h"
#include "engines/tilepuzzle/audio/music.h"
#include "engines/tilepuzzle/audio/sounds.h"
#include "engines/tilepuzzle/formats/pack.h"
#include "engines/tilepuzzle/game/world.h"
#include "engines/tilepuzzle/render/art.h"
#include "engines/tilepuzzle/ui/controls.h"
#include "engines/tilepuzzle/ui/progress.h"
#include "engines/tilepuzzle/ui/unfinished.h"

#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace reluva::tilepuzzle {

class Screen;

/** How long what has just come up takes no control: long enough to see it before a key held down goes on. */
constexpr int kTicksBeforeNext = kTicksPerSecond / 2;

/** What the screens share: the game being played, and what it's shown and heard with. */
struct Context {
    Pack pack;
    Art art;
    Progress progress;
    Unfinished unfinished;
    Sounds &sounds;
    Music &music;
    System &sys;
    /** The level played last, by its file, and whether that was its first win: the lists show it, or the one after. */
    struct Last {
        std::string file;
        bool beaten = false;
        int count = 0; // of the levels opened so far
        /** Equal when nothing has been played or won in between. */
        bool operator==(const Last &) const = default;
    } last;
    /** The files of the stories told before a level since the game or the editor was opened: each by itself once. */
    std::set<std::string> told;

    /** Puts a screen over the one that asks, or takes that one away: done once it returns. */
    ///@{
    void push(std::unique_ptr<Screen> screen) { pushed.push_back(std::move(screen)); }
    void pop() { ++popped; }
    ///@}

    std::vector<std::unique_ptr<Screen>> pushed;
    int popped = 0;
};

/** One of the game's screens; only the one on top is drawn and takes input. */
class Screen {
public:
    virtual ~Screen() = default;
    /** The size it's drawn at, in pixels. */
    ///@{
    virtual int width() const { return 320; }
    virtual int height() const { return 200; }
    ///@}
    /** The file of the tune heard while it's on top, empty for silence; nullopt for what's playing to go on. */
    virtual std::optional<std::string> tune(const Context & /*ctx*/) const { return std::string(); }
    /** Whether a level is being played in it now, which goes at the speed the player has chosen. */
    virtual bool isPlay() const { return false; }
    /** Whether leaving the program now would lose something. */
    virtual bool unsaved(const Context & /*ctx*/) const { return false; }
    /** The program is about to be left, whether it's on top or not. */
    virtual void leaving(Context & /*ctx*/) {}
    /** It's on top now: new, or what was over it has gone. */
    virtual void shown(Context & /*ctx*/) {}
    /** A key, the mouse or typed text. */
    virtual void event(Context & /*ctx*/, const Event & /*event*/) {}
    /** Goes on by `ticks`, which may be 0. */
    virtual void update(Context &ctx, const Controls &controls, int ticks) = 0;
    /** Draws the whole screen. */
    virtual void draw(const Context &ctx, Surface &out) const = 0;
};

} // namespace reluva::tilepuzzle
