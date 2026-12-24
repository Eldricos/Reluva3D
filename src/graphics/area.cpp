// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/area.h"

#include <algorithm>
#include <utility>

namespace reluva {

Area::Area(const Rect &r) {
    if (!r.isEmpty())
        _rects.push_back(r);
}

Rect Area::bounds() const {
    if (_rects.empty())
        return {};
    Rect all = _rects.front();
    for (const Rect &r : _rects) {
        all.left = std::min(all.left, r.left);
        all.top = std::min(all.top, r.top);
        all.right = std::max(all.right, r.right);
        all.bottom = std::max(all.bottom, r.bottom);
    }
    return all;
}

bool Area::contains(int x, int y) const {
    return std::ranges::any_of(_rects, [&](const Rect &r) { return r.contains(x, y); });
}

bool Area::intersects(const Rect &r) const {
    return !r.isEmpty() && std::ranges::any_of(_rects, [&](const Rect &own) { return own.intersects(r); });
}

void Area::add(const Rect &r) {
    if (r.isEmpty())
        return;
    subtract(r);
    _rects.push_back(r);
}

void Area::add(const Area &a) {
    if (&a == this)
        return;
    for (const Rect &r : a._rects)
        add(r);
}

void Area::subtract(const Rect &r) {
    if (r.isEmpty())
        return;
    std::vector<Rect> left;
    for (const Rect &own : _rects) {
        if (!own.intersects(r)) {
            left.push_back(own);
            continue;
        }
        // What's above, below, and on both sides between them.
        const int top = std::max(own.top, r.top);
        const int bottom = std::min(own.bottom, r.bottom);
        for (const Rect &piece :
             {Rect(own.left, own.top, own.right, top), Rect(own.left, bottom, own.right, own.bottom),
              Rect(own.left, top, r.left, bottom), Rect(r.right, top, own.right, bottom)})
            if (!piece.isEmpty())
                left.push_back(piece);
    }
    _rects = std::move(left);
}

void Area::subtract(const Area &a) {
    if (&a == this) {
        _rects.clear();
        return;
    }
    for (const Rect &r : a._rects)
        subtract(r);
}

void Area::clip(const Rect &r) {
    for (Rect &own : _rects)
        own.clip(r);
    std::erase_if(_rects, [](const Rect &own) { return own.isEmpty(); });
}

void Area::clip(const Area &a) {
    std::vector<Rect> both;
    for (const Rect &own : _rects)
        for (Rect r : a._rects)
            if (r.clip(own); !r.isEmpty())
                both.push_back(r);
    _rects = std::move(both);
}

void Area::translate(int dx, int dy) {
    for (Rect &r : _rects)
        r.translate(dx, dy);
}

} // namespace reluva
