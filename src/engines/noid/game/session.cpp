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
constexpr int64_t kFlipTime = 16 * kMillisecond; // given the EGA to show its other screen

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

void Session::run(std::optional<int> floor) {
    if (floor)
        play(*floor);
    while (!_console.left()) {
        showTitle();
        if (_console.takeKey().command == Command::kQuit)
            _console.leave();
        if (!_console.left())
            play(kStreet);
    }
}

void Session::fadeTo(const Picture &to, FadeKind kind) {
    Fade fade(kind, to, _game.random());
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
    fadeTo(to, FadeKind(random::borlandRand(_game.random()) % kDrawnFades));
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
        if (title())
            return;
        laugh();
        if (waitForKey(3))
            return;
    }
}

// A key there only skips to the title.
void Session::credits() {
    const Picture screen = fullScreen(_data.picture("CREDITS.XYZ"));
    fadeTo(screen, FadeKind::kInterleaved);
    if (waitForKey(15) && _console.takeKey().command == Command::kQuit)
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
void Session::laugh() {
    const Picture quiet = fullScreen(_data.picture(kLaughFile, 0));
    Picture laughing = quiet;
    if (const Picture *p = _data.picture(kLaughFile, 1))
        copyPicture(laughing, *p, kLaughX, kLaughY);
    fadeTo(quiet);
    for (size_t i = 0; i < size_t(kLaughs) * 2; ++i) {
        _console.screen() = i % 2 ? laughing : quiet;
        hear(_data.laughs, i);
    }
    _console.wait(kSecond / 2);
    _console.dropKeys();
}

void Session::play(int floor) {
    _playing = true;
    _game.start(*this, floor);
    while (!_console.left() && _game.step(*this)) {
        _console.show(_game.screen());
        _console.wait(kFlipTime);
        _console.waitTicks(kFrameTicks);
    }
    _playing = false;
    _console.showOwn();
}

std::optional<Command> Session::key() {
    if (!_console.hasKey())
        return std::nullopt;
    const Command command = _console.takeKey().command;
    if (command == Command::kQuit)
        _console.leave();
    return command;
}

void Session::pause() {
    _console.takeKey();
    _console.dropKeys();
    _console.waitTicks(kFrameTicks);
}

// Nothing is heard yet, but it takes as long as if it were
// (docs/engines/noid/PLAN.md, phase 6).
void Session::hear(const std::vector<SpeakerSound> &sounds, size_t n) {
    const size_t bits = n < sounds.size() ? sounds[n].size() * 8 : 0;
    _console.wait(int64_t(double(bits) * double(kSecond) / kSpeakerBitRate));
}

void Session::effect(int n) {
    _console.show(_game.screen());
    hear(_data.effects, size_t(n));
}

// 0069:1907.
void Session::box(const Picture &picture) {
    _console.show(_game.screen());
    const Picture under = _console.screen();
    Picture over = under;
    copyPicture(over, picture, (kScreenW - picture.w + 1) / 2, (kScreenH - picture.h) / 2);
    fadeTo(over);
    _console.takeKey();
    _console.dropKeys();
    fadeTo(under);
    _console.waitTicks(1);
}

// The hand that takes the phone, and beside it the face of who's calling
// (086a:05e1).
void Session::bomb(int x, int y, int rounds) {
    constexpr int kFaceY = 50;
    const int faceX = x >= kScreenW / 2 ? 28 : 168;
    _console.show(_game.screen());
    const auto draw = [&](int picture, int left, int top) {
        if (const Picture *p = _data.picture("PHONE.XYZ", picture))
            copyPicture(_console.screen(), *p, left, top);
    };
    const auto hand = [&](int picture) { draw(picture, x - 32, y - 13); };
    const auto face = [&](int picture) { draw(picture, faceX, kFaceY); };

    _console.waitTicks(5);
    hand(4);
    for (int i = 0; i < 3; ++i) {
        _console.waitTicks(4);
        hand(5);
        _console.waitTicks(4);
        hand(6);
    }
    draw(16, faceX - 8, kFaceY - 11);
    _console.waitTicks(8);
    face(0);
    _console.waitTicks(18);
    for (int i = 0; i < 6; ++i) {
        face(i % 2);
        hand(5 + i % 2);
        hear(_data.laughs, size_t(i));
    }
    for (int round = 0; round < rounds; ++round) {
        for (const int i : {2, 3}) {
            _console.waitTicks(6);
            face(i);
        }
        hear(_data.effects, 3);
        hand(6);
        _console.waitTicks(2);
        for (const int i : {7, 7, 8, 8}) {
            hand(i);
            hear(_data.effects, size_t(i - 6));
        }
    }
    for (int i = 0; i < 8; ++i) {
        hand(8 + i);
        face(i % 2);
        hear(_data.laughs, size_t(i));
    }
    _console.waitTicks(11);
    face(0);
    _console.waitTicks(9);
}

// 0069:1de8. A new note each hundredth of a second.
void Session::avoider() {
    _console.show(_game.screen());
    for (int i = 0; i < 75; ++i) {
        random::borlandRand(_game.random());
        _console.wait(10 * kMillisecond);
    }
}

bool Session::lostPizza() {
    _console.show(_game.screen());
    _console.wait(kSecond);
    const bool laughs = !_console.hasKey();
    if (laughs)
        laugh();
    _console.dropKeys();
    return laughs;
}

void Session::arrive(const Picture &floor) {
    _console.show(_game.screen());
    fadeTo(floor);
    _console.dropKeys();
}

// Not in the middle, and it goes by itself (0069:1907).
void Session::gameOver() {
    _console.show(_game.screen());
    if (const Picture *box = _data.picture("GAMEOVER.XYZ")) {
        const Picture under = _console.screen();
        Picture over = under;
        copyPicture(over, *box, (kScreenW - box->w + 1) / 2 + 4, 100);
        fadeTo(over);
        waitForKey(10);
        fadeTo(under);
    }
    _console.dropKeys();
}

} // namespace reluva::noid
