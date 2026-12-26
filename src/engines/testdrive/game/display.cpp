// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/display.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <utility>

namespace reluva::testdrive {

namespace {

constexpr uint64_t kTickMillis = 1000 / Display::kTicksPerSecond;

// By 0x68f4, which knows a key without a letter by where it is. The pad's
// are what they are without Num Lock.
DosKey keyWithoutLetter(uint32_t key) {
    switch (key) {
    case key::kUp:
    case key::kKp0 + 8:
        return doskey::kUp;
    case key::kLeft:
    case key::kKp0 + 4:
        return doskey::kLeft;
    case key::kRight:
    case key::kKp0 + 6:
        return doskey::kRight;
    case key::kDown:
    case key::kKp0 + 2:
        return doskey::kDown;
    case key::kInsert:
    case key::kKp0:
        return doskey::kInsert;
    case key::kDelete:
    case key::kKpPeriod:
        return doskey::kDelete;
    case key::kKpEnter:
        return doskey::kEnter;
    default:
        break;
    }
    // Any other does where any key will.
    constexpr DosKey kFirstFunction = 0x3b00;
    constexpr uint32_t kFunctions = 10; // DOS had no more
    if (key >= key::kF1 && key < key::kF1 + kFunctions)
        return DosKey(kFirstFunction + ((key - key::kF1) << 8));
    if (key == key::kHome || key == key::kEnd || key == key::kPageUp || key == key::kPageDown)
        return doskey::kOther;
    return doskey::kNone;
}

DosKey dosKey(const Event &event, bool isTyping) {
    if (event.key < key::kSpace)
        return DosKey(event.key);
    if (event.key >= key::kDelete) {
        const bool isPad = event.key >= key::kKp0 && event.key < key::kKpEnter;
        return isPad && isTyping ? doskey::kNone : keyWithoutLetter(event.key);
    }
    if (event.mods & keymod::kAlt)
        return doskey::kNone;
    constexpr uint32_t kControl = 0x1f;
    if (event.mods & keymod::kCtrl)
        return DosKey(event.key & kControl);
    return isTyping ? doskey::kNone : DosKey(event.key);
}

} // namespace

Display::Display(System &system, const GameData &data, Speaker speaker,
                 const std::map<std::string, std::string> &settings)
    : _system(system), _data(data), _screen(kWidth, kHeight), _sound(data), _speaker(std::move(speaker)),
      _input(settings) {
    const auto shape = settings.find(kPictureShape);
    _isSquare = shape != settings.end() && shape->second == kSquarePixels;
}

Error Display::open() {
    constexpr int kColors = 16;
    if (!_isSquare)
        _system.setScreenShape(4, 3);
    if (Error err = _system.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8))
        return err;
    std::array<Color, kColors> colors;
    for (size_t i = 0; i < colors.size(); ++i)
        colors[i] = _data.color(uint8_t(i));
    _system.setPalette(colors.data(), 0, kColors);
    _system.setMouseCursorVisible(false);
    _picture.create(kWidth, kHeight, PixelFormat::kCLUT8);
    _start = _system.getMillis();
    return Error::success();
}

DosKey Display::waitForKey() {
    while (true) {
        takeKeys();
        if (_isClosed)
            return doskey::kClosed;
        if (!_keys.empty()) {
            // By 0x6846, which drops all but the last.
            const DosKey key = _isTyping ? _keys.front() : _keys.back();
            _keys.pop_front();
            if (!_isTyping)
                _keys.clear();
            return key;
        }
        if (_tick >= _waitEnd)
            return doskey::kNone;
        waitForTick();
    }
}

void Display::waitOut() {
    while (_tick < _waitEnd && waitForTick())
        takeKeys();
}

void Display::pause(int ticks) {
    startWait(ticks);
    waitOut();
}

DosKey Display::waitForAnyKey() {
    DosKey key = doskey::kNone;
    while (key == doskey::kNone) {
        startWait(1);
        key = waitForKey();
    }
    return key;
}

void Display::dropKeys() {
    takeKeys();
    _keys.clear();
}

void Display::setTyping(bool isTyping) {
    _isTyping = isTyping;
    _input.setTyping(isTyping);
    _system.setTextInput(isTyping);
}

// Ticks missed are made up for, the pictures between them left out, but not
// after more than a moment, as when the window was being moved.
bool Display::waitForTick() {
    constexpr uint64_t kMostLate = 200;
    constexpr uint64_t kLongestShown = 25; // ticks, after which it's shown again whether it's changed or not
    if (_isClosed)
        return false;
    _tick++;
    const uint64_t due = _start + _tick * kTickMillis;
    uint64_t now = _system.getMillis();
    const bool isNew = _screen.pixels() != _picture.pixels;
    if ((isNew && now < due) || _tick - _shownAt >= kLongestShown) {
        show();
        now = _system.getMillis();
    }
    if (now < due)
        _system.delayMillis(uint32_t(due - now));
    else if (now > due + kMostLate)
        _start += now - due;
    const audio::SpeakerTone tone = _sound.tick();
    if (_speaker)
        _speaker(tone);
    return true;
}

void Display::show() {
    _picture.pixels = _screen.pixels();
    _system.updateScreen(_picture);
    _shownAt = _tick;
}

bool Display::nextInput(Input &input) {
    while (!_isClosed) {
        if (_input.next(input))
            return true;
        Event event;
        if (_system.pollEvent(event)) {
            _isClosed = event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher;
            _input.take(event);
        } else if (_polledAt != _tick) {
            _polledAt = _tick;
            GamepadState pad;
            _input.poll(_system.readGamepad(pad) ? &pad : nullptr);
        } else {
            return false;
        }
    }
    return false;
}

void Display::takeKeys() {
    Input input;
    while (nextInput(input)) {
        if (input.event.type == EventType::kTextInput && _isTyping) {
            for (const char *letter = input.event.text; *letter != 0; ++letter)
                if (uint8_t(*letter) >= key::kSpace && uint8_t(*letter) < key::kDelete)
                    _keys.push_back(DosKey(*letter));
        } else if (input.change != Input::Change::kReleased) {
            takeInput(input);
        }
    }
    if (!_isPaused)
        return;
    // By 0x68df: time goes on meanwhile, so a wait is over sooner.
    _sound.setPaused(true);
    while (_isPaused && waitForTick())
        while (nextInput(input))
            if (input.change == Input::Change::kPressed && !takeSound(input) &&
                (input.act == Act::kPause || keyOf(input) != doskey::kNone))
                _isPaused = false;
    _sound.setPaused(false);
}

// By 0x6852, which acts on some of the control keys itself. Ctrl+P is a
// pause until the next key; Ctrl+J and Ctrl+K were for the joystick.
void Display::takeInput(const Input &input) {
    constexpr DosKey kJoystick = 0x0a;
    constexpr DosKey kKeyboard = 0x0b;
    if (takeSound(input))
        return;
    if (input.act == Act::kPause) {
        _isPaused = _isPaused || input.change == Input::Change::kPressed;
        return;
    }
    const DosKey key = keyOf(input);
    if (key != doskey::kNone && key != kJoystick && key != kKeyboard)
        _keys.push_back(key);
}

DosKey Display::keyOf(const Input &input) const {
    switch (input.act) {
    case Act::kUp:
        return doskey::kUp;
    case Act::kDown:
        return doskey::kDown;
    case Act::kLeft:
        return doskey::kLeft;
    case Act::kRight:
        return doskey::kRight;
    case Act::kSelect:
        return doskey::kEnter;
    case Act::kBack:
        return doskey::kEscape;
    case Act::kYes:
        return _isTyping ? doskey::kNone : DosKey('y');
    case Act::kOther:
        return doskey::kOther;
    case Act::kNone:
        return input.event.type == EventType::kKeyDown ? dosKey(input.event, _isTyping) : doskey::kNone;
    default:
        return doskey::kNone;
    }
}

bool Display::takeSound(const Input &input) {
    if (input.act != Act::kSoundOn && input.act != Act::kSoundOff)
        return false;
    if (input.change == Input::Change::kPressed)
        _sound.setOn(input.act == Act::kSoundOn);
    return true;
}

} // namespace reluva::testdrive
