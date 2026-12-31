// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/pages/viewers.h"

#include "common/fs.h"
#include "common/system.h"
#include "engines/tgb/interface/painter.h"
#include "engines/tgb/scene/placement.h"

#include <algorithm>

namespace reluva::tgb {

namespace {

// The original shows all of a room, stretched a little over its window.
const Camera kCamera{{0, 0}, {float(kRoomWidth), float(kRoomHeight)}};
const Rect kWindow(0, 0, kRoomWindowWidth, kRoomWindowHeight);

Placement placementOf(const Sprite &sprite) {
    return {{sprite.x, sprite.y}, {sprite.width, sprite.height}, sprite.rotation, sprite.flipX, sprite.flipY};
}

// Two sprites cover all of a room, both hidden until the game's scripts
// show them: the flashlight's darkness, and one with no light at all.
bool isDarkness(const Sprite &sprite) {
    return fs::toLower(sprite.imageMap) == "darknessimagemap";
}

} // namespace

RoomPage::RoomPage(const GameData &game) : _game(game), _names(roomNames(game.folder)) {
}

void RoomPage::select(size_t index) {
    _current = index;
    _error.clear();
    if (Error err = _room.read(_game.folder, _names[index]))
        _error = err.message;
    render();
}

void RoomPage::handleKey(uint32_t key) {
    if (key == 'd')
        _dark = !_dark;
    else if (key == 'o')
        _outlines = !_outlines;
    else
        return;
    render();
}

void RoomPage::render() {
    _picture.create(kRoomWindowWidth, kRoomWindowHeight, PixelFormat::kRGBA32);
    Painter painter(_picture);
    _missing = 0;
    for (const Sprite &sprite : _room.sprites) {
        if (!sprite.visible && !(_dark && isDarkness(sprite)))
            continue;
        image::Image picture;
        if (_game.picture(sprite.picture, picture))
            _missing++;
        else
            painter.quad(picture, Rect(0, 0, picture.w, picture.h), kCamera.toScreen(kWindow, placementOf(sprite)),
                         {255, 255, 255, 255});
    }
    if (!_outlines)
        return;
    const std::vector<Sprite::Point> whole = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (const Sprite &sprite : _room.sprites) {
        if (sprite.kind != "clutter")
            continue;
        const Placement placement = placementOf(sprite);
        const std::vector<Sprite::Point> &corners = sprite.outline.empty() ? whole : sprite.outline;
        const auto corner = [&](size_t n) {
            const Sprite::Point own = corners[n % corners.size()];
            return kCamera.toScreen(kWindow, placement.toRoom({own.x, own.y}));
        };
        for (size_t n = 0; n < corners.size(); n++) {
            const Spot from = corner(n);
            const Spot to = corner(n + 1);
            drawLine(_picture, from.x, from.y, to.x, to.y, {255, 230, 60});
        }
    }
}

void RoomPage::draw(Surface &screen) {
    std::string heading = std::to_string(_current + 1) + "/" + std::to_string(count()) + "  " + _names[_current];
    if (_error.empty())
        heading += "  " + std::to_string(_room.sprites.size()) + " sprites";
    else
        heading += ": " + _error;
    if (_missing)
        heading += ", " + std::to_string(_missing) + " without a picture";
    drawHeading(screen, heading);
    const int left = (screen.w - _picture.w) / 2;
    for (int y = 0; y < _picture.h; y++)
        for (int x = 0; x < _picture.w; x++)
            std::copy_n(_picture.row(y) + ptrdiff_t(x) * 4, 3,
                        screen.row(kHeadingHeight + y) + ptrdiff_t(left + x) * 4);
    drawKeys(screen, "Left/Right: room  D: darkness  O: what can be on the list");
}

} // namespace reluva::tgb
