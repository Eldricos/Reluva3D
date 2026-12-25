// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Animations page: each of the player's and the Noids', playing at the
// game's speed, with all its pictures in a row underneath.
//   Up/Down: animation   Left/Right: the player's/the Noids'
//   Space: stop or go on   Enter: a frame at a time

#include "engines/noid/pages/pages.h"

#include "common/events.h"

#include <algorithm>

namespace reluva::noid {

namespace {

constexpr int kZoom = 4;
constexpr int kStageH = 240; // where it plays; its pictures are below
constexpr int kFloorY = 224;
constexpr double kFrameMs = 2000 / audio::kPcTickRate; // a frame every two ticks (0069:000b)
constexpr Color kBackground{90, 90, 120};
constexpr Color kCurrent{255, 220, 90};

// These are drawn from the top of the storey, not standing on its floor
// (0069:0a02).
bool hangs(int animation) {
    return animation == 6 || animation == 7 || animation == 20 || animation == 21;
}

class AnimationPage : public Page {
public:
    AnimationPage(Surface &screen, const GameData &data) : _screen(screen), _data(data) {}

    const char *name() const override { return "Animations"; }

    void activate(uint64_t nowMs) override {
        _start = nowMs;
        _frame = 0;
        draw();
    }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        switch (key) {
        case key::kDown:
            next(1);
            break;
        case key::kUp:
            next(-1);
            break;
        case key::kLeft:
        case key::kRight:
            _noids = !_noids;
            if (animation().empty())
                next(1);
            break;
        case key::kSpace:
            _stopped = !_stopped;
            _start = nowMs - uint64_t(double(_frame) * kFrameMs);
            draw();
            return;
        case key::kReturn:
            _stopped = true;
            _frame = (_frame + 1) % std::max<size_t>(1, animation().size());
            draw();
            return;
        default:
            return;
        }
        activate(nowMs);
    }

    void update(uint64_t nowMs) override {
        if (_stopped || animation().empty())
            return;
        const size_t frame = size_t(double(nowMs - _start) / kFrameMs) % animation().size();
        if (frame == _frame)
            return;
        _frame = frame;
        draw();
    }

private:
    const Animation &animation() const { return (_noids ? _data.tables.noids : _data.tables.player)[size_t(_current)]; }

    // The next that isn't empty.
    void next(int by) {
        for (int i = 0; i < kAnimations; ++i) {
            _current = (_current + by + kAnimations) % kAnimations;
            if (!animation().empty())
                return;
        }
    }

    void draw() {
        fillRect(_screen, 0, 0, kPageW, kViewH, kBackground);
        const std::vector<Sprite> &sprites = _noids ? _data.noids : _data.player;
        const Animation &frames = animation();
        std::string shown = "nothing";
        int x = 8;
        int y = kStageH + 8;
        int rowH = 0;
        for (size_t i = 0; i < frames.size(); ++i) {
            if (size_t(frames[i]) >= sprites.size())
                continue;
            const Sprite &sprite = sprites[size_t(frames[i])];
            const int w = sprite.picture.w;
            const int h = sprite.picture.h;
            if (i == _frame) {
                const int top = hangs(_current) ? kFloorY - 32 * kZoom : kFloorY - h * kZoom;
                drawSprite(_screen, sprite, (kPageW - w * kZoom) / 2, top, kZoom);
                shown = "picture " + std::to_string(frames[i]) + ", " + std::to_string(w) + " by " + std::to_string(h);
            }
            if (x + w + 8 > kPageW) {
                x = 8;
                y += rowH + 6;
                rowH = 0;
            }
            drawSprite(_screen, sprite, x, y, 1);
            if (i == _frame)
                frameRect(_screen, x - 2, y - 2, w + 4, h + 4, kCurrent);
            x += w + 6;
            rowH = std::max(rowH, h);
        }
        drawInfo(_screen,
                 std::string(_noids ? "Noids'" : "Player's") + " animation " + std::to_string(_current) + ", frame " +
                     std::to_string(_frame + 1) + " of " + std::to_string(frames.size()) + ": " + shown,
                 "Up/Down: animation   Left/Right: player or Noids   Space: stop   Enter: next frame   Tab: page");
    }

    Surface &_screen;
    const GameData &_data;
    bool _noids = false;
    int _current = 0;
    size_t _frame = 0;
    bool _stopped = false;
    uint64_t _start = 0;
};

} // namespace

std::unique_ptr<Page> makeAnimationPage(Surface &screen, const GameData &data) {
    return std::make_unique<AnimationPage>(screen, data);
}

} // namespace reluva::noid
