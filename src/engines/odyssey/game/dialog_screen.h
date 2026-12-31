// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The conversation's screen, dialog.gui (docs/engines/odyssey/games/kotor/
// systems/conversations.md#the-screen): black bars above and below the
// area, the line said, and the replies the player may give.

#include "engines/odyssey/formats/gui.h"

#include "common/events.h"
#include "common/types.h"

#include <array>
#include <string>
#include <vector>

namespace reluva::odyssey {

class GUIPainter;
namespace kotor {
class Resources;
}

/** What an event did to the screen. */
enum class DialogResult {
    kNone,
    kSkip,   ///< The line is to end now
    kChosen, ///< A reply was given: chosen() says which
};

/** The conversation's screen over the area. */
class DialogScreen {
public:
    /** Reads its layout. */
    Error open(const kotor::Resources &resources, GUIPainter &painter, int width, int height);

    /** A new line: `text` shown in the bottom bar, its `replies` held back until showReplies(). */
    void setLine(std::string text, std::vector<std::string> replies);
    /** Moves the line to the top bar and lists the replies under it, the first highlighted. */
    void showReplies();
    bool showingReplies() const { return _showingReplies; }

    /**
     * Takes a pointer's or key's event. While the replies show, a click
     * on one or its number's key gives it, and the pointer over one
     * highlights it; before, a click or a key ends the line.
     */
    DialogResult event(const Event &ev);
    /** The reply given, by its place in setLine()'s; -1 before one is. */
    int chosen() const { return _chosen; }
    /** The reply highlighted, or -1. */
    int highlighted() const { return _highlighted; }

    /** Draws the bars, the line and the replies into `overlay`. */
    void draw(Surface &overlay) const;

    /** The area's height between the bars: 3/7 of the width, as 0x6a5a68 makes it. */
    int viewHeight() const;
    /** The top bar's height, and the bottom one's. */
    int barHeight() const;
    /** Where the panel goes: the layout's left from each side, at the bottom bar's top, 100 high (0x6a5a9c). */
    GUIExtent panel() const;
    /** The reply at (x, y), or -1. */
    int replyAt(int x, int y) const;

private:
    // Each reply's first row from the panel's top, and one past the last's.
    std::vector<int> replyRows() const;

    GUIPainter *_painter = nullptr;
    GUILayout _layout;
    int _width = 0;
    int _height = 0;
    std::string _text;
    std::vector<std::string> _replies;
    bool _showingReplies = false;
    int _highlighted = -1;
    int _chosen = -1;
};

} // namespace reluva::odyssey
