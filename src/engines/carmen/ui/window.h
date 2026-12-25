// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/carmen/formats/font.h"
#include "engines/carmen/render/canvas.h"
#include "graphics/draw.h"

#include <string>

namespace reluva::carmen {

/** `area` with each side so much further out. */
inline Rect grown(const Rect &area, int across, int down) {
    return {area.left - across, area.top - down, area.right + across, area.bottom + down};
}

/** What a window's frame is like: how wide, with the black line round it, and at the bottom, and whether it has a shadow. */
struct WindowFrame {
    int side = 4;
    int foot = 4;
    bool shadow = true;
};

/**
 * One of the game's windows: black, in a white frame, over whatever was
 * there, which is back when this goes.
 */
class Window {
public:
    /** @param inside What's inside the frame. */
    Window(Canvas &canvas, const Rect &inside, const WindowFrame &frame = {});
    ~Window() { _canvas.copy(_under, _outside); }
    Window(const Window &) = delete;
    Window &operator=(const Window &) = delete;

private:
    Canvas &_canvas;
    Canvas _under;
    Rect _outside;
};

/** Draws one of a window's buttons, pressed or not. */
void drawButton(Canvas &canvas, const Font &font, const Rect &area, const std::string &label, bool pressed);

} // namespace reluva::carmen
