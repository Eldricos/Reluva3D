// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/game/console.h"

#include "common/system.h"
#include "engines/noid/game/game_sound.h"
#include "engines/noid/game/pc_clock.h"

#include <algorithm>
#include <utility>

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

} // namespace

std::optional<Command> commandOf(uint32_t key, uint16_t mods) {
    if (key >= key::kLShift && key <= key::kRAlt)
        return std::nullopt;
    if (key == 'x' && (mods & keymod::kAlt))
        return Command::kQuit;
    // The keypad as it is without Num Lock.
    switch (key) {
    case key::kLeft:
    case key::kKp0 + 4:
        return Command::kLeft;
    case key::kRight:
    case key::kKp0 + 6:
        return Command::kRight;
    case key::kUp:
    case key::kKp0 + 8:
        return Command::kUp;
    case key::kDown:
    case key::kKp0 + 2:
        return Command::kDown;
    case key::kSpace:
        return Command::kJump;
    case key::kHome:
    case key::kKp0 + 7:
        return Command::kJumpLeft;
    case key::kPageUp:
    case key::kKp0 + 9:
        return Command::kJumpRight;
    case key::kInsert:
    case key::kKp0:
        return Command::kRoll;
    case key::kEnd:
    case key::kKp0 + 1:
        return Command::kRollLeft;
    case key::kPageDown:
    case key::kKp0 + 3:
        return Command::kRollRight;
    case key::kReturn:
    case key::kKpEnter:
    case 'a':
        return Command::kUse;
    case 'r':
    case '-':
    case '=':
    case key::kKpMinus:
    case key::kKpPlus:
        return Command::kAvoider;
    case key::kF1:
        return Command::kHelp;
    case key::kEscape:
        return Command::kPause;
    case key::kF1 + 2:
        return Command::kMusic;
    case key::kF1 + 3:
        return Command::kTones;
    case key::kF1 + 4:
        return Command::kClipTunes;
    case key::kF1 + 5:
        return Command::kSamples;
    case key::kF1 + 8:
    case 's':
        return Command::kAllSound;
    default:
        return Command::kOther;
    }
}

Error Console::open() {
    _sys.setPixelHeight(1.2f); // the screen filled a 4:3 monitor
    if (Error e = _sys.initGraphics(kScreenW, kScreenH, PixelFormat::kCLUT8))
        return e;
    _sys.setPalette(kColors.data(), 0, int(kColors.size()));
    _sys.setMouseCursorVisible(false);
    _surface.create(kScreenW, kScreenH, PixelFormat::kCLUT8);
    _start = int64_t(_sys.getMillis()) * kMillisecond;
    return Error::success();
}

int64_t Console::now() const {
    return int64_t(_sys.getMillis()) * kMillisecond - _start;
}

void Console::update() {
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

void Console::press(const KeyPress &press) {
    if (_keys.size() < kMostKeys)
        _keys.push_back(press);
}

void Console::takeEvents() {
    Event event;
    while (_sys.pollEvent(event)) {
        switch (event.type) {
        case EventType::kQuit:
        case EventType::kReturnToLauncher:
            _left = true;
            break;
        case EventType::kKeyDown:
            if (const auto command = commandOf(event.key, event.mods); command && !event.repeat) {
                _held = {event.key, *command};
                press(_held);
                _nextRepeat = now() + kRepeatDelay;
            }
            break;
        case EventType::kKeyUp:
            if (event.key == _held.key)
                _held = {};
            break;
        case EventType::kFocusLost:
            _held = {};
            break;
        default:
            break;
        }
    }
    for (; _held.key != key::kUnknown && now() >= _nextRepeat; _nextRepeat += kRepeatEvery)
        press(_held);
}

} // namespace reluva::noid
