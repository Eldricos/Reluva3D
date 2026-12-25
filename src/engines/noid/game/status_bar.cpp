// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/game/status_bar.h"

#include "engines/noid/game_data.h"

#include <algorithm>
#include <utility>

namespace reluva::noid {

namespace {

constexpr int kBarY = 180;
constexpr int kDigitsY = 183;
constexpr int kIconsY = 186;
constexpr int kDigitW = 12;
constexpr int kScoreX = 4;
constexpr int kScoreDigits = 5;

// The bar's pieces, by their place in BACKGR.XYZ, and where each starts (07b5:0533).
constexpr std::pair<int, int> kPieces[] = {{17, 0}, {18, 72}, {19, 112}, {20, 160}, {21, 232}};
constexpr int kPizzaPicture = 22;
constexpr int kAvoiderPicture = 25;

} // namespace

void drawStatusBar(Picture &screen, const GameData &data, const Status &status) {
    const auto copy = [&](const char *file, int index, int x, int y) {
        if (const Picture *p = data.picture(file, index))
            copyPicture(screen, *p, x, y);
    };
    const auto digit = [&](int n, int x) { copy("FONT.XYZ", n, x, kDigitsY); };

    for (const auto &[picture, x] : kPieces)
        copy("BACKGR.XYZ", picture, x, kBarY);

    // The score is right-aligned, without zeros in front. Each digit goes
    // over the last four pixels of the one before (07b5:008f).
    int place = kScoreDigits - 1;
    int unit = 1;
    for (; place > 0 && status.score / unit >= 10; --place)
        unit *= 10;
    for (; place < kScoreDigits; ++place, unit /= 10)
        digit(status.score / unit % 10, kScoreX + place * kDigitW);

    // 07b5:018f.
    for (int i = 0; i < std::min(status.lives - 1, 4); ++i)
        copy("BACKGR.XYZ", kPizzaPicture, 76 + i * 8, kIconsY);
    for (int i = 0; i < std::min(status.avoiders, 5); ++i)
        copy("BACKGR.XYZ", kAvoiderPicture, 116 + i * 8, kIconsY + i % 2 * 3);
    for (int i = 0; i < std::min(status.keys, 3); ++i) {
        if (const Picture *mask = data.picture("BACKGR.XYZ", kKeyMask))
            maskPicture(screen, *mask, 240 + i * 24, kIconsY);
        if (const Picture *key = data.picture("BACKGR.XYZ", kKeyPicture))
            addPicture(screen, *key, 240 + i * 24, kIconsY);
    }

    // 07b5:075b.
    digit(status.minutes / 10, 164);
    digit(status.minutes % 10, 176);
    digit(status.seconds / 10, 200);
    digit(status.seconds % 10, 212);
}

} // namespace reluva::noid
