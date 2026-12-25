// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/familyfeud/platform.h"

#include "audio/pc_speaker.h"
#include "engines/familyfeud/formats/pictures.h"

#include <algorithm>
#include <chrono>
#include <utility>
#include <vector>

namespace reluva::familyfeud {

namespace {

constexpr uint64_t kPcTickClocks = 65536;   // of the PC's timer, to one of its own ticks
constexpr uint64_t kGameTickClocks = 18643; // and to one of the game's (0x7942)

uint64_t ticksIn(uint64_t millis, uint64_t clocksPerTick) {
    return millis * audio::kPcTimerClock / 1000 / clocksPerTick;
}

} // namespace

Surface frameOf(const Surface &picture) {
    constexpr int kAcross = kFrameWidth / kScreenW;
    // In twelfths of a picture's row, a frame's row is five high, so some
    // are a mix of two of the picture's.
    constexpr int kRow = 12;
    constexpr int kFrameRow = 5;
    static_assert(kFrameHeight * kFrameRow == kScreenH * kRow);
    Surface frame;
    frame.create(kFrameWidth, kFrameHeight, PixelFormat::kRGBA32);
    for (int y = 0; y < kFrameHeight; ++y) {
        const int first = y * kFrameRow / kRow;
        const int ofFirst = std::min(kFrameRow, (first + 1) * kRow - y * kFrameRow);
        const uint8_t *upper = picture.row(first);
        const uint8_t *lower = picture.row(std::min(first + 1, kScreenH - 1));
        uint8_t *out = frame.row(y);
        const auto mix = [&](uint8_t a, uint8_t b) {
            return uint8_t((a * ofFirst + b * (kFrameRow - ofFirst)) / kFrameRow);
        };
        for (int x = 0; x < kFrameWidth; ++x) {
            const Color &a = kPalette[upper[x / kAcross]];
            const Color &b = kPalette[lower[x / kAcross]];
            *out++ = mix(a.r, b.r);
            *out++ = mix(a.g, b.g);
            *out++ = mix(a.b, b.b);
            *out++ = 255;
        }
    }
    return frame;
}

Platform::Platform(System &system, audio::Mixer *mixer, const Program &program,
                   const std::map<std::string, std::string> &settings, std::function<bool(bool)> confirmLeaving)
    : _sys(system), _mixer(mixer), _program(program), _controls(settings), _confirmLeaving(std::move(confirmLeaving)),
      _madeAt(system.getMillis()) {
    // The PC counts from midnight. Which midnight doesn't matter: it's only
    // where the first random number comes from.
    const auto now = std::chrono::system_clock::now().time_since_epoch() % std::chrono::hours(24);
    _pcTicks = ticksIn(uint64_t(std::chrono::duration_cast<std::chrono::milliseconds>(now).count()), kPcTickClocks);
}

uint64_t Platform::count() const {
    const uint64_t now = _sys.getMillis();
    return _startedAt ? ticksIn(now - *_startedAt, kGameTickClocks) : _pcTicks + ticksIn(now - _madeAt, kPcTickClocks);
}

void Platform::startClock() {
    _startedAt = _sys.getMillis();
    _waitEnd.reset();
    if (_mixer)
        _mixer->stop(_playing);
}

void Platform::wait(const Surface &picture, int sixteenths) {
    constexpr uint64_t kTicks = 4; // to a sixteenth, by the game's clock (0x786d)
    // From where the last wait should have ended, if a slow frame made it end
    // late, or the clock for an answer would fall behind.
    constexpr uint64_t kLateness = 4;
    const uint64_t now = count();
    const uint64_t start = _waitEnd && now >= *_waitEnd && now - *_waitEnd <= kLateness ? *_waitEnd : now;
    const uint64_t end = start + uint64_t(sixteenths) * kTicks;
    _waitEnd = end;
    hideInPause();
    while (!_left && count() < end) {
        look();
        show(picture);
        _sys.delayMillis(1);
    }
}

Key Platform::key(const Surface &picture, Asked asked) {
    if (asked == Asked::kRing)
        hideInPause();
    else
        _sys.setFocusPauseScreen(FocusPauseScreen::kDimmed);
    setAsked(asked);
    for (look(); !_left; look()) {
        if (const auto key = _controls.take(asked))
            return *key;
        show(picture);
        _sys.delayMillis(1);
    }
    return kOtherKey;
}

std::optional<Key> Platform::pressed(const Surface &picture, Asked asked) {
    if (asked != Asked::kAnything)
        setAsked(asked);
    hideInPause();
    look();
    if (_left)
        return std::nullopt;
    if (const auto key = _controls.take(asked))
        return key;
    show(picture);
    _sys.delayMillis(1); // who asks does so again and again
    return std::nullopt;
}

void Platform::setAsked(Asked asked) {
    const bool typing = asked == Asked::kLine;
    if (typing == _typing)
        return;
    _typing = typing;
    _controls.setTyping(typing);
    _sys.setTextInput(typing);
}

void Platform::look() {
    Event event;
    bool changed = false;
    while (!_left && _sys.pollEvent(event)) {
        changed = true;
        if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
            _left = _confirmLeaving(event.type == EventType::kReturnToLauncher);
        else
            _controls.event(event);
    }
    std::array<GamepadState, 2> states;
    std::array<const GamepadState *, 2> pads{};
    bool hasPad = false;
    for (int player = 0; player < 2; ++player)
        if (_sys.readGamepad(player, states[size_t(player)])) {
            pads[size_t(player)] = &states[size_t(player)];
            hasPad = true;
        }
    // Left alone while nothing can have changed, as this is every millisecond.
    if (changed || hasPad || _hadPad)
        _controls.controllers(pads);
    _hadPad = hasPad;
}

void Platform::show(const Surface &picture) {
    // Again after this long even if nothing has changed, for the window's sake.
    constexpr uint64_t kShowAgainMs = 100;
    const uint64_t now = _sys.getMillis();
    if (picture.pixels != _shown) {
        _shown = picture.pixels;
        _frame = frameOf(picture);
    } else if (now - _shownAt < kShowAgainMs) {
        return;
    }
    _shownAt = now;
    _sys.updateScreen(_frame);
}

void Platform::play(TuneId id) {
    if (!_mixer)
        return;
    const Tune &tune = _program.tune(id);
    std::shared_ptr<const audio::Sound> &sound = _tunes[size_t(id)];
    if (!sound) {
        std::vector<audio::SpeakerNote> notes;
        for (const Tune::Note &note : tune.notes)
            notes.push_back({note.divisor, note.ticks * int(kGameTickClocks)});
        sound = std::make_shared<const audio::Sound>(audio::renderSpeaker(notes, _mixer->outputRate()));
    }
    _mixer->stop(_playing);
    _playing = _mixer->play(sound, audio::SoundType::kEffects, audio::kMaxVolume, 0, tune.loops);
}

} // namespace reluva::familyfeud
