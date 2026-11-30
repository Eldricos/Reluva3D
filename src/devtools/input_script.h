// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "image/image.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::tools {

/**
 * A player's input as steps, each begun when the last is done, some
 * waiting on what the screen shows: one script drives both a game run by
 * its engine (`engine-shot`) and the original program it's set beside
 * (`host`), whose screens put things at different times and places.
 *
 * One step a line; `#` starts a comment. Coordinates are the screen's, or
 * `@`, the place `find` last found, with an offset (`@+12`, `@-5`); a lone
 * `@` after a click or a move is that place:
 *
 *     wait 2000                         two seconds on
 *     at 65000                          once the clock reads 65000 ms
 *     until pixel 300 292 156 150 90 [tolerance]
 *     until image ok.png 256 284 [tolerance]
 *     find ship.png [x0 y0 x1 y1] [tolerance]
 *     move x y
 *     click [x y]     rclick [x y]     down [x y]     up [x y]
 *     drag x0 y0 x1 y1
 *     key escape                        a letter, a digit, or a name
 *     pointer relative|absolute         how the pointer is moved
 *     home                              the pointer to the top left corner
 *     timeout 60000                     how long a wait may last
 *     whenever pixel x y r g b [tolerance] click x y
 *                                       from then on, whenever it shows
 *
 * A wait on the screen fails once it has lasted the timeout (two minutes
 * unless set); the run should stop there, naming the line. A `whenever`
 * rule stands from its line on, between the steps, for what comes at no
 * set time (a mission's objectives box): looked at with each frame while
 * nothing else is under way, and done at most once a second.
 */
class InputScript {
public:
    /** What to give the program. */
    struct Action {
        enum class Kind { kMove, kDown, kUp, kKey, kKeyUp } kind = Kind::kMove;
        int x = 0; // kMove: where the pointer ends up
        int y = 0;
        int dx = 0; // kMove with the pointer relative: how far it moves, in pixels
        int dy = 0;
        bool relative = false;
        int button = 0;  // kDown, kUp: 0 left, 1 right
        std::string key; // kKey, kKeyUp: "escape", "space", "a", ...
    };
    /** Reads a picture `until image` or `find` names. */
    using ImageLoader = std::function<Error(const std::string &name, image::Image &out)>;

    /**
     * Reads the script, and the pictures it names through `load`.
     * @return a failure naming the line that isn't understood or whose
     *         picture can't be read
     */
    Error parse(std::string_view text, const ImageLoader &load);
    /** Reads a script's file, the pictures it names from beside it. */
    Error readFile(const std::filesystem::path &path);

    /**
     * The most a relative move may go between frames, in pixels; longer
     * moves are given in pieces, `pieceMs` apart.
     */
    void setMotionStep(int x, int y, uint64_t pieceMs) {
        _stepX = x;
        _stepY = y;
        _pieceMs = pieceMs;
    }

    /**
     * Goes on at `ms` on the program's clock, `screen` what it shows now
     * (or null when no frame is to hand), and gives what's due.
     */
    std::vector<Action> step(uint64_t ms, const image::Image *screen);

    /**
     * Whether it wants the screen at `ms`: the step in hand waits on it, or
     * a standing rule is due a look (each quarter second). A run may skip
     * drawing otherwise.
     */
    bool watching(uint64_t ms) const;
    bool done() const { return _line >= _steps.size() && _pending.empty(); }
    /** Why it stopped short; empty while it hasn't. */
    const std::string &failure() const { return _failure; }
    /** What it has done, a line at a time, for the run's log. */
    std::vector<std::string> takeLog() { return std::exchange(_log, {}); }

    /** Where `pattern` (its transparent texels left out) matches `screen` best within the box, or none within `tolerance`. */
    static bool find(const image::Image &screen, const image::Image &pattern, int x0, int y0, int x1, int y1,
                     int tolerance, int &foundX, int &foundY);
    /** Whether `pattern` matches `screen` with its top left at (x, y), within `tolerance` a channel on average. */
    static bool matches(const image::Image &screen, const image::Image &pattern, int x, int y, int tolerance);

private:
    struct Coordinate {
        int value = 0;
        bool found = false; // `@`, plus value
    };
    struct Step {
        enum class Kind {
            kWait,
            kAt,
            kUntilPixel,
            kUntilImage,
            kFind,
            kMove,
            kClick,
            kRightClick,
            kDown,
            kUp,
            kDrag,
            kKey,
            kPointer,
            kWhenever,
            kHome,
            kTimeout
        } kind = Kind::kWait;
        int line = 0;
        std::vector<Coordinate> at; // the coordinates given, in order
        uint64_t ms = 0;
        int r = 0;
        int g = 0;
        int b = 0;
        int tolerance = 12;
        std::string image;
        std::string key;
        bool relative = false;
        bool hasBox = false;
    };
    struct Due {
        uint64_t at = 0;
        Action action;
    };

    struct Rule {
        int x = 0;
        int y = 0;
        int r = 0;
        int g = 0;
        int b = 0;
        int tolerance = 12;
        int clickX = 0;
        int clickY = 0;
        uint64_t lastAt = 0;
        bool done = false;
    };
    int resolve(const Coordinate &c, bool x) const;
    void moveTo(uint64_t ms, int x, int y);
    void begin(uint64_t ms);

    std::vector<Step> _steps;
    std::vector<Rule> _rules; // standing, once their line is reached
    uint64_t _rulesLookedAt = 0;
    std::map<std::string, image::Image> _images;
    size_t _line = 0;
    bool _begun = false;
    uint64_t _startedAt = 0;
    uint64_t _readyAt = 0; // the pending actions' last, and a little after
    std::vector<Due> _pending;
    std::vector<std::string> _log;
    std::string _failure;
    uint64_t _timeout = 120000;
    bool _relative = false;
    int _pointerX = 0;
    int _pointerY = 0;
    int _foundX = 0;
    int _foundY = 0;
    int _stepX = 150;
    int _stepY = 110;
    uint64_t _pieceMs = 50;
};

} // namespace reluva::tools
