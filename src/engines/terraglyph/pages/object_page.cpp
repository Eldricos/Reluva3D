// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Objects page: each object's animations, played.
//   Left/Right: previous/next object   PageUp/PageDown: 10 at a time
//   Home/End: first/last   Up/Down: previous/next animation
//   Space: play or hold   , .: a step back or on, held   B: background

#include "engines/terraglyph/pages/pages.h"

#include "common/events.h"

#include <algorithm>
#include <climits>
#include <cstdio>

namespace reluva::terraglyph {

namespace {

class ObjectPage : public Page {
public:
    ObjectPage(Surface &screen, GameData &data) : _screen(screen), _data(data) {}

    const char *name() const override { return "Objects"; }
    size_t count() const override { return _data.art().objects().size(); }

    void activate(uint64_t nowMs) override {
        _started = nowMs;
        draw(nowMs);
    }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        const int n = int(count());
        const int was = _object;
        const ArtObject *o = _data.object(size_t(_object));
        const int anims = o ? int(o->animations.size()) : 0;
        switch (key) {
        case key::kRight:
            _object = std::min(n - 1, _object + 1);
            break;
        case key::kLeft:
            _object = std::max(0, _object - 1);
            break;
        case key::kPageDown:
            _object = std::min(n - 1, _object + 10);
            break;
        case key::kPageUp:
            _object = std::max(0, _object - 10);
            break;
        case key::kHome:
            _object = 0;
            break;
        case key::kEnd:
            _object = n - 1;
            break;
        case key::kDown:
            if (anims)
                _animation = (_animation + 1) % anims;
            _held = 0;
            _started = nowMs;
            break;
        case key::kUp:
            if (anims)
                _animation = (_animation + anims - 1) % anims;
            _held = 0;
            _started = nowMs;
            break;
        case key::kSpace:
            _held = step(nowMs);
            _playing = !_playing;
            _started = nowMs - _held * kStepMs;
            break;
        case '.':
        case ',':
            _held = step(nowMs) + (key == '.' ? 1 : steps() - 1);
            _playing = false;
            break;
        case 'b':
            _background = (_background + 1) % 3;
            break;
        default:
            return;
        }
        if (_object != was) {
            _animation = 0;
            _held = 0;
            _started = nowMs;
        }
        draw(nowMs);
    }

    void update(uint64_t nowMs) override {
        if (_playing && step(nowMs) % std::max<size_t>(1, steps()) != _drawnStep)
            draw(nowMs);
    }

    std::string title() const override { return _title; }

private:
    size_t step(uint64_t nowMs) const { return _playing ? size_t((nowMs - _started) / kStepMs) : _held; }

    size_t steps() {
        const ArtObject *o = _data.object(size_t(_object));
        return o && size_t(_animation) < o->animations.size() ? o->animations[size_t(_animation)].steps.size() : 0;
    }

    void draw(uint64_t nowMs) {
        if (_background == 0)
            drawCheckerboard(_screen, kPictureH);
        else
            fillRect(_screen, 0, 0, kPageW, kPictureH, _background == 1 ? Color{0, 0, 0} : Color{255, 255, 255});
        const std::string name = _data.art().nameOf(ArtKind::kObject, uint32_t(_object));
        _title = "Phantom of the Knight objects: " + name;
        Error why;
        const ArtObject *o = _data.object(size_t(_object), &why);
        char line[160];
        std::snprintf(line, sizeof line, "#%d %s   %d/%zu", _object, name.c_str(), _object + 1, count());
        if (!o) {
            drawInfo(_screen, line, why.message);
            return;
        }
        if (o->animations.empty()) {
            drawInfo(_screen, line, "no animations; " + std::to_string(o->frames.size()) + " frames");
            return;
        }
        const ArtAnimation &anim = o->animations[size_t(_animation)];
        const size_t n = anim.steps.size();
        _drawnStep = n ? step(nowMs) % n : 0;

        // The animation's pictures' box, put in the middle.
        int left = INT_MAX;
        int top = INT_MAX;
        int right = INT_MIN;
        int bottom = INT_MIN;
        for (const ArtStep &s : anim.steps) {
            if (s.cel >= o->cels.size() || o->cels[s.cel].blank)
                continue;
            const ArtCel &c = o->cels[s.cel];
            ArtFrame f;
            if (o->frame(c.frame, f))
                continue;
            left = std::min(left, int(c.x));
            top = std::min(top, int(c.y));
            right = std::max(right, c.x + f.width);
            bottom = std::max(bottom, c.y + f.height);
        }
        if (left <= right)
            _data.drawStep(_screen, uint32_t(_object), uint32_t(_animation), _drawnStep,
                           (kPageW - (right - left)) / 2 - left, (kPictureH - (bottom - top)) / 2 - top);
        const std::string animName = _data.art().animationName(uint32_t(_object), uint32_t(_animation));
        char detail[200];
        std::snprintf(detail, sizeof detail, "animation %d/%zu %s, step %zu/%zu%s", _animation + 1,
                      o->animations.size(), animName.c_str(), _drawnStep + 1, n, _playing ? "" : ", held");
        drawInfo(_screen, line, detail);
    }

    Surface &_screen;
    GameData &_data;
    int _object = 0;
    int _animation = 0;
    int _background = 0;
    bool _playing = true;
    uint64_t _started = 0;
    size_t _held = 0;
    size_t _drawnStep = 0;
    std::string _title;
};

} // namespace

std::unique_ptr<Page> makeObjectPage(Surface &screen, GameData &data) {
    return std::make_unique<ObjectPage>(screen, data);
}

} // namespace reluva::terraglyph
