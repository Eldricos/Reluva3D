// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The hostess on the game's screen: where she stands, and what's behind
// her (docs/engines/wof/systems/screen.md).

#include "common/types.h"
#include "engines/wof/formats/pictures.h"
#include "graphics/draw.h"

#include <vector>

namespace reluva::wof {

/** Which of her pictures is which, in GIRL.DAT. */
enum HostessPose {
    kFrontAtRight,      // still, her arms down; kArmsAtRight's go over them
    kWalkLeft,          // two, one for each other step
    kTurnFromRight = 3, // four, by the row of the board
    kArmsAtRight = 7,   // two, of the arms alone: her hands together, and apart
    kFrontAtLeft = 9,   // as kFrontAtRight
    kWalkRight,         // two, one for each other step
    kTurnFromLeft = 12, // four, by the row of the board
    kArmsAtLeft = 16,   // two, as kArmsAtRight
    kStandAtRight = 18, // an arm out to the board
    kStandAtLeft = 19,
};

/** She and the part of the screen she walks in front of. */
class Hostess {
public:
    /** The rows, from the top, that she's in front of. */
    static constexpr int kRows = 100;
    /** Where she stands, in steps of 4 pixels: at the left of the board, and at its right. */
    ///@{
    static constexpr int kLeft = 2;
    static constexpr int kRight = 72;
    ///@}

    /** Takes GIRL.DAT's pictures, which must outlive her. */
    explicit Hostess(const std::vector<HostessPicture> &pictures) : _pictures(pictures) {}

    /** Takes the screen as what's behind her, then stands her in front of it on the side she's on. */
    void enter(Surface &screen);
    /** Takes a part of the screen, where she isn't, as what's behind her now. */
    void keepBehind(const Surface &screen, const Rect &part);

    /** Takes her off the screen, with anything else that's been drawn there, until she's next drawn. */
    void goAway(Surface &screen) const;

    /** Draws her with her left at `place`, in steps of 4 pixels, in place of where she was. */
    void draw(Surface &screen, HostessPose pose, int place);
    /** Draws her with an arm out to the board, on the side she's on. */
    void stand(Surface &screen);
    /** Draws her arms alone, over her as she faces the front. */
    void drawArms(Surface &screen, HostessPose pose);

    /** The place she last stopped at, kLeft at first. */
    ///@{
    int place() const { return _place; }
    void stopAt(int place) { _place = place; }
    ///@}

private:
    const std::vector<HostessPicture> &_pictures;
    Surface _behind;
    Rect _drawn; // where she is on the screen
    int _place = kLeft;
};

} // namespace reluva::wof
