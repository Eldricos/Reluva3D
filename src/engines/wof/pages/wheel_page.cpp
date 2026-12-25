// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Wheel page: each round's wheel with the wedge at its pointer, placed
// as in the game, and the program's list of what the wedges are.
//   Left/Right: turn it back or on, as a spin does   Up/Down: the round
//   Space: turn it by itself, or stop

#include "engines/wof/pages/pages.h"

#include "common/events.h"
#include "graphics/draw.h"

namespace reluva::wof {

namespace {

constexpr uint64_t kTurnMs = 3 * 1000 / 64; // a spin's first steps last 3 ticks (0x2432)

std::string wedgeName(int wedge) {
    switch (wedge) {
    case kBankrupt:
        return "Bankrupt";
    case kLoseATurn:
        return "Lose A Turn";
    case kFreeSpin:
        return "Free Spin";
    default:
        return "$" + std::to_string(wedge);
    }
}

class WheelPage : public Page {
public:
    WheelPage(Surface &screen, const GameData &data) : _screen(screen), _data(data) {}

    void activate(uint64_t /*nowMs*/) override { draw(); }
    void deactivate() override { _turning = false; }

    void handleKey(uint32_t key, uint64_t nowMs) override {
        switch (key) {
        case key::kLeft:
            turn(1);
            break;
        case key::kRight:
            turn(-1);
            break;
        case key::kUp:
            _round = (_round + kRounds - 1) % kRounds;
            break;
        case key::kDown:
            _round = (_round + 1) % kRounds;
            break;
        case key::kSpace:
            _turning = !_turning;
            _next = nowMs + kTurnMs;
            break;
        default:
            return;
        }
        draw();
    }

    void update(uint64_t nowMs) override {
        if (!_turning || nowMs < _next)
            return;
        turn(-1);
        _next = nowMs + kTurnMs;
        draw();
    }

    std::string title() const override { return "Wheel of Fortune: Wheel, Round " + std::to_string(_round + 1); }

private:
    void turn(int by) { _wheel = (_wheel + kWheelPictures + by) % kWheelPictures; }

    void draw() {
        draw::fill(_screen, kBlack);
        const int wedge = wedgeAt(_wheel);
        draw::blit(_screen, _data.wheels[size_t(_round)][size_t(_wheel)], 0, 124);
        draw::blit(_screen, _data.wedges[size_t(_round)][size_t(wedge)], 72, 122);
        drawText(_screen, 0, 0, "Round " + std::to_string(_round + 1), kYellow);
        drawText(_screen, 0, 2, "Wheel " + std::to_string(_wheel));
        drawText(_screen, 0, 3, "Wedge " + std::to_string(wedge));
        const auto &wheel = _data.program.wheels[size_t(_round)];
        for (int i = 0; i < kWedges; ++i)
            drawText(_screen, 20, i, std::to_string(i) + (i < 10 ? "   " : "  ") + wedgeName(wheel[size_t(i)]),
                     i == wedge ? kYellow : kGreen);
    }

    Surface &_screen;
    const GameData &_data;
    int _round = 0;
    int _wheel = 0;
    bool _turning = false;
    uint64_t _next = 0;
};

} // namespace

std::unique_ptr<Page> makeWheelPage(Surface &screen, const GameData &data) {
    return std::make_unique<WheelPage>(screen, data);
}

} // namespace reluva::wof
