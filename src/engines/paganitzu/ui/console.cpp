// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/console.h"

#include "audio/pc_speaker.h"
#include "common/settings.h"
#include "engines/paganitzu/formats/pictures.h"

#include <algorithm>

namespace reluva::paganitzu {

namespace {

constexpr uint64_t kFrameMs = 16;     // between two pictures shown, at least
constexpr uint64_t kLateFrameMs = 50; // the same for a game that's late
constexpr uint64_t kLongestMs = 5;    // between two looks at the controls

constexpr uint64_t clocksIn(uint64_t milliseconds) {
    return milliseconds * audio::kPcTimerClock / 1000;
}

// Showing a picture can take as long as the screen's own frame, which many of the game's moves are shorter than.
// They go on from when the last was due then, unless something else held the game.
constexpr uint64_t kOnTime = clocksIn(2);
constexpr uint64_t kCaughtUp = clocksIn(50);

} // namespace

Console::Console(System &system, const GameTarget &target, int part, const Surface &screen, Display display)
    : _system(system), _target(target), _screen(screen), _mixer(system.audioRate()), _speaker(part),
      _controls(part, target.settings), _display(display) {
    _mixer.setMasterVolume(settings::volume(target.settings, settings::kMasterVolume));
}

Console::~Console() {
    if (_isHeard)
        _system.stopAudio();
}

Error Console::open() {
    if (Error err = _system.initGraphics(_screen.w, _screen.h, PixelFormat::kCLUT8))
        return err;
    setColors(kOwnColors);
    setCgaColors(CgaColors::kPlay);
    _system.setWindowTitle("Reluva - " + _target.description);
    _isHeard = !audio::startMixerOutput(_system, _mixer);
    if (_isHeard)
        _speaker.playThrough(_mixer);
    return Error::success();
}

uint64_t Console::clock() const {
    return _system.getMillis() * uint64_t(audio::kPcTimerClock) / 1000;
}

void Console::waitForClock(uint64_t clock) {
    while (true) {
        readControls();
        if (_leaving)
            return;
        show(this->clock() > clock + kOnTime);
        const uint64_t now = this->clock();
        _due = clock;
        if (now >= clock)
            return;
        const uint64_t left = ((clock - now) * 1000 + audio::kPcTimerClock - 1) / audio::kPcTimerClock;
        _system.delayMillis(uint32_t(std::min(left, kLongestMs)));
    }
}

void Console::pause(int milliseconds) {
    const uint64_t now = clock();
    const bool isLate = now > _due + kOnTime && now < _due + kCaughtUp;
    waitForClock((isLate ? _due : now) + clocksIn(uint64_t(milliseconds)));
}

Console::Answer Console::waitForKey(int ticks) {
    _controls.forget();
    return wait(ticks, false);
}

Console::Answer Console::nextKey(int ticks) {
    return wait(ticks, true);
}

Console::Answer Console::wait(int ticks, bool forAnyKey) {
    const uint64_t until = tick() + uint64_t(ticks);
    while (true) {
        if (_controls.take(Command::kBack))
            return Answer::kBack;
        if (forAnyKey ? _controls.takeAnyKey() : _controls.take(Command::kSelect))
            return Answer::kSelect;
        if (_leaving || (ticks != 0 && tick() >= until))
            return Answer::kNone;
        pause(int(kLongestMs));
    }
}

void Console::setColors(const Colors &colors) {
    if (_display == Display::kCga)
        return;
    _colors = colors;
    std::array<Color, 16> shown;
    std::ranges::transform(colors, shown.begin(), [](uint8_t color) { return displayColors(Display::kEga)[color]; });
    _system.setPalette(shown.data(), 0, int(shown.size()));
}

void Console::setColor(int which, int shownAs) {
    Colors colors = _colors;
    colors.at(size_t(which)) = uint8_t(shownAs);
    if (colors != _colors)
        setColors(colors);
}

void Console::setCgaColors(CgaColors colors) {
    _cgaColors = colors;
    showCgaColors(0);
}

void Console::showCgaColors(uint8_t background) {
    if (_display != Display::kCga)
        return;
    std::array<uint8_t, 4> shown{background, 2, 4, 6}; // of EGA's
    if (_cgaColors != CgaColors::kPlay)
        shown = _cgaColors == CgaColors::kBright ? std::array<uint8_t, 4>{background, 11, 13, 15}
                                                 : std::array<uint8_t, 4>{background, 3, 5, 7};
    std::array<Color, 4> colors;
    std::ranges::transform(shown, colors.begin(), [](uint8_t color) { return displayColors(Display::kEga)[color]; });
    _system.setPalette(colors.data(), 0, int(colors.size()));
}

void Console::lightUp(bool on) {
    const uint8_t background = on ? 15 : 0;
    setColor(0, background);
    showCgaColors(background);
}

void Console::play(SoundEffect effect) {
    const uint64_t now = clock();
    if (const uint64_t goesOn = _speaker.play(effect, now); goesOn > now)
        waitForClock(goesOn);
}

void Console::play(std::span<const Beep> beeps) {
    const uint64_t now = clock();
    if (const uint64_t goesOn = _speaker.play(beeps, now); goesOn > now)
        waitForClock(goesOn);
}

void Console::setTyping(bool on) {
    _system.setTextInput(on);
    _controls.setTyping(on);
}

void Console::readControls() {
    GamepadState pad;
    _controls.controller(_system.readGamepad(pad) ? &pad : nullptr);
    Event event;
    while (_system.pollEvent(event)) {
        if (event.type != EventType::kQuit && event.type != EventType::kReturnToLauncher) {
            _controls.event(event);
            continue;
        }
        const bool toLauncher = event.type == EventType::kReturnToLauncher;
        if (_system.confirmQuit(_target.description +
                                    " is still running. Anything since you last saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher))
            _leaving = true;
    }
}

void Console::show(bool isLate) {
    const uint64_t now = _system.getMillis();
    if (_shownAt && now < _shownAt + (isLate ? kLateFrameMs : kFrameMs))
        return;
    _system.updateScreen(_screen);
    _shownAt = std::max<uint64_t>(now, 1);
}

} // namespace reluva::paganitzu
