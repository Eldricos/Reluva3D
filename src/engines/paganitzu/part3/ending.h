// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/part3/teller.h"

#include <array>
#include <cstddef>
#include <cstdint>

namespace reluva::paganitzu::part3 {

/**
 * What the player sees once Part 3 is won, but for the last fight, which is
 * Battle's (docs/engines/paganitzu/systems/ending.md#part-3s). The scene
 * must outlive it.
 */
class Ending : private Teller {
public:
    explicit Ending(Scene &scene) : Teller(scene) {}

    void play();

private:
    void skullSendsAl();
    void throughTime();
    void mariaComes();
    void mariaSpeaks();
    void toTheHut();
    void devascoSpeaks();
    void alLives();
    void plans();
    void theWeek();
    void atNight();
    void backInTime();
    /** After the fight: "The End", and three pages that each wait for a key. */
    void theEnd();

    /** Al, seen from behind, comes in from the left before the page's picture, to the last place left of `end`. */
    void alWalksIn(int end);
    /** A message that comes and goes for ten seconds. */
    void silence(const MessageLine &line, Rect area);
    /** The next text, above a strip of the hut, once the last has been there for so many seconds. */
    void nextPlan(int message, int seconds);
    void waitTillRead(int seconds);

    /** By the fire: it burns and the river sparkles for so many seconds, perhaps with `line` blinking. */
    void sit(int seconds, const MessageLine *line = nullptr);
    void speakByFire(int message, int seconds, bool goesAtOnce = false);

    Surface _al;
    Surface _alsMask;
    Surface _strip;
    std::array<Surface, 2> _fire;
    std::array<Surface, 2> _river; // dark, and sparkling
    uint64_t _shownAt = 0;         // the tick that the last plan came at
    size_t _flame = 0;
    int _sparkle = 0;
};

} // namespace reluva::paganitzu::part3
