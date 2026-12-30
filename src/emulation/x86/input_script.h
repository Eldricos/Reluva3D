// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::x86 {

class Win32Process;

/**
 * Input given to a hosted program by a script, for runs no one plays
 * (docs/common/x86/windows.md#input-by-a-script): keys, the pointer and
 * clicks, each after waiting for a time on the program's clock, for frames
 * shown or for a file opened, one step after another. A step a line, or
 * steps parted by `;`, `#` beginning a comment:
 *
 *     size 1600x1200      coordinates from here on are of a picture this
 *                         size, stretched over the window's client area
 *                         (else they are the client area's pixels)
 *     wait 2.5            seconds on the program's clock
 *     frames 30           frames shown (framePresented)
 *     file STL12S.dsl     a file whose path ends so (in any case) opened
 *                         since the last `file` step was done, or the start
 *     key esc [0.1]       pressed, held so long (a tenth of a second), let go
 *     hold f              pressed, and left down through the steps after
 *     release f           let go
 *     move 800,600        the pointer moved there
 *     click 800,600 [0.1] moved there, the left button pressed, held, let go
 *     mark menu           told of (taken), and nothing else
 *     stop                the script asks for the run to stop (stopped)
 *
 * A key is a letter or digit, or esc, enter, space, tab, backspace, up,
 * down, left, right, or f1 to f12. A wait begins when the step before it
 * is done; a file's name is the rest of its line.
 */
class InputScript {
public:
    /** Reads a script; on a line it can't read, fails naming it. */
    static Error parse(std::string_view text, InputScript &out);

    /**
     * Takes the steps due, and those after them that are, by the
     * program's clock `nowMs`; from the thread running the program,
     * between instructions (Win32Process::onSlice, idleTick).
     */
    void tick(Win32Process &process, uint64_t nowMs);
    /** A frame was shown. */
    void framePresented();
    /** The program opened a file, by the path it gave. */
    void fileOpened(const std::string &path);

    /** Whether a `stop` was reached. */
    bool stopped() const;
    /** The steps taken, of steps(). */
    size_t taken() const;
    size_t steps() const { return _steps.size(); }
    /** Told of each step as it's done: when, by the program's clock, and the step as written. */
    std::function<void(uint64_t ms, const std::string &step)> onStep;
    /**
     * Told of each input as it's given, in the script's words and its
     * points (before `size` stretches them): `key f down`, `key f up`,
     * `move 800,600`, `button down`, `button up`. A run's record of what
     * it was given and when, for another to give the same.
     */
    std::function<void(const std::string &input)> onInput;
    /**
     * The window whose client area the script's points are in, and which
     * the size stretches over; unset, the program's first window still
     * there (Win32Process::mainWindow).
     */
    std::function<uint32_t()> window;

private:
    struct Step {
        enum class Kind {
            kSize,
            kWait,
            kFrames,
            kFile,
            kKey,
            kHold,
            kRelease,
            kMove,
            kClick,
            kMark,
            kStop
        } kind = Kind::kMark;
        std::string text; // as written
        double seconds = 0;
        uint64_t count = 0; // kFrames; kSize's width
        uint64_t height = 0;
        std::string name; // kFile's, lower case; a key's, as written
        uint32_t virtualKey = 0;
        uint32_t scanCode = 0;
        int x = 0;
        int y = 0;
    };
    std::vector<Step> _steps;
    mutable std::mutex _mutex;
    size_t _at = 0;
    // The step under way: when it began, and how far it's got.
    uint64_t _began = 0;
    bool _started = false;
    bool _pressed = false;
    uint64_t _frames = 0;
    // The files opened since the last `file` step was done, or the start.
    std::vector<std::string> _opened;
    bool _stopped = false;
    int _width = 0; // size's; 0: the client area's pixels
    int _height = 0;

    // Where (x, y) of the script is on the screen.
    void toScreen(Win32Process &process, int x, int y, int &sx, int &sy) const;
    // Goes on with the step under way; true once it's done.
    bool advance(Win32Process &process, Step &step, uint64_t nowMs);
};

} // namespace reluva::x86
