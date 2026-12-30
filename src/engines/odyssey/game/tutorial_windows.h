// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The tutorial windows shown in play, by tutorial.2da's rows
// (docs/engines/odyssey/games/kotor/systems/tutorials.md).

#include "common/events.h"
#include "common/types.h"
#include "engines/odyssey/formats/gui.h"
#include "engines/odyssey/gui/message_box.h"

#include <cstdint>
#include <string>
#include <vector>

namespace reluva::odyssey {

namespace kotor {
class Resources;
}
class GUIPainter;

/** The game's tutorial windows: each row shown once, the first asked for while none is up. */
class TutorialWindows {
public:
    /** Reads tutorial.2da and the confirm layout. */
    Error open(const kotor::Resources &resources, GUIPainter &painter, int width, int height);

    /** The Tutorial Popups option: off, none shows. */
    void setPopups(bool on) { _popups = on; }

    /**
     * Shows row `row`'s window if the option is on, the row has a message
     * and hasn't shown before; true if it did.
     */
    bool show(int row);

    bool isOpen() const { return _row >= 0; }

    /** Takes an event while it's open: its button shows the next message, or after the last closes it. */
    void event(const Event &ev);

    void draw(Surface &overlay) const { _box.draw(overlay); }

    /** The row shown and its message's index; -1 for none. */
    int row() const { return _row; }
    int message() const { return _message; }

    /** Which rows have shown, by row, kept for the game. */
    const std::vector<bool> &shownRows() const { return _shown; }
    void setShownRows(std::vector<bool> shown);

private:
    struct Row {
        std::vector<uint32_t> messages; ///< Message0 on, strrefs
        std::string icon;
    };
    void showMessage();
    std::string text(uint32_t strref) const;

    GUIPainter *_painter = nullptr;
    GUILayout _confirm;
    MessageBox _box;
    std::vector<Row> _rows;
    std::vector<bool> _shown;
    bool _popups = true;
    int _row = -1;
    int _message = 0;
};

} // namespace reluva::odyssey
