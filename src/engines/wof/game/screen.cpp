// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/screen.h"

#include "common/maths.h"
#include "common/random.h"
#include "engines/wof/game/shapes.h"
#include "graphics/cga.h"

#include <algorithm>
#include <cstddef>
#include <initializer_list>

namespace reluva::wof {

namespace {

// Where the program keeps the words that are always the same (docs/engines/wof/formats/menu-exe.md).
constexpr size_t kRoundWord = 0x6d9;
constexpr size_t kTableHead = 0x6f6;
constexpr size_t kTableColumns = 0x702;
constexpr size_t kTimeWord = 0x8ef;
constexpr size_t kWheelWord = 0x9f6;
constexpr size_t kExitWords = 0x929;
constexpr size_t kGoOnWords = 0x93a;
constexpr size_t kAnyOtherKey = 0x94f;
const std::array<std::vector<size_t>, kRounds> kWheelLines = {{
    {0xa0b, 0xa1e, 0xa2c, 0xa3a},
    {0xa47, 0xa5a, 0xa68},
    {0xa76, 0xa89, 0xa97},
}};

// The board's squares: the first's top left, the steps between them, and their size.
constexpr Point kBoard(56, 28);
constexpr int kSquareAcross = 16;
constexpr int kSquareDown = 15;
constexpr int kSquare = 13;
constexpr int kDots = 14;

// The score table's rows: the first's top, and the step between them.
constexpr int kTableTop = 147;
constexpr int kRowDown = 10;
constexpr int kBarHeight = 9;

constexpr Point kWheelAt(0, 124);
constexpr Point kWedgeAt(72, 122);

// Where the clock's words and its seconds go.
constexpr Point kTimeAt(115, 120);
constexpr int kSecondsX = 251;

// The first of the solving text's letters, and the steps between them.
constexpr Point kAnswer(137, 135);
constexpr int kAnswerAcross = 9;
constexpr int kAnswerDown = 10;

constexpr int kClapTicks = 16;
constexpr int kStepTicks = 8;

// The first place from which she leaves by the right (0x2756).
constexpr int kNearerRight = 37;

Point square(int column, int row) {
    return {kBoard.x + column * kSquareAcross, kBoard.y + row * kSquareDown};
}

Point answerAt(int column, int row) {
    return {kAnswer.x + column * kAnswerAcross, kAnswer.y + row * kAnswerDown};
}

int rowTop(int player) {
    return kTableTop + player * kRowDown;
}

} // namespace

int spinTicks(int step) {
    return int(maths::pow(24.0, (step + 50) / 143.0));
}

Screen::Screen(const GameData &data) : _data(data), _hostess(data.hostess) {
    draw::create(_surface, cga::kWidth, cga::kHeight);
}

// The board (0x1003).

void Screen::drawBoard(const std::array<std::string, kBoardRows> &rows, std::string_view category, int round,
                       uint32_t &seed) {
    draw::fill(_surface, kBlack);
    // An empty square, the same in every place.
    Surface empty;
    draw::create(empty, kSquare, kSquare);
    draw::frameRect(empty, 0, 0, kSquare, kSquare, kGreen);
    const auto inside = [&] { return 2 + random::msvcRand(seed) % 9; };
    for (int i = 0; i < kDots; ++i) {
        const int x = inside();
        const int y = inside();
        *draw::at(empty, x, y) = kGreen;
    }

    // Two rings, one over the other, and the black that joins and cuts them.
    for (const int x : {99, 217}) {
        fillRound(_surface, x, 56, 68, kYellow);
        fillRound(_surface, x, 56, 48, kBlack);
    }
    draw::fillRect(_surface, 106, 26, 93, 62, kBlack);
    draw::fillRect(_surface, 1, 97, 319, 13, kYellow);
    draw::fillRect(_surface, 0, 102, _surface.w, 98, kBlack);

    for (int row = 0; row < kBoardRows; ++row) {
        for (int column = 0; column < kBoardColumns; ++column) {
            const Point at = square(column, row);
            const char letter = rows[size_t(row)][size_t(column)];
            if (letter == ' ') {
                // Laid over the rings, where it reaches them, by mixing the two colours' bits.
                for (int y = 0; y < kSquare; ++y)
                    for (int x = 0; x < kSquare; ++x)
                        *draw::at(_surface, at.x + x, at.y + y) |= *draw::at(empty, x, y);
            } else if (letter == '-' || letter == '\'') {
                light(column, row);
                drawLetter(column, row, letter);
            } else {
                draw::fillRect(_surface, at.x, at.y, kSquare, kSquare, kYellow);
                draw::fillRect(_surface, at.x + 1, at.y + 1, kSquare - 2, kSquare - 2, kRed);
            }
        }
    }
    if (round >= 0 && round < kRounds) {
        write(_surface, 1, 9, word(kRoundWord), kRed, kNarrowSpaces);
        write(_surface, 17, 18, std::to_string(round + 1), kRed, kNarrowSpaces);
    }
    write(_surface, 220, 110, category, kRed, kNarrowSpaces);
    _hostess.enter(_surface);
}

void Screen::light(int column, int row) {
    const Point at = square(column, row);
    draw::fillRect(_surface, at.x, at.y, kSquare, kSquare, kYellow);
}

void Screen::drawLetter(int column, int row, char letter) {
    const Point at = square(column, row);
    write(_surface, at.x + 3, at.y + 9, std::string_view(&letter, 1), kBlack, kWideSpaces);
}

void Screen::drawAlphabet() {
    for (char letter = 'A'; letter <= 'Z'; ++letter)
        write(_surface, 1 + (letter - 'A') * 8, 110, std::string_view(&letter, 1), kYellow, kWideSpaces);
}

void Screen::eraseFromAlphabet(char letter) {
    write(_surface, 1 + (letter - 'A') * 8, 110, std::string_view(&letter, 1), kBlack, kWideSpaces);
}

// The scores (0x1722).

void Screen::drawScores(const Players &players) {
    draw::fillRect(_surface, 94, 112, 225, 65, kBlack);
    write(_surface, 206, 134, word(kTableHead), kYellow, kNarrowSpaces);
    write(_surface, 127, 144, word(kTableColumns), kYellow, kNarrowSpaces);
    for (int i = 0; i < int(players.size()); ++i) {
        const Player &player = players[size_t(i)];
        const int top = rowTop(i);
        drawName(players, i, false);
        drawScore(players, i);
        draw::fillRect(_surface, 246, top, 49, kBarHeight, kGreen);
        drawNumber(291, top, player.total);
        drawFreeSpins(players, i);
    }
}

void Screen::drawScore(const Players &players, int player) {
    draw::fillRect(_surface, 196, rowTop(player), 49, kBarHeight, kYellow);
    drawNumber(241, rowTop(player), players[size_t(player)].score);
}

void Screen::drawFreeSpins(const Players &players, int player) {
    const int spins = players[size_t(player)].freeSpins;
    draw::fillRect(_surface, 297, rowTop(player), 9, kBarHeight, spins > 0 ? kRed : kBlack);
    if (spins > 0)
        write(_surface, 298, rowTop(player) + 7, std::to_string(spins), kYellow, kWideSpaces);
}

void Screen::drawTurn(const Players &players, int current) {
    for (int i = 0; i < int(players.size()); ++i)
        drawName(players, i, i == current);
}

void Screen::drawName(const Players &players, int player, bool current) {
    const Ink bar = current ? kGreen : kRed;
    const Ink ink = current ? kRed : kGreen;
    draw::fillRect(_surface, 96, rowTop(player), 99, kBarHeight, bar);
    write(_surface, 102, rowTop(player) + 7, players[size_t(player)].name, ink, kNarrowSpaces);
    if (players[size_t(player)].computer)
        write(_surface, 184, rowTop(player) + 7, "*", ink, kWideSpaces);
}

// Dollars end at `right`; nothing is written for none.
void Screen::drawNumber(int right, int y, int number) {
    if (number <= 0)
        return;
    const std::string digits = std::to_string(number);
    write(_surface, right - 8 * int(digits.size()), y + 7, digits, kBlack, kWideSpaces);
}

// What's said (0x1a3d, 0x1a78, 0x1ac5).

void Screen::say(std::string_view text) {
    draw::fillRect(_surface, 96, 177, 211, 20, kYellow);
    write(_surface, 98, 190, text, kBlack, kNarrowSpaces);
}

void Screen::say(std::string_view first, std::string_view second) {
    draw::fillRect(_surface, 96, 177, 211, 20, kYellow);
    write(_surface, 97, 185, first, kBlack, kWideSpaces);
    write(_surface, 97, 194, second, kBlack, kWideSpaces);
}

void Screen::sayAtFoot(std::string_view first, std::string_view second) {
    draw::fillRect(_surface, 0, 179, _surface.w, 21, kYellow);
    write(_surface, 2, 187, first, kBlack, kWideSpaces);
    write(_surface, 2, 197, second, kBlack, kWideSpaces);
}

void Screen::clearSaid() {
    draw::fillRect(_surface, 96, 177, 211, 20, kBlack);
}

void Screen::answerQuestion(char letter, bool vowelAsked) {
    // The two questions' brackets are a letter apart (0x0452, 0x0969).
    write(_surface, vowelAsked ? 214 : 222, 190, std::string_view(&letter, 1), kBlack, kWideSpaces);
}

void Screen::mark(Choice choice) {
    // The choice's place in the text (0x2ac4).
    static constexpr std::array<Rect, 5> kPlaces = {{
        {159, 177, 195, 197},
        {206, 177, 252, 197},
        {264, 177, 305, 197},
        {208, 187, 218, 197},
        {248, 187, 258, 197},
    }};
    turnOver(_surface, kPlaces[size_t(choice) - 1]);
}

void Screen::markTotal(int player) {
    turnOver(_surface, {196, rowTop(player), 245, rowTop(player) + kBarHeight});
}

// The seconds left (0x2d34, 0x2da5).

void Screen::startClock(int seconds) {
    draw::fillRect(_surface, 95, 113, 221, 11, kBlack);
    write(_surface, kTimeAt.x, kTimeAt.y, word(kTimeWord), kRed, kNarrowSpaces);
    setClock(seconds);
}

void Screen::setClock(int seconds) {
    draw::fillRect(_surface, kSecondsX, kTimeAt.y - 6, 16, 8, kBlack);
    write(_surface, kSecondsX, kTimeAt.y, std::to_string(seconds), kRed, kNarrowSpaces);
}

void Screen::clearClock() {
    draw::fillRect(_surface, 115, 112, 181, 10, kBlack);
}

// The wheel.

void Screen::drawChecks() {
    // Slanting lines in turn (0x5509); one each way, they make checks.
    for (int y = 120; y < _surface.h; ++y)
        for (int x = 0; x < 94; ++x)
            *draw::at(_surface, x, y) = (x + y) % 2 ? kGreen : kRed;
}

void Screen::introduceWheel(int round) {
    // Always its first picture, wherever the last spin left it (0x3539).
    draw::blit(_surface, _data.wheels[size_t(round)][0], kWheelAt.x, kWheelAt.y);
    draw::blit(_surface, _data.wedges[size_t(round)][0], kWedgeAt.x, kWedgeAt.y);
    write(_surface, 115, 134, word(kWheelWord), kYellow, kNarrowSpaces);
    int y = 144;
    for (const size_t line : kWheelLines[size_t(round)]) {
        write(_surface, 115, y, word(line), kRed, kNarrowSpaces);
        y += 10;
    }
}

Steps Screen::spin(int round, int first) {
    Steps steps;
    const bool atLeft = _hostess.place() == Hostess::kLeft;
    const HostessPose front = atLeft ? kFrontAtLeft : kFrontAtRight;
    const int arms = atLeft ? kArmsAtLeft : kArmsAtRight;
    int now = 0;
    int nextClap = 0;
    int other = 1;
    for (int i = first; i < kSpinSteps; ++i) {
        // She changes with the wheel, at its first step after her own time is up.
        const bool claps = now > nextClap;
        if (claps) {
            other = 1 - other;
            nextClap = now + kClapTicks;
        }
        const auto turn = [this, round, first, i, claps, front, pose = HostessPose(arms + other)] {
            if (i == first)
                _hostess.draw(_surface, front, _hostess.place());
            _wheel = (_wheel + kWheelPictures - 1) % kWheelPictures;
            draw::blit(_surface, _data.wheels[size_t(round)][size_t(_wheel)], kWheelAt.x, kWheelAt.y);
            // The wedge moves with every second picture, the odd ones.
            if (_wheel % 2)
                draw::blit(_surface, _data.wedges[size_t(round)][size_t(wedgeAt(_wheel))], kWedgeAt.x, kWedgeAt.y);
            if (claps)
                _hostess.drawArms(_surface, pose);
        };
        steps.push_back({turn, spinTicks(i), TuneId::kTick});
        now += spinTicks(i);
    }
    steps.push_back({[this] { _hostess.stand(_surface); }});
    return steps;
}

// The hostess's walks. A letter's times are from when she turns to it (0x248d, 0x262b).

void Screen::walk(Steps &steps, int from, int to, bool left) {
    const int by = left ? -1 : 1;
    const int first = left ? kWalkLeft : kWalkRight;
    for (int place = from; place != to + by; place += by)
        steps.push_back({[this, place, pose = HostessPose(first + place % 2)] { _hostess.draw(_surface, pose, place); },
                         kStepTicks});
}

void Screen::leave(Steps &steps, int from) {
    const bool left = from < kNearerRight;
    const int to = left ? Hostess::kLeft : Hostess::kRight;
    walk(steps, from, to, left);
    steps.push_back({[this, left, to] {
                         _hostess.stopAt(to);
                         _hostess.draw(_surface, left ? kFrontAtLeft : kFrontAtRight, to);
                     },
                     kStepTicks});
    steps.push_back({[this] { _hostess.stand(_surface); }});
}

Steps Screen::leaveBoard() {
    Steps steps;
    leave(steps, _hostess.place());
    return steps;
}

// End was pressed (0x2f7e).
void Screen::askToLeave() {
    draw::fillRect(_surface, 56, 28, 206, 59, kYellow);
    write(_surface, 60, 50, word(kExitWords), kBlack, kNarrowSpaces);
    write(_surface, 60, 64, word(kGoOnWords), kBlack, kNarrowSpaces);
    write(_surface, 70, 72, word(kAnyOtherKey), kBlack, kNarrowSpaces);
}

Steps Screen::reveal(const std::array<std::string, kBoardRows> &rows, std::string_view letters, Reveal how) {
    Steps steps;
    const bool fromLeft = _hostess.place() == Hostess::kLeft;
    int place = _hostess.place();
    bool found = false;
    for (int i = 0; i < kBoardColumns; ++i) {
        const int column = fromLeft ? i : kBoardColumns - 1 - i;
        for (int row = 0; row < kBoardRows; ++row) {
            const char letter = rows[size_t(row)][size_t(column)];
            if (letters.find(letter) == std::string_view::npos)
                continue;
            found = true;
            if (how == Reveal::kChosen)
                steps.push_back({[] {}, 16, TuneId::kDing});
            Step lit{[this, column, row] { light(column, row); }};
            if (how == Reveal::kCalled) {
                lit.ticks = 16;
                lit.sound = TuneId::kDing;
            }
            steps.push_back(lit);

            // She stops with the square just beside her.
            const int to = column * 4 + (fromLeft ? 8 : 17);
            if (to != place)
                walk(steps, place, to, to < place);
            place = to;
            const HostessPose turned = HostessPose((fromLeft ? kTurnFromLeft : kTurnFromRight) + row);
            const int turning = fromLeft ? 16 : 32;
            steps.push_back({[this, turned, to] {
                                 _hostess.stopAt(to);
                                 _hostess.draw(_surface, turned, to);
                             },
                             turning});
            steps.push_back({[this, column, row, letter] {
                                 drawLetter(column, row, letter);
                                 // Without the right edge, which she's in front of when she came
                                 // from there; it was yellow before (0x258a).
                                 const Point at = square(column, row);
                                 _hostess.keepBehind(_surface, {at.x, at.y, at.x + kSquare - 1, at.y + kSquare - 1});
                             },
                             64 - turning, std::nullopt, true});
        }
    }
    if (found || how != Reveal::kCalled)
        leave(steps, place);
    if (how == Reveal::kCalled)
        steps.push_back({[] {}, 32});
    return steps;
}

// The puzzle as text (0x2e59, 0x3034, 0x2c4c).

void Screen::drawAnswer(const std::array<std::string, kBoardRows> &rows,
                        const std::function<bool(int column, int row)> &isShown) {
    draw::fillRect(_surface, 96, 120, 205, 56, kBlack);
    draw::fillRect(_surface, 96, 120, 199, 56, kGreen);
    for (int row = 0; row < kBoardRows; ++row) {
        for (int column = 0; column < kBoardColumns; ++column) {
            const Point at = answerAt(column, row);
            const char letter = isShown(column, row) ? rows[size_t(row)][size_t(column)] : '_';
            write(_surface, at.x, at.y, std::string_view(&letter, 1), kBlack, kWideSpaces);
        }
    }
}

void Screen::drawCursor(int column, int row) {
    const Point at = answerAt(column, row);
    write(_surface, at.x, at.y, "*", kBlack, kWideSpaces);
}

void Screen::eraseCursor(int column, int row) {
    const Point at = answerAt(column, row);
    write(_surface, at.x, at.y, "*", kGreen, kWideSpaces);
}

void Screen::drawGap(int column, int row) {
    const Point at = answerAt(column, row);
    draw::fillRect(_surface, at.x, at.y - 8, 9, 9, kGreen);
    write(_surface, at.x, at.y, "_", kBlack, kWideSpaces);
}

void Screen::drawTyped(int column, int row, char letter) {
    const Point at = answerAt(column, row);
    write(_surface, at.x, at.y, "_", kGreen, kWideSpaces);
    eraseCursor(column, row);
    write(_surface, at.x, at.y, std::string_view(&letter, 1), kBlack, kWideSpaces);
}

} // namespace reluva::wof
