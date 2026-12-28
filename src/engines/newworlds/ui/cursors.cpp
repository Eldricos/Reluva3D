// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/ui/cursors.h"

#include "engines/newworlds/formats/cat_archive.h"

#include <algorithm>
#include <cstring>

namespace reluva::newworlds {

namespace {

// The theme's cursor slots (0x659a28: resource ids, glblgui.cat) and their
// hotspots (0x849dc0, filled at 0x524390), in CursorKind's order.
struct Slot {
    const char *file;
    int hotX;
    int hotY;
};
constexpr Slot kSlots[15] = {
    {"point", 0, 0},  {"attack", 0, 0},  {"move", 0, 0},     {"build", 0, 0},   {"protect", 0, 0},
    {"dem", 0, 0},    {"pers", 0, 0},    {"select", 15, 15}, {"nopoint", 4, 7}, {"noattack", 15, 15},
    {"nomove", 0, 0}, {"nobuild", 0, 0}, {"scan2", 0, 0},    {"nodem", 0, 0},   {"nopers", 0, 0},
};

} // namespace

bool GameCursors::load(const Archives &archives) {
    _loaded = false;
    for (size_t i = 0; i < _pictures.size(); ++i) {
        Picture &p = _pictures[i];
        p = Picture{};
        p.hotX = kSlots[i].hotX, p.hotY = kSlots[i].hotY;
        const std::string name = std::string("lbp/gui/") + kSlots[i].file + ".lbp";
        for (const auto &a : archives)
            if (const CatEntry *e = a->find(name)) {
                std::vector<uint8_t> data;
                if (!a->read(*e, data) && !decodeTexture(data, p.image))
                    _loaded = _loaded || i == 0;
                else
                    p.image = Texture{};
                break;
            }
        const Texture &t = p.image;
        if (t.rgba.empty())
            continue;
        p.cursor = Cursor{t.width, t.height, p.hotX, p.hotY, t.rgba};
        for (size_t at = 3; at < p.cursor.rgba.size(); at += 4)
            p.cursor.rgba[at] = p.cursor.rgba[at] ? 255 : 0;
    }
    return _loaded;
}

const Cursor &GameCursors::cursor(CursorKind kind) const {
    const Picture &p = _pictures[size_t(kind)];
    return p.cursor.empty() ? _pictures[0].cursor : p.cursor;
}

void GameCursors::draw(Surface &s, int x, int y, CursorKind kind) {
    _savedW = _savedH = 0;
    Picture *p = &_pictures[size_t(kind)];
    if (p->image.rgba.empty())
        p = &_pictures[0];
    const Texture &t = p->image;
    if (t.rgba.empty() || s.format != PixelFormat::kRGBA32)
        return;
    const int x0 = std::max(0, x - p->hotX);
    const int y0 = std::max(0, y - p->hotY);
    const int x1 = std::min(s.w, x - p->hotX + t.width);
    const int y1 = std::min(s.h, y - p->hotY + t.height);
    if (x1 <= x0 || y1 <= y0)
        return;
    _savedX = x0, _savedY = y0, _savedW = x1 - x0, _savedH = y1 - y0;
    _saved.resize(size_t(_savedW) * size_t(_savedH) * 4);
    for (int yy = y0; yy < y1; ++yy) {
        uint8_t *row = s.row(yy) + x0 * 4;
        std::memcpy(_saved.data() + size_t(yy - y0) * size_t(_savedW) * 4, row, size_t(_savedW) * 4);
        const uint8_t *src =
            t.rgba.data() + (size_t(yy - (y - p->hotY)) * size_t(t.width) + size_t(x0 - (x - p->hotX))) * 4;
        for (int xx = x0; xx < x1; ++xx, src += 4, row += 4)
            if (src[3])
                row[0] = src[0], row[1] = src[1], row[2] = src[2];
    }
}

void GameCursors::restore(Surface &s) {
    if (_savedW <= 0 || _savedH <= 0 || _savedX + _savedW > s.w || _savedY + _savedH > s.h)
        return;
    for (int yy = 0; yy < _savedH; ++yy)
        std::memcpy(s.row(_savedY + yy) + _savedX * 4, _saved.data() + size_t(yy) * size_t(_savedW) * 4,
                    size_t(_savedW) * 4);
    _savedW = _savedH = 0;
}

} // namespace reluva::newworlds
