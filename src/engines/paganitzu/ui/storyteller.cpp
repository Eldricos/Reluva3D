// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/storyteller.h"

#include "common/random.h"
#include "engines/paganitzu/ui/boxes.h"

#include <cstddef>
#include <optional>
#include <string>

namespace reluva::paganitzu {

Storyteller::Storyteller(Scene &scene) : _scene(scene), _console(scene.console()), _screen(scene.screen()) {
}

// 0x599 in paga3.018, for Part 3
void Storyteller::clearAway() {
    if (!_screen.isCga() || _scene.art().part == 1) {
        _scene.startAnew();
        return;
    }
    if (_scene.art().part == 2) {
        _scene.wipe();
        return;
    }
    const auto wipe = [&](int y) { _screen.fill({0, y, 320, y + 1}, ega::kBlack); };
    constexpr int kLinesAtOnce = 20;
    for (int y = 0; y < 200; y += 2) {
        wipe(y);
        wipe(199 - y);
        if (y % kLinesAtOnce == 0)
            _console.pause(kSeenMs);
    }
}

void Storyteller::still(std::string_view picture, Point at) {
    clearAway();
    if (_screen.isCga()) {
        _scene.appear(_scene.art().part == 1 ? Reveal::kFromRight : Reveal::kScattered, load(picture), at);
        return;
    }
    _screen.picture(load(picture), at);
    _scene.fadeIn();
}

/** Letter by letter, a tick for each that isn't a digit or sign (0x4a52); erasing takes as long. */
void Storyteller::write(int message, bool erases) {
    for (const MessageLine &line : _scene.art().messages.message(size_t(message))) {
        Point pen(line.x, line.y);
        for (const char letter : line.text) {
            _screen.write(std::string(1, letter), pen,
                          erases ? Ink(ega::kBlack) : Ink(uint8_t(line.egaColor), uint8_t(line.cgaColor)));
            if (letter >= 'A' && letter <= 'Z')
                _console.delay(1);
        }
    }
}

void Storyteller::sayFor(int message, int seconds) {
    say(message);
    _scene.wait(seconds);
}

void Storyteller::sayOnce(int message, int seconds) {
    sayFor(message, seconds);
    unsay(message);
}

bool Storyteller::askAgain(std::array<int, 2> toRead, int question) {
    constexpr Rect kBox(59, 50, 260, 151);
    for (const int message : toRead) {
        openBox(_screen, _console, kBox);
        sayFor(message, 9);
    }
    openBox(_screen, _console, kBox);
    say(question);
    _console.setTyping(true);
    std::optional<bool> again;
    while (!again && !_console.isLeaving()) {
        const char answer = _console.controls().takeCharacter().value_or(0);
        if (answer == 'y' || answer == 'Y' || _console.controls().take(Command::kSelect))
            again = true;
        if (answer == 'n' || answer == 'N' || answer == '\x1b' || _console.controls().take(Command::kBack))
            again = false;
        _console.pause(1);
    }
    _console.setTyping(false);
    return again.value_or(false);
}

void Storyteller::lightning(std::string_view pattern) {
    for (const char part : pattern) {
        if (part == 'f')
            flash();
        else if (part == 't')
            thunder();
        else
            _console.delay(1);
    }
}

/** The background is white for as long as the crackle holds the program (0755:234b). */
void Storyteller::flash() {
    constexpr int kCrackles = 10;
    std::array<Beep, size_t(kCrackles) * 2> beeps;
    for (size_t i = 0; i < beeps.size(); ++i)
        beeps.at(i) = {(i % 2 ? 350 : 140) + int(random::below(_scene.random(), 100)), 0.05f};
    _console.lightUp(true);
    _console.pause(kSeenMs);
    _console.play(beeps);
    _console.lightUp(false);
}

// 0755:2455
void Storyteller::thunder() {
    constexpr int kRumbles = 75;
    std::array<Beep, size_t(kRumbles) * 2> beeps;
    for (size_t i = 0; i < beeps.size(); ++i)
        beeps.at(i) = i % 2 ? Beep{100 + int(random::below(_scene.random(), 100)), 0.05f}
                            : Beep{40 + int(random::below(_scene.random(), 5)), 0.05f};
    _console.play(beeps);
}

} // namespace reluva::paganitzu
