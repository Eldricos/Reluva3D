// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/bytes.h"
#include "common/headless_system.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::carmen {

/**
 * A System with no window, whose player does what they're told to when
 * they're told to: for playing the game in reluva-tool and the tests. It
 * keeps the screen as it's shown.
 */
class Player : public HeadlessSystem {
public:
    /** Has something happen `millis` after the start: an event, or what a function does. */
    ///@{
    void at(uint64_t millis, const Event &event) {
        _plan.emplace(millis, [event](Event &out) {
            out = event;
            return true;
        });
    }
    void at(uint64_t millis, std::function<void()> what) {
        _plan.emplace(millis, [what = std::move(what)](Event &) {
            what();
            return false;
        });
    }
    ///@}
    /**
     * Has the player do something each time the screen has stayed the same
     * for kStill, in the order these are given: that's when the game waits
     * for them, as it never leaves it alone for as long by itself.
     * @param what Given the time then, for when what it does is to happen.
     * @param from Since when the screen has to have been still, at the earliest.
     */
    void whenStill(std::function<void(uint64_t)> what, uint64_t from = 0) { _next.emplace_back(from, std::move(what)); }
    static constexpr uint64_t kStill = 8000;
    /** A key pressed and let go. */
    void press(uint64_t millis, uint32_t key, uint16_t mods = 0) {
        Event event;
        event.type = EventType::kKeyDown;
        event.key = key;
        event.mods = mods;
        at(millis, event);
        event.type = EventType::kKeyUp;
        at(millis + kHeld, event);
    }
    /** Words typed, a character every kTyped milliseconds. */
    void type(uint64_t millis, std::string_view words) {
        for (const char letter : words) {
            press(millis, uint8_t(letter >= 'A' && letter <= 'Z' ? letter - 'A' + 'a' : letter));
            Event event;
            event.type = EventType::kTextInput;
            event.text[0] = letter;
            at(millis, event);
            millis += kTyped;
        }
    }
    static constexpr uint64_t kTyped = 100;
    /** The mouse moved to a place on the screen. */
    void move(uint64_t millis, int x, int y) {
        Event event;
        event.type = EventType::kMouseMove;
        event.mouseX = x;
        event.mouseY = y;
        event.moveX = event.moveY = 1;
        at(millis, event);
    }
    /** The left button pressed and let go there. */
    void click(uint64_t millis, int x, int y, uint64_t held = kHeld) {
        move(millis, x, y);
        Event event;
        event.type = EventType::kMouseDown;
        event.button = MouseButton::kLeft;
        event.mouseX = x;
        event.mouseY = y;
        at(millis, event);
        event.type = EventType::kMouseUp;
        at(millis + held, event);
    }
    /** The game left. */
    void leave(uint64_t millis) {
        Event event;
        event.type = EventType::kReturnToLauncher;
        at(millis, event);
    }

    /** What the window shows, and the colours of its 256 numbers. */
    ///@{
    const Surface &screen() const { return _screen; }
    const std::array<Color, 256> &colors() const { return _colors; }
    ///@}
    /**
     * Has the sound kept from the start on: kRate frames a second, left and
     * right. Without this there's no sound output, which is quicker.
     */
    ///@{
    void keepSound() { _keepsSound = true; }
    const std::vector<int16_t> &sound() const { return _sound; }
    static constexpr int kRate = 44100;
    ///@}
    /** A checksum of every screen shown so far, each with its colours and time. */
    uint64_t checksum() const { return _checksum; }

    void setPalette(const Color *colors, int start, int count) override {
        std::copy_n(colors, count, _colors.begin() + start);
    }
    void updateScreen(const Surface &screen) override {
        HeadlessSystem::updateScreen(screen);
        if (screen.pixels != _screen.pixels)
            _still = getMillis();
        _screen = screen;
        size_t at = 0;
        for (; at + 8 <= screen.pixels.size(); at += 8) // together, as a long run shows a great many screens
            add(readLE64(&screen.pixels[at]));
        for (; at < screen.pixels.size(); ++at)
            add(screen.pixels[at]);
        for (const Color &color : _colors)
            add(uint64_t(color.r) << 16 | uint64_t(color.g) << 8 | color.b);
        add(getMillis());
    }
    int audioRate() const override { return kRate; }
    Error startAudio(AudioCallback callback) override {
        if (!_keepsSound)
            return HeadlessSystem::startAudio(std::move(callback));
        _speaker = std::move(callback);
        return Error::success();
    }
    void stopAudio() override { _speaker = nullptr; }
    void delayMillis(uint32_t ms) override {
        HeadlessSystem::delayMillis(ms);
        const size_t before = _sound.size() / 2;
        const auto now = size_t(getMillis() * kRate / 1000);
        if (!_speaker || now <= before)
            return;
        _sound.resize(now * 2);
        _speaker(&_sound[before * 2], int(now - before));
    }
    bool pollEvent(Event &event) override {
        if (!_next.empty() && getMillis() >= std::max(_still, _next.front().first) + kStill) {
            const auto what = std::move(_next.front().second);
            _next.pop_front();
            _still = getMillis();
            what(_still);
        }
        while (!_plan.empty() && _plan.begin()->first <= getMillis()) {
            const auto next = _plan.extract(_plan.begin());
            if (next.mapped()(event))
                return true;
        }
        return false;
    }

private:
    static constexpr uint64_t kHeld = 50;

    void add(uint64_t value) {
        _checksum = (_checksum ^ value) * 0x100000001b3;
        _checksum ^= _checksum >> 32; // or the last pixels of each piece would tell on its highest bits only
    }

    std::multimap<uint64_t, std::function<bool(Event &)>> _plan;          // each gives whether it's an event
    std::deque<std::pair<uint64_t, std::function<void(uint64_t)>>> _next; // when the screen is still, from a time on
    uint64_t _still = 0; // since when it has been, or the last of them was done
    Surface _screen;
    std::array<Color, 256> _colors{};
    uint64_t _checksum = 0xcbf29ce484222325;
    bool _keepsSound = false;
    AudioCallback _speaker;
    std::vector<int16_t> _sound;
};

} // namespace reluva::carmen
