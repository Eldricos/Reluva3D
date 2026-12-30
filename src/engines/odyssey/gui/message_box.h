// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The message box, the `confirm` layout fitted to its message
// (docs/engines/odyssey/games/kotor/systems/tutorials.md).

#include "common/events.h"
#include "common/types.h"
#include "engines/odyssey/formats/gui.h"

#include <functional>
#include <optional>
#include <string>

namespace reluva::odyssey {

/** Where a message box and its controls go. */
struct MessageBoxPlaces {
    GUIExtent panel;   ///< In the layout's 640 x 480
    GUIExtent message; ///< LB_MESSAGE's, from the panel's top left, as are the rest
    GUIExtent ok;
    GUIExtent cancel;  ///< 0 wide with one button
    GUIExtent icon;    ///< 0 wide with no icon
    int textWidth = 0; ///< The message's lines' width, within LB_MESSAGE
};

/**
 * Fits `confirm` to a message, as the program does (0x61d960): a line
 * taller at a time while the panel is 160 high or less, then 40 wider
 * at a time up to 440, then taller up to 280, until it all fits.
 *
 * @param lines how many lines of `lineHeight` the message takes at a
 *        width, in pixels
 */
Error placeMessageBox(const GUILayout &confirm, bool twoButtons, bool icon, int lineHeight,
                      const std::function<int(int width)> &lines, MessageBoxPlaces &out);

class GUIPainter;

/**
 * A message box over the window: the `confirm` layout fitted to its
 * message, 640 x 480 centred, with OK and, for a question, Cancel.
 */
class MessageBox {
public:
    /** What a click on it answered. */
    enum class Answer { kNone, kOK, kCancel };

    /** Draws with `painter` from `confirm`, both kept, in a window of width x height. */
    void setUp(const GUILayout &confirm, GUIPainter &painter, int width, int height);

    /**
     * Shows `text` with its OK button reading `ok`, and a Cancel reading
     * `cancel` when it isn't empty; with `icon`, the picture above it.
     */
    void show(std::string text, std::string ok, std::string cancel = {}, std::string icon = {});
    void close() { _shown = false; }
    bool shown() const { return _shown; }

    /** Takes a pointer's or key's event: Escape answers Cancel. */
    Answer event(const Event &ev);

    void draw(Surface &overlay) const;

    /** Where it and its controls go, in the window; none if it isn't shown or can't be placed. */
    std::optional<MessageBoxPlaces> places() const;

private:
    std::string buttonAt(int x, int y) const;

    const GUILayout *_confirm = nullptr;
    GUIPainter *_painter = nullptr;
    int _width = 0;
    int _height = 0;
    bool _shown = false;
    std::string _text;
    std::string _ok;
    std::string _cancel;
    std::string _icon;
    std::string _hovered;
    std::string _pressed;
};

} // namespace reluva::odyssey
