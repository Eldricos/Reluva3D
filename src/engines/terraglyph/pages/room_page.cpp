// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Rooms page: each room's background, with the objects it places
// showing their first animations.
//   Left/Right: previous/next room   PageUp/PageDown: 10 at a time
//   Home/End: first/last   [ ]: scroll a wide room   O: objects on or off
//   Space: play or hold the animations

#include "engines/terraglyph/formats/draw_order.h"
#include "engines/terraglyph/pages/pages.h"

#include "common/events.h"

#include <algorithm>
#include <cstdio>

namespace reluva::terraglyph {

namespace {

struct Placed {
    bool background = false;
    uint32_t object = 0;
    uint32_t animation = 0;
    int x = 0;
    int y = 0;
};

class RoomPage : public Page {
public:
    RoomPage(Surface &screen, GameData &data) : _screen(screen), _data(data) {}

    const char *name() const override { return "Rooms"; }
    size_t count() const override { return _data.art().rooms().size(); }

    void activate(uint64_t nowMs) override {
        _started = nowMs;
        load();
        draw(nowMs);
    }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        const int n = int(count());
        const int was = _room;
        switch (key) {
        case key::kRight:
            _room = std::min(n - 1, _room + 1);
            break;
        case key::kLeft:
            _room = std::max(0, _room - 1);
            break;
        case key::kPageDown:
            _room = std::min(n - 1, _room + 10);
            break;
        case key::kPageUp:
            _room = std::max(0, _room - 10);
            break;
        case key::kHome:
            _room = 0;
            break;
        case key::kEnd:
            _room = n - 1;
            break;
        case '[':
            _scroll = std::max(0, _scroll - kPageW / 4);
            break;
        case ']':
            _scroll = std::min(std::max(0, int(_background.width) - kPageW), _scroll + kPageW / 4);
            break;
        case 'o':
            _showObjects = !_showObjects;
            break;
        case key::kSpace:
            _playing = !_playing;
            _held = step(nowMs);
            _started = nowMs - _held * kStepMs;
            break;
        default:
            return;
        }
        if (_room != was) {
            _scroll = 0;
            load();
        }
        draw(nowMs);
    }

    void update(uint64_t nowMs) override {
        if (_playing && _showObjects && step(nowMs) != _drawnStep)
            draw(nowMs);
    }

    std::string title() const override { return _title; }

private:
    size_t step(uint64_t nowMs) const { return _playing ? size_t((nowMs - _started) / kStepMs) : _held; }

    void load() {
        _placed.clear();
        _missing = 0;
        _error.clear();
        _background = {};
        ArtRoom room;
        if (Error err = _data.art().readRoom(size_t(_room), room); err || (err = room.backgroundFrame(_background))) {
            _error = err.message;
            return;
        }
        _width = room.width;
        _height = room.height;
        _objectCount = room.placements.size();
        const std::string name = _data.art().nameOf(ArtKind::kRoom, uint32_t(_room));
        for (size_t i : drawOrder(name, room.placements, _data.objects())) {
            if (i == kBackgroundPicture) {
                _placed.push_back({true});
                continue;
            }
            const ArtPlacement &p = room.placements[i];
            Placed placed{false, 0, 0, p.x, p.y};
            if (_data.findAnimation(p.animation, placed.object, placed.animation))
                _placed.push_back(placed);
            else
                _missing++;
        }
    }

    void draw(uint64_t nowMs) {
        const std::string name = _data.art().nameOf(ArtKind::kRoom, uint32_t(_room));
        _title = "Phantom of the Knight rooms: " + name;
        fillRect(_screen, 0, 0, kPageW, kPictureH, {0, 0, 0});
        if (!_error.empty()) {
            drawInfo(_screen, "#" + std::to_string(_room) + " " + name, _error);
            return;
        }
        _drawnStep = step(nowMs);
        size_t shown = 0;
        for (const Placed &p : _placed) {
            if (p.background)
                image::blit(_screen, _background.toImage(false), -_scroll, 0);
            else if (_showObjects)
                shown += _data.drawStep(_screen, p.object, p.animation, _drawnStep, p.x - _scroll, p.y);
        }
        char line[160];
        std::snprintf(line, sizeof line, "#%d %s   %d/%zu   %u by %u, its background %u by %u", _room, name.c_str(),
                      _room + 1, count(), _width, _height, _background.width, _background.height);
        std::string detail = std::to_string(_objectCount) + " objects placed";
        if (_showObjects)
            detail += ", " + std::to_string(shown) + " shown";
        else
            detail += ", hidden (O)";
        if (_missing)
            detail += ", " + std::to_string(_missing) + " whose animation isn't there";
        if (_background.width > kPageW)
            detail += "   scrolled " + std::to_string(_scroll) + " ([ ])";
        if (!_playing)
            detail += "   held";
        drawInfo(_screen, line, detail);
    }

    Surface &_screen;
    GameData &_data;
    int _room = 0;
    int _scroll = 0;
    bool _showObjects = true;
    bool _playing = true;
    uint64_t _started = 0;
    size_t _held = 0;
    size_t _drawnStep = 0;
    ArtFrame _background;
    uint16_t _width = 0;
    uint16_t _height = 0;
    size_t _objectCount = 0;
    std::vector<Placed> _placed;
    size_t _missing = 0;
    std::string _error;
    std::string _title;
};

} // namespace

std::unique_ptr<Page> makeRoomPage(Surface &screen, GameData &data) {
    return std::make_unique<RoomPage>(screen, data);
}

} // namespace reluva::terraglyph
