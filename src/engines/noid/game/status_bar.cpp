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
constexpr std::pair kScorePiece = {17, 0};
constexpr std::pair kPizzasPiece = {18, 72};
constexpr std::pair kAvoidersPiece = {19, 112};
constexpr std::pair kTimePiece = {20, 160};
constexpr std::pair kKeysPiece = {21, 232};
constexpr int kPizzaPicture = 22;
constexpr int kAvoiderPicture = 25;

void copy(Picture &screen, const GameData &data, const char *file, int index, int x, int y) {
    if (const Picture *p = data.picture(file, index))
        copyPicture(screen, *p, x, y);
}

void drawPiece(Picture &screen, const GameData &data, const std::pair<int, int> &piece) {
    copy(screen, data, "BACKGR.XYZ", piece.first, piece.second, kBarY);
}

void drawDigit(Picture &screen, const GameData &data, int digit, int x) {
    copy(screen, data, "FONT.XYZ", digit, x, kDigitsY);
}

} // namespace

void drawStatusBar(Picture &screen, const GameData &data, const Status &status) {
    drawPiece(screen, data, kScorePiece);
    drawPiece(screen, data, kTimePiece);
    drawScore(screen, data, status);
    drawPossessions(screen, data, status);
    drawTime(screen, data, status);
}

// Right-aligned, without zeros in front. Each digit goes over the last four
// pixels of the one before (07b5:008f).
void drawScore(Picture &screen, const GameData &data, const Status &status) {
    int place = kScoreDigits - 1;
    int unit = 1;
    for (; place > 0 && status.score / unit >= 10; --place)
        unit *= 10;
    for (; place < kScoreDigits; ++place, unit /= 10)
        drawDigit(screen, data, status.score / unit % 10, kScoreX + place * kDigitW);
}

// 07b5:018f.
void drawPossessions(Picture &screen, const GameData &data, const Status &status) {
    for (const auto &piece : {kPizzasPiece, kAvoidersPiece, kKeysPiece})
        drawPiece(screen, data, piece);
    for (int i = 0; i < std::min(status.lives - 1, 4); ++i)
        copy(screen, data, "BACKGR.XYZ", kPizzaPicture, 76 + i * 8, kIconsY);
    for (int i = 0; i < std::min(status.avoiders, 5); ++i)
        copy(screen, data, "BACKGR.XYZ", kAvoiderPicture, 116 + i * 8, kIconsY + i % 2 * 3);
    for (int i = 0; i < std::min(status.keys, 3); ++i) {
        if (const Picture *mask = data.picture("BACKGR.XYZ", kKeyMask))
            maskPicture(screen, *mask, 240 + i * 24, kIconsY);
        if (const Picture *key = data.picture("BACKGR.XYZ", kKeyPicture))
            addPicture(screen, *key, 240 + i * 24, kIconsY);
    }
}

// 07b5:075b.
void drawTime(Picture &screen, const GameData &data, const Status &status) {
    drawDigit(screen, data, status.minutes / 10, 164);
    drawDigit(screen, data, status.minutes % 10, 176);
    drawDigit(screen, data, status.seconds / 10, 200);
    drawDigit(screen, data, status.seconds % 10, 212);
}

} // namespace reluva::noid
