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
// program has it (02ba:0afb), of which the EGA takes the low four bits,
// green, and the CGA the four pairs, red.
constexpr uint8_t kBeforeTitle = 170;

// The scene of the Noid laughing: its second picture is a part of the first.
constexpr const char *kLaughFile = "BNOID.XYZ";
constexpr int kLaughX = 80;
constexpr int kLaughY = 2;
constexpr int kLaughs = 4;

Picture fullScreen(const GameData &data, const char *file) {
    Picture screen = Picture::blank(kScreenW, kScreenH, data.card);
    if (const Picture *picture = data.picture(file))
        copyPicture(screen, *picture, 0, 0);
    return screen;
}

// Where a box goes in the middle of the screen.
int middleX(const Picture &picture) {
    return (kScreenW - picture.w + 1) / 2;
}

int middleY(const Picture &picture) {
    return (kScreenH - picture.h) / 2;
}

} // namespace

Session::Session(Console &console, const GameData &data, uint16_t seed, audio::Mixer *mixer, MusicDevice music)
    : _console(console), _data(data), _game(data, seed), _sound(mixer, data, music) {
    _console.setSound(&_sound);
}

Session::~Session() {
    _console.setSound(nullptr);
}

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

// The Hercules has no fades: the new screen is there at once.
void Session::fadeTo(const Picture &to, FadeKind kind) {
    if (_data.card == Card::kHercules) {
        _console.screen() = to;
        _console.refresh();
        return;
    }
    Fade fade(kind, to, _game.random());
    while (!_console.left() && !fade.done()) {
        _console.wait(fade.stepMicros());
        if (fade.endsOnKey() && _console.hasKey()) {
            _console.screen() = to;
            break;
        }
        fade.step(_console.screen());
    }
}

void Session::fadeTo(const Picture &to) {
    const bool fades = _data.card != Card::kHercules; // or nothing's drawn at random (02ba:0e76)
    fadeTo(to, FadeKind(fades ? random::borlandRand(_game.random()) % kDrawnFades : 0));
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
    if (_sound.musicOn())
        _sound.play(kStreet);
    _console.screen() = Picture::blank(kScreenW, kScreenH, _data.card);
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
    const Picture screen = fullScreen(_data, "CREDITS.XYZ");
    fadeTo(screen, FadeKind::kInterleaved);
    if (waitForKey(15) && _console.takeKey().command == Command::kQuit)
        _console.leave();
}

bool Session::title() {
    Picture &shown = _console.screen();
    std::fill(shown.pixels.begin(), shown.pixels.end(), kBeforeTitle & whiteOf(_data.card));
    const Picture screen = fullScreen(_data, "NTITLE.XYZ");
    fadeTo(screen, FadeKind::kTitle);
    fadeTo(screen, FadeKind::kColumnsOutward);
    return waitForKey(10);
}

// 02ba:0c36. Keys pressed during the laughter are lost.
void Session::laugh() {
    _sound.quiet();
    const Picture quiet = fullScreen(_data, kLaughFile);
    Picture laughing = quiet;
    if (const Picture *p = _data.picture(kLaughFile, 1))
        copyPicture(laughing, *p, kLaughX, kLaughY);
    fadeTo(quiet);
    for (size_t i = 0; i < size_t(kLaughs) * 2; ++i) {
        _console.screen() = i % 2 ? laughing : quiet;
        _console.refresh();
        hear(_data.laughs, i);
    }
    _sound.quiet();
    _console.wait(kSecond / 2);
    _console.dropKeys();
}

void Session::play(int floor) {
    _playing = true;
    _game.start(*this, floor);
    while (!_console.left() && _game.step(*this)) {
        _console.show(_game.screen());
        if (_data.card == Card::kEga)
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
    _sound.obey(command);
    return command;
}

void Session::refresh() {
    _console.show(_game.screen());
    _console.refresh();
}

void Session::pause() {
    _sound.quiet();
    _sound.holdMusic();
    _console.takeKey();
    _console.dropKeys();
    _sound.resumeMusic();
    _console.waitTicks(kFrameTicks);
}

void Session::hear(const std::vector<SpeakerSound> &sounds, size_t n) {
    if (n < sounds.size())
        _console.wait(_sound.sample(sounds[n]));
}

void Session::effect(int n) {
    _console.show(_game.screen());
    hear(_data.effects, size_t(n));
}

// It stays until `wait` is over (0069:1907). The Hercules's keeps it until
// the next frame, for what the game saves from under it is the box, drawn
// already.
template<typename Wait>
void Session::showBox(const Picture &picture, int x, int y, Wait wait) {
    _sound.quiet();
    _console.show(_game.screen());
    const Picture under = _console.screen();
    Picture over = under;
    copyPicture(over, picture, x, y);
    fadeTo(over);
    wait();
    _console.dropKeys();
    if (_data.card != Card::kHercules)
        fadeTo(under);
    _console.waitTicks(1);
}

void Session::box(const Picture &picture) {
    showBox(picture, middleX(picture), middleY(picture), [&] { _console.takeKey(); });
}

std::optional<int> Session::accessCode(const Picture &picture) {
    std::optional<int> code;
    showBox(picture, middleX(picture), middleY(picture), [&] { code = typeCode(); });
    // 000 is as good, for a cheat (0299:01a9).
    return _console.cheating() && code == 0 ? _game.code() : code;
}

// On the computer's screen, whose blank blinks where the next figure goes (0299:000b).
std::optional<int> Session::typeCode() {
    constexpr int kX = 180;
    constexpr int kY = 100;
    constexpr int kFigureW = 16;
    constexpr size_t kFigures = 3;
    constexpr int kFirstFigure = 10; // in FONT.XYZ, after the score's; and after them all, a blank
    constexpr int kBlank = 20;
    constexpr int kBlinkTicks = 9;

    std::vector<int> figures;
    int ticks = 0;
    const auto draw = [&](auto how, int picture) {
        if (const Picture *p = _data.picture("FONT.XYZ", picture))
            how(_console.screen(), *p, kX + int(figures.size()) * kFigureW, kY);
    };
    while (!_console.left()) {
        draw(copyPicture, kBlank);
        while (!_console.hasKey() && !_console.left()) {
            if (++ticks == kBlinkTicks) {
                ticks = 0;
                draw(invertPicture, kBlank);
                _console.refresh();
            }
            _console.waitTicks(1);
        }
        const uint32_t key = _console.takeKey().key;
        const bool onKeypad = key >= key::kKp0 && key <= key::kKp0 + 9;
        if (key == key::kEscape)
            return std::nullopt;
        if (key == key::kBackspace && !figures.empty()) {
            draw(copyPicture, kBlank);
            _console.refresh();
            figures.pop_back();
        } else if (((key >= '0' && key <= '9') || onKeypad) && figures.size() < kFigures) {
            const int figure = int(key - (onKeypad ? key::kKp0 : uint32_t('0')));
            draw(copyPicture, kFirstFigure + figure);
            _console.refresh();
            figures.push_back(figure);
        } else if ((key == key::kReturn || key == key::kKpEnter) && figures.size() == kFigures) {
            return figures[0] * 100 + figures[1] * 10 + figures[2];
        }
    }
    return std::nullopt;
}

// The hand that takes the phone, and beside it the face of who's calling
// (086a:05e1).
void Session::bomb(int x, int y, int rounds) {
    if (_sound.tonesOn())
        _sound.quiet();
    constexpr int kFaceY = 50;
    const int faceX = x >= kScreenW / 2 ? 28 : 168;
    _console.show(_game.screen());
    const auto draw = [&](int picture, int left, int top) {
        if (const Picture *p = _data.picture("PHONE.XYZ", picture))
            copyPicture(_console.screen(), *p, left, top);
    };
    const auto hand = [&](int picture) {
        draw(picture, x - 32, y - 13);
        _console.refresh();
    };
    const auto face = [&](int picture) {
        draw(picture, faceX, kFaceY);
        _console.refresh();
    };

    _console.refresh();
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

// 0069:1de8. A new tone each hundredth of a second.
void Session::avoider() {
    _console.show(_game.screen());
    for (int i = 0; i < 75; ++i) {
        if (_sound.tonesOn())
            _sound.tone(random::borlandRand(_game.random()) % 50 * 80);
        _console.wait(10 * kMillisecond);
    }
    _sound.quiet();
}

bool Session::lostPizza() {
    _console.show(_game.screen());
    _sound.holdMusic();
    _console.wait(kSecond);
    const bool laughs = !_console.hasKey();
    if (laughs)
        laugh();
    _console.dropKeys();
    return laughs;
}

void Session::arrive(const Picture &floor, std::optional<int> song) {
    _console.show(_game.screen());
    _sound.quiet();
    if (song)
        _sound.play(*song);
    _sound.resumeMusic();
    fadeTo(floor);
    _console.dropKeys();
}

// 086a:0c0d.
void Session::deliver(const Picture &scene) {
    constexpr int kDoorX = 120;
    constexpr int kDoorY = 9;
    constexpr int kTicks[] = {48, 52};
    _console.show(_game.screen());
    for (int i = 0; i < 2; ++i) {
        if (const Picture *p = _data.picture("FINAL.XYZ", i))
            copyPicture(_console.screen(), *p, kDoorX, kDoorY);
        _console.refresh();
        _console.waitTicks(kTicks[i]);
    }
    if (_sound.musicOn())
        _sound.play(kSongs - 1);
    _counted = 0;
    fadeTo(scene);
}

// With the Hercules the game doesn't wait, but copies the screen every
// eighth time (086a:0da4). It was timed as the fades were.
void Session::count() {
    constexpr int64_t kUnawaited = 1300;
    constexpr int kRefreshEvery = 8;
    _console.show(_game.screen());
    if (_data.card != Card::kHercules) {
        _console.wait(10 * kMillisecond);
        return;
    }
    _console.wait(kUnawaited);
    if (++_counted % kRefreshEvery == 0)
        _console.refresh();
}

// Beside the last scene until a key is pressed, or low on a floor for a
// while (0069:1907).
void Session::gameOver(bool won) {
    if (won)
        _console.wait(kSecond);
    if (const Picture *box = _data.picture("GAMEOVER.XYZ")) {
        if (won)
            showBox(*box, middleX(*box) + 80, middleY(*box) + 30, [&] { _console.takeKey(); });
        else
            showBox(*box, middleX(*box) + 4, 100, [&] { waitForKey(10); });
    }
}

} // namespace reluva::noid
