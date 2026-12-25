// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/noid/game/fade.h"

#include "common/random.h"

#include <algorithm>

namespace reluva::noid {

namespace {

constexpr int kColumn = 4; // pixels in a column, and in the rows' steps across
constexpr int kColumns = kScreenW / kColumn;

// The dissolve copies eight pixels of one plane at a time, in the order of
// a generator with no other use. It has 32,768 to copy, some of them below
// the screen, and doesn't wait between them (02ba:094a).
constexpr uint32_t kSpecks = 0x8000;
constexpr uint32_t kCgaSpecks = 0x4000;
constexpr int kDissolveSteps = 64;

} // namespace

Fade::Fade(FadeKind kind, const Picture &to, uint32_t &random) : _kind(kind), _to(&to), _random(&random) {
    if (_kind == FadeKind::kTitle)
        for (uint8_t &speck : _lines)
            speck = uint8_t(random::borlandRand(random));
}

int Fade::steps() const {
    switch (_kind) {
    case FadeKind::kDissolve:
        return kDissolveSteps;
    case FadeKind::kRowsInward:
    case FadeKind::kRowsOutward:
        return kScreenH / 2 + 1;
    case FadeKind::kColumnsFalling:
    case FadeKind::kColumnsRising:
    case FadeKind::kInterleaved:
        return kScreenH;
    case FadeKind::kColumnsInward:
    case FadeKind::kColumnsOutward:
        return kColumns / 2;
    case FadeKind::kRowsFromLeft:
    case FadeKind::kRowsFromRight:
        return kColumns;
    case FadeKind::kDiagonal:
        return kColumns + 1; // the last is the two rows left over
    case FadeKind::kTitle:
        return 269;
    }
    return 0;
}

// The game sets its fades' pace by how fast the PC is, and gets it wrong on
// one much faster than it was written for. These were timed in DOSBox at
// 3,000 cycles, where its own milliseconds come out true. But for the
// dissolve, they're the same with either card.
int Fade::stepMicros() const {
    switch (_kind) {
    case FadeKind::kDissolve:
        return _to->card == Card::kCga ? 2950 : 10800; // half as many, and copied without choosing a plane
    case FadeKind::kRowsInward:
    case FadeKind::kRowsOutward:
        return 21100;
    case FadeKind::kColumnsFalling:
    case FadeKind::kColumnsRising:
        return 25500;
    case FadeKind::kInterleaved:
        return 14300;
    case FadeKind::kColumnsInward:
    case FadeKind::kColumnsOutward:
        return 64500;
    case FadeKind::kRowsFromLeft:
    case FadeKind::kRowsFromRight:
        return 52500;
    case FadeKind::kDiagonal:
        return 42600;
    case FadeKind::kTitle:
        return 6200;
    }
    return 0;
}

// How far a row or column goes this time: 1 to 3, or whatever is left at the end.
int Fade::moreOf(int line, int length) {
    const int at = _lines[size_t(line)];
    return at < length - 3 ? random::borlandRand(*_random) % 3 + 1 : length - at;
}

void Fade::dissolve(Picture &screen) {
    if (screen.card == Card::kCga) {
        dissolveCga(screen);
        return;
    }
    for (uint32_t i = 0; i < kSpecks / kDissolveSteps; ++i) {
        nextSpeck();
        const uint8_t plane = uint8_t(1u << (_speck & 3));
        const size_t at = size_t((_speck & (kSpecks - 1)) >> 2) * 8;
        for (size_t p = at; p < at + 8 && p < screen.pixels.size(); ++p)
            screen.pixels[p] = uint8_t((screen.pixels[p] & ~plane) | (_to->pixels[p] & plane));
    }
}

// The CGA's copies a byte, four pixels, at a time, and has 16,384 to copy.
// The odd rows are in the second half of them (02ba:0903).
void Fade::dissolveCga(Picture &screen) {
    constexpr uint32_t kHalf = kCgaSpecks / 2;
    for (uint32_t i = 0; i < kCgaSpecks / kDissolveSteps; ++i) {
        nextSpeck();
        const uint32_t byte = _speck & (kCgaSpecks - 1);
        const int row = int(byte % kHalf / kColumns * 2 + byte / kHalf);
        const int x = int(byte % kHalf % kColumns) * kColumn;
        if (row < screen.h)
            std::copy_n(&_to->pixels[size_t(row * screen.w + x)], kColumn, &screen.at(x, row));
    }
}

void Fade::nextSpeck() {
    _speck = _speck * 0x015a4e35u + 1u;
}

// Every other eight pixels, from the row down to the third below it: it
// copies twice as many as it means to, but the rest is off the screen or
// due soon (0dc1:016b). The CGA's goes by fours, and copies just those of
// the row (0c7b:000c).
void Fade::interleave(Picture &screen) {
    const int cell = cellOf(screen.card);
    const int most = screen.card == Card::kCga ? kColumns / 2 : 80;
    const auto copy = [&](int row, int from) {
        for (int i = 0; i < most; ++i) {
            const size_t at = size_t(row * kScreenW + (from + i * 2) * cell);
            for (size_t p = at; p < at + size_t(cell) && p < screen.pixels.size(); ++p)
                screen.pixels[p] = _to->pixels[p];
        }
    };
    copy(_step, 0);
    copy(kScreenH - 1 - _step, 1);
}

bool Fade::step(Picture &screen) {
    if (done())
        return false;
    const auto area = [&](int x, int y, int w, int h) { copyArea(screen, *_to, x, y, w, h); };
    const int i = _step;
    switch (_kind) {
    case FadeKind::kDissolve:
        dissolve(screen);
        break;
    case FadeKind::kRowsInward:
        area(0, i, kScreenW, 1);
        area(0, kScreenH - i, kScreenW, 1);
        break;
    case FadeKind::kRowsOutward:
        area(0, kScreenH / 2 - i, kScreenW, 1);
        area(0, kScreenH / 2 + i, kScreenW, 1);
        break;
    case FadeKind::kColumnsFalling:
    case FadeKind::kColumnsRising:
        for (int column = 0; column < kColumns; ++column) {
            const int more = moreOf(column, kScreenH);
            const int at = _lines[size_t(column)];
            area(column * kColumn, _kind == FadeKind::kColumnsFalling ? at : kScreenH - at - more, 1, more);
            _lines[size_t(column)] = uint8_t(at + more);
        }
        break;
    case FadeKind::kInterleaved:
        interleave(screen);
        break;
    case FadeKind::kColumnsInward:
        area(i * kColumn, 0, 1, kScreenH);
        area((kColumns - 1 - i) * kColumn, 0, 1, kScreenH);
        break;
    case FadeKind::kColumnsOutward:
        area((kColumns / 2 - 1 - i) * kColumn, 0, 1, kScreenH);
        area((kColumns / 2 + i) * kColumn, 0, 1, kScreenH);
        break;
    case FadeKind::kRowsFromLeft:
    case FadeKind::kRowsFromRight:
        for (int row = 0; row < kScreenH; ++row) {
            const int more = moreOf(row, kColumns);
            const int at = _lines[size_t(row)];
            area((_kind == FadeKind::kRowsFromLeft ? at : kColumns - at - more) * kColumn, row, more * kColumn, 1);
            _lines[size_t(row)] = uint8_t(at + more);
        }
        break;
    case FadeKind::kDiagonal:
        if (i == kColumns) {
            area(0, kScreenH - 2, kScreenW, 2);
            break;
        }
        area(i * kColumn, 0, 1, i * 2);
        area((kColumns - 1 - i) * kColumn, (kColumns - 1 - i) * 2, 1, i * 2);
        area(0, 158 + i / 2, kScreenW, 1);
        break;
    case FadeKind::kTitle:
        // A row more joins in at each step.
        for (int row = 0; row <= i && row < kScreenH; ++row) {
            uint8_t &speck = _lines[size_t(row)];
            speck = uint8_t(speck * 0x35 + 1);
            area(((speck & 63) + 8) * kColumn, row, 1, 1);
        }
        break;
    }
    ++_step;
    return true;
}

} // namespace reluva::noid
