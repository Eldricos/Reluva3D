// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/game/session.h"

#include "common/random.h"
#include "engines/noid/game_data.h"

#include <algorithm>
#include <vector>

namespace reluva::noid {

namespace {

constexpr int64_t kMillisecond = 1000;
constexpr int64_t kSecond = 1000000;
constexpr int kFrameTicks = 2;

// What the screen is filled with before the title comes: 170 as the
// program has it, of which the EGA takes the low four bits (02ba:0afb).
constexpr uint8_t kTitleGreen = 10;

// The scene of the Noid laughing: its second picture is a part of the first.
constexpr const char *kLaughFile = "BNOID.XYZ";
constexpr int kLaughX = 80;
constexpr int kLaughY = 2;
constexpr int kLaughs = 4;

Picture fullScreen(const Picture *picture) {
    Picture screen = Picture::blank(kScreenW, kScreenH);
    if (picture)
        copyPicture(screen, *picture, 0, 0);
    return screen;
}

} // namespace

void Session::run() {
    while (!_console.left()) {
        _playing = false;
        showTitle();
        if (_console.takeKey() == Command::kQuit)
            _console.leave();
        if (!_console.left())
            play();
    }
}

void Session::fadeTo(const Picture &to, FadeKind kind) {
    Fade fade(kind, to, _random);
    while (!_console.left()) {
        _console.wait(fade.stepMicros());
        if (fade.endsOnKey() && _console.hasKey()) {
            _console.screen() = to;
            break;
        }
        if (!fade.step(_console.screen()))
            break;
    }
}

void Session::fadeTo(const Picture &to) {
    fadeTo(to, FadeKind(random::borlandRand(_random) % kDrawnFades));
}

// Whether a key came within that time, asked ten times a second. It stays
// to be taken.
bool Session::waitForKey(int seconds) {
    for (int i = 0; i < seconds * 10 && !_console.hasKey() && !_console.left(); ++i)
        _console.wait(kSecond / 10);
    return _console.hasKey() || _console.left();
}

// Shows the credits, the title and the Noid over and over, until a key is
// pressed at one of the last two (02ba:09e6). It's left for run().
void Session::showTitle() {
    _console.screen() = Picture::blank(kScreenW, kScreenH);
    while (!_console.left()) {
        credits();
        if (title() || laugh())
            return;
    }
}

// A key there only skips to the title.
void Session::credits() {
    const Picture screen = fullScreen(_data.picture("CREDITS.XYZ"));
    fadeTo(screen, FadeKind::kInterleaved);
    if (waitForKey(15) && _console.takeKey() == Command::kQuit)
        _console.leave();
}

bool Session::title() {
    Picture &shown = _console.screen();
    std::fill(shown.pixels.begin(), shown.pixels.end(), kTitleGreen);
    const Picture screen = fullScreen(_data.picture("NTITLE.XYZ"));
    fadeTo(screen, FadeKind::kTitle);
    fadeTo(screen, FadeKind::kColumnsOutward);
    return waitForKey(10);
}

// 02ba:0c36. Keys pressed during the laughter are lost.
bool Session::laugh() {
    const Picture quiet = fullScreen(_data.picture(kLaughFile, 0));
    Picture laughing = quiet;
    if (const Picture *p = _data.picture(kLaughFile, 1))
        copyPicture(laughing, *p, kLaughX, kLaughY);
    fadeTo(quiet);
    for (size_t i = 0; i < size_t(kLaughs) * 2; ++i) {
        _console.screen() = i % 2 ? laughing : quiet;
        // As long as each laugh takes to play.
        const size_t bits = i < _data.laughs.size() ? _data.laughs[i].size() * 8 : 0;
        _console.wait(int64_t(double(bits) * double(kSecond) / kSpeakerBitRate));
    }
    _console.wait(kSecond / 2);
    _console.dropKeys();
    return waitForKey(3);
}

void Session::play() {
    random::borlandRand(_random); // floor 29's access code (0299:0201)
    _game.start();
    _playing = true;
    fadeTo(_game.arrival());
    _console.dropKeys();
    while (!_console.left()) {
        const std::vector<Command> commands = _console.takeKeys();
        for (const Command command : commands) {
            if (command == Command::kHelp)
                showBox("HELPSCR.XYZ");
            else if (command == Command::kPause)
                pause();
            else if (command == Command::kQuit)
                return _console.leave();
        }
        const Picture behind = _game.picture(false);
        if (_game.step(commands)) {
            _console.screen() = behind;
            fadeTo(_game.arrival());
            _console.dropKeys();
        }
        _console.screen() = _game.picture();
        _console.waitTicks(kFrameTicks);
    }
}

void Session::pause() {
    _console.takeKey();
    _console.dropKeys();
    _console.waitTicks(kFrameTicks);
}

// A box in the middle of the screen, until a key is pressed (0069:1907).
void Session::showBox(const char *file) {
    const Picture *box = _data.picture(file);
    if (!box)
        return;
    const Picture under = _console.screen();
    Picture over = under;
    copyPicture(over, *box, (kScreenW - box->w + 1) / 2, (kScreenH - box->h) / 2);
    fadeTo(over);
    _console.takeKey();
    _console.dropKeys();
    fadeTo(under);
    _console.waitTicks(1);
}

} // namespace reluva::noid
