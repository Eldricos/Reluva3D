// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Hostess page: all her pictures, drawn through their masks.
//   Left/Right: the one named   B: what's behind them   M: the masks alone

#include "engines/wof/pages/pages.h"

#include "common/events.h"
#include "graphics/draw.h"

namespace reluva::wof {

namespace {

constexpr int kGap = 4;
constexpr int kInRow = 10;
constexpr int kRowHeight = 80;

class HostessPage : public Page {
public:
    HostessPage(Surface &screen, const GameData &data) : _screen(screen), _data(data) {}

    void activate(uint64_t /*nowMs*/) override { draw(); }

    void handleKey(uint32_t key, uint64_t /*nowMs*/) override {
        const int count = int(_data.hostess.size());
        switch (key) {
        case key::kLeft:
            _current = (_current + count - 1) % count;
            break;
        case key::kRight:
            _current = (_current + 1) % count;
            break;
        case 'b':
            _behind = (_behind + 1) % 4;
            break;
        case 'm':
            _masks = !_masks;
            break;
        default:
            return;
        }
        draw();
    }

    std::string title() const override {
        return "Wheel of Fortune: Hostess, " + std::string(_masks ? "Mask " : "Picture ") + std::to_string(_current);
    }

private:
    void draw() {
        draw::fill(_screen, kBlack);
        int x = kGap;
        int y = kGap;
        for (int i = 0; i < int(_data.hostess.size()); ++i) {
            const HostessPicture &hostess = _data.hostess[size_t(i)];
            if (i > 0 && i % kInRow == 0) {
                x = kGap;
                y += kRowHeight;
            }
            const int width = hostess.picture.w;
            const int height = hostess.picture.h;
            draw::fillRect(_screen, x, y, width, height, uint8_t(_behind));
            if (_masks)
                draw::blit(_screen, hostess.mask, x, y);
            else
                drawHostess(_screen, x, y, hostess);
            if (i == _current)
                draw::fillRect(_screen, x, y + height + 2, width, 2, kYellow);
            x += width + kGap;
        }
        const HostessShape &shape = _data.program.hostess[size_t(_current)];
        drawText(_screen, 0, 21, (_masks ? "Mask " : "Picture ") + std::to_string(_current), kYellow);
        drawText(_screen, 0, 22, std::to_string(shape.width) + "x" + std::to_string(shape.height));
        drawText(_screen, 0, 23, "Offset " + std::to_string(shape.offset));
    }

    Surface &_screen;
    const GameData &_data;
    int _current = 0;
    int _behind = kBlack;
    bool _masks = false;
};

} // namespace

std::unique_ptr<Page> makeHostessPage(Surface &screen, const GameData &data) {
    return std::make_unique<HostessPage>(screen, data);
}

} // namespace reluva::wof
