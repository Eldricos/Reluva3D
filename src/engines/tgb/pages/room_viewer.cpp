// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/pages/viewers.h"

#include "common/fs.h"
#include "common/maths.h"
#include "common/system.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace reluva::tgb {

namespace {

constexpr float kPi = 3.14159265358979f;

// How many pixels a room's unit is across: the original stretches the room
// over its window. It's 1 down.
constexpr float kAcross = float(kRoomWindowWidth) / float(kRoomWidth);

// A place in the room, in its units, to where it's drawn, in pixels.
Sprite::Point toWindow(Sprite::Point at) {
    return {at.x * kAcross + float(kRoomWindowWidth) / 2, at.y + float(kRoomWindowHeight) / 2};
}

// A room's units to the sprite's own: 0 to 1 across it and down it.
class SpriteSpace {
public:
    explicit SpriteSpace(const Sprite &sprite)
        : _sprite(sprite), _cos(maths::cos(sprite.rotation * kPi / 180)),
          _sin(maths::sin(sprite.rotation * kPi / 180)) {}

    Sprite::Point toSprite(float x, float y) const {
        const float dx = x - _sprite.x;
        const float dy = y - _sprite.y;
        const float across = (dx * _cos + dy * _sin) / _sprite.width + 0.5f;
        const float down = (dy * _cos - dx * _sin) / _sprite.height + 0.5f;
        return {_sprite.flipX ? 1 - across : across, _sprite.flipY ? 1 - down : down};
    }
    // From -1 to 1 across it, as outlines are.
    Sprite::Point toRoom(Sprite::Point at) const {
        const float dx = at.x * _sprite.width / 2;
        const float dy = at.y * _sprite.height / 2;
        return {_sprite.x + dx * _cos - dy * _sin, _sprite.y + dx * _sin + dy * _cos};
    }
    // How far from its middle it reaches.
    float reachX() const { return (std::abs(_sprite.width * _cos) + std::abs(_sprite.height * _sin)) / 2; }
    float reachY() const { return (std::abs(_sprite.width * _sin) + std::abs(_sprite.height * _cos)) / 2; }

private:
    const Sprite &_sprite;
    float _cos;
    float _sin;
};

// The picture's colour at a place in it, in pixels, between the four around it.
std::array<float, 4> sample(const image::Image &picture, float x, float y) {
    const float left = std::floor(x - 0.5f);
    const float top = std::floor(y - 0.5f);
    const float partX = x - 0.5f - left;
    const float partY = y - 0.5f - top;
    std::array<float, 4> color{};
    for (int n = 0; n < 4; n++) {
        const int column = std::clamp(int(left) + n % 2, 0, picture.w - 1);
        const int row = std::clamp(int(top) + n / 2, 0, picture.h - 1);
        const float weight = (n % 2 ? partX : 1 - partX) * (n / 2 ? partY : 1 - partY);
        for (size_t k = 0; k < 4; k++)
            color[k] += float(picture.pixel(column, row)[k]) * weight;
    }
    return color;
}

void drawSprite(Surface &screen, const Sprite &sprite, const image::Image &picture) {
    if (sprite.width <= 0 || sprite.height <= 0 || picture.w < 1 || picture.h < 1)
        return;
    const SpriteSpace space(sprite);
    const Sprite::Point from = toWindow({sprite.x - space.reachX(), sprite.y - space.reachY()});
    const Sprite::Point to = toWindow({sprite.x + space.reachX(), sprite.y + space.reachY()});
    const int left = std::max(0, int(std::floor(from.x)));
    const int right = std::min(screen.w, int(std::ceil(to.x)));
    const int top = std::max(0, int(std::floor(from.y)));
    const int bottom = std::min(screen.h, int(std::ceil(to.y)));
    for (int y = top; y < bottom; y++)
        for (int x = left; x < right; x++) {
            const Sprite::Point at = space.toSprite((float(x) + 0.5f - float(screen.w) / 2) / kAcross,
                                                    float(y) + 0.5f - float(screen.h) / 2);
            if (at.x < 0 || at.x >= 1 || at.y < 0 || at.y >= 1)
                continue;
            const std::array<float, 4> color = sample(picture, at.x * float(picture.w), at.y * float(picture.h));
            const float part = color[3] / 255;
            uint8_t *pixel = screen.row(y) + ptrdiff_t(x) * 4;
            for (size_t k = 0; k < 3; k++)
                pixel[k] = uint8_t(color[k] * part + float(pixel[k]) * (1 - part) + 0.5f);
        }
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
    _missing = 0;
    for (const Sprite &sprite : _room.sprites) {
        if (!sprite.visible && !(_dark && isDarkness(sprite)))
            continue;
        image::Image picture;
        if (_game.picture(sprite.picture, picture))
            _missing++;
        else
            drawSprite(_picture, sprite, picture);
    }
    if (!_outlines)
        return;
    const std::vector<Sprite::Point> whole = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
    for (const Sprite &sprite : _room.sprites) {
        if (sprite.kind != "clutter")
            continue;
        const SpriteSpace space(sprite);
        const std::vector<Sprite::Point> &corners = sprite.outline.empty() ? whole : sprite.outline;
        for (size_t n = 0; n < corners.size(); n++) {
            const Sprite::Point from = toWindow(space.toRoom(corners[n]));
            const Sprite::Point to = toWindow(space.toRoom(corners[(n + 1) % corners.size()]));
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
