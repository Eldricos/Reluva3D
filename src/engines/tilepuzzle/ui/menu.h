// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "engines/tilepuzzle/render/art.h"
#include "engines/tilepuzzle/ui/screen.h"
#include "graphics/draw.h"

#include <algorithm>

namespace reluva::tilepuzzle {

/** A list with one row picked, by the controls or the mouse; its screen draws the rows. */
class Menu {
public:
    /** A list with room in `area` for as many rows as fit. */
    Menu(const Rect &area, int rowHeight) : _area(area), _rowHeight(rowHeight) {}
    /** The row picked, and how many there are. */
    ///@{
    int picked() const { return _picked; }
    void setCount(int count) { _count = count; }
    ///@}
    /** Picks a row, and scrolls to it. */
    void pick(int row) {
        _picked = std::clamp(row, 0, std::max(0, _count - 1));
        // With no room left below the last, where there are more above.
        _first = std::clamp(_first, std::max(0, _picked - rows() + 1), std::min(_picked, std::max(0, _count - rows())));
    }
    /** Moves the list under what's picked. */
    void scroll(int by) { _first = std::clamp(_first + by, 0, std::max(0, _count - rows())); }
    /** The rows in view, up to the one before last(), and where one is drawn. */
    ///@{
    int first() const { return _first; }
    int last() const { return std::min(_count, _first + rows()); }
    Rect row(int i) const {
        const int top = _area.top + (i - _first) * _rowHeight;
        return {_area.left, top, _area.right, top + _rowHeight};
    }
    ///@}
    /** The row under the mouse; -1 for none. */
    int at(int x, int y) const {
        for (int i = _first; i < last(); ++i)
            if (row(i).contains(x, y))
                return i;
        return -1;
    }
    /** Takes the mouse; whether it chose the row picked. */
    bool event(const Event &ev) {
        if (ev.type == EventType::kMouseWheel)
            scroll(-ev.wheelY);
        const bool click = ev.type == EventType::kMouseDown && ev.button == MouseButton::kLeft;
        if (!click && ev.type != EventType::kMouseMove)
            return false;
        const int row = at(ev.mouseX, ev.mouseY);
        if (row >= 0)
            _picked = row;
        return click && row >= 0;
    }
    /** Takes the controls, which pick but don't choose. */
    void update(Context &ctx, const Controls &controls) {
        const int by = stepY(controls.repeated());
        if (by == 0 || _count == 0)
            return;
        pick((_picked + by + _count) % _count);
        ctx.sounds.tick();
    }
    /** Beside a list that's too long, shows which part of it is on the screen. */
    void drawBar(Surface &out) const {
        if (_count <= rows())
            return;
        const int height = rows() * _rowHeight;
        const int top = height * _first / _count;
        const int bottom = height * last() / _count;
        draw::fillRect(out, _area.right + 2, _area.top, 3, height, ega::kDarkGrey);
        draw::fillRect(out, _area.right + 2, _area.top + top, 3, bottom - top, ega::kLightCyan);
    }

private:
    int rows() const { return _area.height() / _rowHeight; }

    Rect _area;
    int _rowHeight;
    int _count = 0;
    int _picked = 0;
    int _first = 0;
};

} // namespace reluva::tilepuzzle
