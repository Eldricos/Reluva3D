// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/paganitzu/formats/picture_library.h"
#include "engines/paganitzu/render/painter.h"
#include "engines/paganitzu/render/reveal.h"
#include "engines/paganitzu/ui/console.h"

#include <cstdint>
#include <random>
#include <string_view>

namespace reluva::paganitzu {

/**
 * What the parts' title programs show things with: the screen,
 * a page beside it to make the next picture on, and the ways from one to
 * the other (docs/engines/paganitzu/systems/title.md#how-pictures-appear).
 */
class Scene {
public:
    /** The painter's is the screen the console shows. Both must outlive it. */
    Scene(Painter &screen, Console &console, uint32_t seed);

    Painter &screen() { return _screen; }
    Painter &page() { return _page; }
    Console &console() { return _console; }
    const Artwork &art() const { return _screen.art(); }
    std::mt19937 &random() { return _random; }

    /** A picture of one of the art's libraries (Artwork::find); an empty one, with a warning, when it isn't there. */
    Surface load(const PictureLibrary &library, std::string_view name) const;
    /**
     * A picture put on the screen. The original's library only knows whole
     * bytes, so one at 43 is put at 40, and on CGA, with two bits to a pixel,
     * one at 102 at 100.
     */
    ///@{
    void put(const Surface &picture, Point at);
    /** @param milliseconds How long it takes; 0 for as long as on the PCs the game was made for, about. */
    void appear(Reveal way, const Surface &picture, Point at, int grain = kGrain, int milliseconds = 0);
    ///@}
    /** A part of the page dissolves onto the screen. */
    void showPage(Rect part, Point at, int grain = kGrain);
    /** Shows the page, and what was on the screen is on the page. */
    void turnPage();

    /** Every colour black at once, so that what's drawn next isn't seen. */
    void darken();
    /** From the screen's own colours to black and back, a tick to a step; nothing on CGA, whose colours stay. */
    ///@{
    void fadeOut();
    void fadeIn();
    ///@}
    /** Blackens every fifth line, and then the ones beside them, a tick at a time: CGA's fading out. */
    void wipe();
    /** Fades out, and starts on an empty screen. */
    void startAnew();

    /** As long as the program's waits of so many seconds. */
    static int ticksIn(int seconds);
    void wait(int seconds);

private:
    static constexpr int kGrain = 8;
    static constexpr int kCgaByte = 4; // pixels

    /** Where the original's library starts a picture it's asked to draw there: at a whole byte. */
    Point placeOf(Reveal way, const Surface &picture, Point at) const;

    Painter &_screen;
    Console &_console;
    Painter _page;
    std::mt19937 _random;
};

} // namespace reluva::paganitzu
