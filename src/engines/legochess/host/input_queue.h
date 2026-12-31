// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/events.h"

#include <cstdint>
#include <deque>
#include <set>
#include <utility>
#include <vector>

namespace reluva::legochess {

/**
 * The player's input on its way to the program, which only looks at what's
 * held now and then, mostly once a frame: a press and its release given
 * between two looks would be missed. So a button or a key changes at most
 * once a frame, or, where the program waits without showing any, once in
 * kWaitMs.
 */
class InputQueue {
public:
    void push(const Event &event) { _events.push_back(event); }

    /** How long a change is left for the program to see where it shows no frames, in milliseconds. */
    static constexpr uint32_t kWaitMs = 100;
    /**
     * How often it looks for messages without showing a frame before it's
     * waiting: it also looks a few times in the middle of each frame,
     * which on a slow computer takes longer than kWaitMs.
     */
    static constexpr int kWaitLooks = 100;

    /** What the program is given as it has shown a frame, in order; the rest waits. */
    std::vector<Event> takeAtFrame(uint32_t ms);
    /** What it's given as it looks for a message and finds none: nothing until it's waiting, the last change seen. */
    std::vector<Event> takeWhenIdle(uint32_t ms);
    /**
     * Lets go of every button and key held, once what's queued has been
     * given: for when their releases won't come.
     */
    void releaseAll();

private:
    // What can be given together, off the queue.
    std::vector<Event> take(uint32_t ms);
    // Follows an event into what's held.
    void track(const Event &event);

    std::deque<Event> _events;
    uint32_t _changed = 0;    // when a button or key last changed, by the program's clock
    int _looks = 0;           // for messages, since the last frame
    std::set<uint32_t> _keys; // held, as of the events taken
    std::set<MouseButton> _buttons;
    int _x = 0;
    int _y = 0;
};

} // namespace reluva::legochess
