// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/galaxy/status.h"

#include "engines/keen/galaxy/canvas.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/session.h"

#include <algorithm>
#include <string>

namespace reluva::keen::galaxy {

namespace {

constexpr int kGlyph = 8;
constexpr uint8_t kBlack = 0;
constexpr uint8_t kGrey = 7;
constexpr uint8_t kWhite = 15;

// The window's place once it's down, in pixels.
constexpr int kLeft = 0x40;
constexpr int kTop = 0x10;
constexpr int kWidth = 0xc0;
constexpr int kHeight = 0x98;

// Draws it (0x7bf1).
void drawWindow(const Game &game, Canvas &canvas) {
    const Words &words = game.episode.words;
    const Progress &progress = game.progress;

    constexpr int kFrame = 0x36; // the glyph of its top left corner; the others follow, row by row
    const int right = kLeft + kWidth - kGlyph;
    const int bottom = kTop + kHeight - kGlyph;
    canvas.glyph(kFrame, kLeft, kTop);
    canvas.glyph(kFrame + 6, kLeft, bottom);
    for (int x = kLeft + kGlyph; x < right; x += kGlyph) {
        canvas.glyph(kFrame + 1, x, kTop);
        canvas.glyph(kFrame + 7, x, bottom);
    }
    canvas.glyph(kFrame + 2, right, kTop);
    canvas.glyph(kFrame + 8, right, bottom);
    for (int y = kTop + kGlyph; y < bottom; y += kGlyph) {
        canvas.glyph(kFrame + 3, kLeft, y);
        canvas.glyph(kFrame + 5, right, y);
    }
    canvas.fill({kLeft + kGlyph, kTop + kGlyph, kWidth - 2 * kGlyph, kHeight - 2 * kGlyph}, kGrey);

    // The two columns.
    constexpr int kFirst = 0x50;
    constexpr int kSecond = 0xb0;
    constexpr int kColumn = 0x40;
    const auto centred = [&](uint16_t text, int x, int y, int width) {
        canvas.setArea({x, y, width, 0});
        canvas.printCentred(game.words(text));
    };
    const auto number = [&](int32_t value, int x, int y, int digits) {
        constexpr int kBlank = 0x29;
        constexpr int kZero = 0x2a;
        const std::string text = std::to_string(value);
        const int blanks = std::max(digits - int(text.size()), 0);
        for (int i = 0; i < digits; ++i)
            canvas.glyph(i < blanks ? kBlank : text[size_t(i - blanks)] - '0' + kZero, x + i * kGlyph, y);
    };

    constexpr int kWhole = 0xa0;
    centred(words.location, kFirst, 0x1c, kWhole);
    canvas.fill({0x4f, 0x26, 0xa2, 0x14}, kWhite);
    const std::string name = game.data.program.farText(isBelow(game) ? size_t(words.belowName)
                                                                     : words.levelNames + size_t(progress.level) * 4);
    canvas.setArea({kFirst, (0x14 - canvas.measure(name).height) / 2 + 0x26, kWhole, 0});
    canvas.printCentred(name);

    centred(words.score, kFirst, 0x3d, kColumn);
    canvas.fill({0x4f, 0x47, 0x42, 0xa}, kBlack);
    number(progress.score, kFirst, 0x48, 8);
    centred(words.extra, kSecond, 0x3d, kColumn);
    canvas.fill({0xaf, 0x47, 0x42, 0xa}, kBlack);
    number(progress.nextLife, kSecond, 0x48, 8);

    // Those rescued, or in the same place the keycard.
    constexpr int kOwnPicture = 0x28;
    if (words.rescued != 0) {
        centred(words.rescued, kFirst, 0x55, kColumn);
        canvas.fill({0x4f, 0x5f, 0x42, 0xa}, kBlack);
        for (int i = 0; i < progress.rescued; ++i)
            canvas.glyph(kOwnPicture, kFirst + i * kGlyph, 0x60);
    } else {
        canvas.write(kFirst, 0x5c, game.words(words.keycard));
        canvas.fill({0x87, 0x5b, 0xa, 0xa}, kBlack);
        if (progress.gear)
            canvas.glyph(kOwnPicture, 0x88, 0x5c);
    }
    centred(words.level, kSecond, 0x55, kColumn);
    canvas.fill({0xaf, 0x5f, 0x42, 0xa}, kWhite);
    if (progress.difficulty != Difficulty::kNone)
        centred(words.difficulties[size_t(progress.difficulty) - 1], kSecond, 0x60, kColumn);

    canvas.write(kFirst, 0x70, game.words(words.keys));
    canvas.fill({0x77, 0x6f, 0x22, 0xa}, kBlack);
    constexpr int kKey = 0x24;
    for (size_t i = 0; i < progress.keys.size(); ++i)
        if (progress.keys[i])
            canvas.glyph(kKey + int(i), 0x78 + int(i) * kGlyph, 0x70);
    canvas.write(kSecond, 0x70, game.words(words.ammo));
    canvas.fill({0xd7, 0x6f, 0x1a, 0xa}, kBlack);
    number(progress.shots, 0xd8, 0x70, 3);

    canvas.write(kFirst, 0x80, game.words(words.keens));
    canvas.fill({0x7f, 0x7f, 0x12, 0xa}, kBlack);
    number(progress.lives, 0x80, 0x80, 2);
    canvas.write(kSecond, 0x80, game.words(words.drops));
    canvas.fill({0xe0, 0x7f, 0x10, 0xa}, kBlack);
    number(progress.drops, 0xe0, 0x80, 2);

    if (words.wetsuit != 0) {
        canvas.fill({0x4f, 0x8f, 0x42, 0xa}, kWhite);
        centred(progress.gear ? words.wetsuit : words.noWetsuit, kFirst, 0x90, kColumn);
    }
    const int picturesLeft = words.wetsuit != 0 ? 0xa0 : 0x78;
    constexpr std::array<int, 2> kPictureRows = {0x48, 0x52};
    constexpr int kPictureColumns = 10;
    for (size_t row = 0; row < kPictureRows.size(); ++row)
        for (int i = 0; i < kPictureColumns; ++i)
            canvas.glyph(kPictureRows[row] + i, picturesLeft + i * kGlyph, 0x8c + int(row) * kGlyph);
}

} // namespace

void showStatus(Game &game) {
    // How far down its bottom goes, how far it's down at once, and how much a tick of the clock moves it.
    constexpr int kDown = kTop + kHeight;
    constexpr int kFirst = 0x10;
    constexpr int kSpeed = 8;
    constexpr int kSoundDown = 0x22;
    constexpr int kSoundUp = 0x23;
    // What it hangs on, and what's left of it (0x80f3).
    const size_t post = game.episode.screens.box + 1;
    constexpr int kPostLeft = 0x28;
    const size_t rope = post + 1;
    constexpr int kRopeLeft = 0x88;
    constexpr int kPostLength = 0x48;

    const Page under = game.page;
    Page whole = under;
    Canvas canvas(game.console, game.data.graphics, whole);
    drawWindow(game, canvas);
    canvas.setPage(game.page);
    const auto show = [&](int bottom) {
        game.page = under;
        if (bottom > kHeight)
            canvas.picture(rope, kRopeLeft, bottom - kDown);
        const int rows = std::min(bottom, kHeight);
        const int left = kLeft + (under.panX() & kGlyph);
        game.page.copy(whole, left, under.panY() + kDown - rows, kWidth, rows, under.panY() + bottom - rows);
        if (bottom >= kPostLength)
            canvas.picture(post, kPostLeft, bottom - kDown);
        canvas.show();
    };
    const auto slide = [&](int from, int to) {
        uint32_t then = game.console.clock();
        for (int bottom = from;;) {
            show(bottom);
            if (bottom == to)
                return;
            game.console.frames(1);
            const uint32_t now = game.console.clock();
            const int by = int(now - then) * kSpeed;
            then = now;
            bottom = to > bottom ? std::min(bottom + by, to) : std::max(bottom - by, to);
        }
    };
    game.console.play(kSoundDown);
    slide(kFirst, kDown);
    game.console.forgetKeys();
    game.console.waitForKey();
    game.console.play(kSoundUp);
    slide(kHeight, 0);
    game.console.forgetKeys();
}

} // namespace reluva::keen::galaxy
