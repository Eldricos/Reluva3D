// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/game/console.h"

#include "common/system.h"
#include "engines/noid/game/game_sound.h"
#include "engines/noid/game/pc_clock.h"

#include <algorithm>
#include <array>

namespace reluva::noid {

namespace {

constexpr int64_t kMillisecond = 1000;
constexpr int64_t kSecond = 1000000;

// A held key's repeats, as an AT's keyboard is set when it's switched on:
// after half a second, 10.9 a second.
constexpr int64_t kRepeatDelay = 500 * kMillisecond;
constexpr int64_t kRepeatEvery = kSecond * 10 / 109;
constexpr size_t kMostKeys = 15; // the BIOS keeps no more

// The screen is shown again this often while nothing happens, for the
// window's sake.
constexpr int64_t kShowEvery = 15 * kMillisecond;
// Later than this, the time lost is let go rather than caught up with.
constexpr int64_t kMostBehind = 250 * kMillisecond;

// The Hercules's screen, in dots, and where the game's goes on it.
constexpr int kHerculesW = 720;
constexpr int kHerculesH = 348;
constexpr int kHerculesLeft = 40;
constexpr int kHerculesTop = 24;

} // namespace

Error Console::open(Card card) {
    _card = card;
    const int w = card == Card::kHercules ? kHerculesW : kScreenW;
    const int h = card == Card::kHercules ? kHerculesH : kScreenH;
    _sys.setPixelHeight(float(w * 3) / float(h * 4)); // the screen filled a 4:3 monitor
    if (Error e = _sys.initGraphics(w, h, PixelFormat::kCLUT8))
        return e;
    _sys.setPalette(colorsOf(card).data(), 0, int(colorsOf(card).size()));
    _own = Picture::blank(kScreenW, kScreenH, card);
    _sys.setMouseCursorVisible(false);
    _surface.create(w, h, PixelFormat::kCLUT8);
    _start = int64_t(_sys.getMillis()) * kMillisecond;
    return Error::success();
}

int64_t Console::now() const {
    return int64_t(_sys.getMillis()) * kMillisecond - _start;
}

// Each of the CGA's pixels is two dots side by side, its colour's two bits,
// and each odd row is there twice (0d55:0000).
void Console::refresh() {
    if (_card != Card::kHercules)
        return;
    int line = kHerculesTop;
    for (int y = 0; y < kScreenH; ++y)
        for (int copies = y % 2 ? 2 : 1; copies > 0; --copies) {
            uint8_t *dots = _surface.row(line++) + kHerculesLeft;
            for (int x = 0; x < kScreenW; ++x) {
                const uint8_t color = _screen->at(x, y);
                *dots++ = color >> 1;
                *dots++ = color & 1;
            }
        }
}

void Console::update() {
    if (_card != Card::kHercules)
        for (int y = 0; y < kScreenH; ++y)
            std::copy_n(&_screen->pixels[size_t(y) * kScreenW], kScreenW, _surface.row(y));
    _sys.updateScreen(_surface);
}

void Console::wait(int64_t micros) {
    if (_sound)
        _sound->pass(micros);
    _time += micros;
    const int64_t behind = now() - _time;
    if (behind > kMostBehind)
        _start += behind;
    takeEvents();
    while (!_left && now() < _time) {
        update();
        const int64_t rest = std::min(_time - now(), kShowEvery);
        if (rest > 0)
            _sys.delayMillis(uint32_t((rest + kMillisecond - 1) / kMillisecond));
        takeEvents();
    }
}

void Console::waitTicks(int ticks) {
    const int64_t until = timeOfTick(_tick + ticks);
    if (until > _time)
        wait(until - _time);
    _tick = ticksBy(_time);
}

KeyPress Console::takeKey() {
    while (_keys.empty() && !_left)
        wait(kShowEvery);
    if (_keys.empty())
        return {};
    const KeyPress press = _keys.front();
    _keys.pop_front();
    return press;
}

void Console::dropKeys() {
    _keys.clear();
    _controls.dropButtons();
}

void Console::press(const std::vector<KeyPress> &presses) {
    for (const KeyPress &press : presses)
        if (_keys.size() < kMostKeys)
            _keys.push_back(press);
}

void Console::takeEvents() {
    const auto take = [&](const std::vector<KeyPress> &presses) {
        press(presses);
        if (!presses.empty())
            _nextRepeat = now() + kRepeatDelay;
    };
    Event event;
    while (_sys.pollEvent(event)) {
        if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
            _left = true;
        else
            take(_controls.event(event));
    }
    std::array<GamepadState, 2> states;
    std::array<const GamepadState *, 2> pads = {};
    for (size_t i = 0; i < pads.size(); ++i)
        if (_sys.readGamepad(int(i), states[i]))
            pads[i] = &states[i];
    take(_controls.controllers(pads));
    for (; _controls.held() && now() >= _nextRepeat; _nextRepeat += kRepeatEvery)
        press({*_controls.held()});
}

} // namespace reluva::noid
