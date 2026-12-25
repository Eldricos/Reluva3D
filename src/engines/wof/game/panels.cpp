// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/wof/game/panels.h"

#include "engines/wof/game/rules.h"

#include <array>

namespace reluva::wof {

namespace {

// Where the program keeps the words (docs/engines/wof/formats/menu-exe.md).
struct Line {
    size_t text;
    int y;
    Ink ink;
};
constexpr std::array<Line, 8> kTitleLines = {{
    {0x725, 136, kYellow},
    {0x74a, 144, kYellow},
    {0x770, 152, kYellow},
    {0x788, 160, kYellow},
    {0x7aa, 171, kRed},
    {0x7c3, 179, kRed},
    {0x7e5, 190, kGreen},
    {0x80a, 198, kGreen},
}};
constexpr size_t kAnyKeyBegins = 0x827;
constexpr size_t kPeopleKeys = 0xaa5;
constexpr size_t kHowMany = 0xab4;
constexpr size_t kIsReturning = 0xada;
constexpr size_t kReturningKeys = 0xb00;
constexpr size_t kReturningAnswers = 0xb09;
constexpr size_t kEnterName = 0xb6e;
constexpr size_t kThenReturn = 0xb91;
constexpr size_t kChampionsHead = 0x434;
constexpr std::array<size_t, 3> kPickChampion = {0xb12, 0xb38, 0xb4c};
constexpr size_t kYouWin = 0x865;
constexpr std::array<size_t, 2> kPickPrize = {0x26a, 0x290};
constexpr std::array<size_t, kPrizes> kPrizeNames = {0x2b0, 0x2d6, 0x2fc, 0x322};
constexpr size_t kPrizeName = 20; // letters of a line above; its worth comes after them
constexpr size_t kFiveConsonants = 0xd0d;
constexpr size_t kOneVowel = 0xcbb;
constexpr size_t kPrizeWon = 0x884;
constexpr size_t kEnjoy = 0x89b;
constexpr size_t kPrizeLost = 0x8b2;
constexpr size_t kDayTotal = 0x8d0;
constexpr std::array<size_t, 3> kExcuses = {0x348, 0x362, 0x380};
constexpr size_t kDeclined = 0x39e;

// A name's first letter, and the step between them.
constexpr Point kName(106, 140);
constexpr int kNameAcross = 11;

constexpr int kChampionsTop = 72;
constexpr int kPrizesTop = 160;
constexpr int kRowDown = 10;

constexpr int kLettersAskedY = 140;
constexpr int kBoxesTop = 160;
constexpr int kBox = 13;
constexpr int kBoxAcross = 16;
constexpr int kVowelBox = 81;

} // namespace

void Panels::say(int x, int y, const std::string &text, Ink ink) {
    write(_surface, x, y, text, ink, kNarrowSpaces);
}

void Panels::clear() {
    draw::fill(_surface, kBlack);
}

void Panels::clearUnderBoard() {
    draw::fillRect(_surface, 0, 102, _surface.w, _surface.h - 102, kBlack);
}

// The title (0x1f28).
void Panels::drawTitle() {
    for (const Line &line : kTitleLines)
        say(2, line.y, line.text, line.ink);
    say(80, 120, kAnyKeyBegins, kRed);
}

// The players (0x36a7, 0x373c, 0x3bdd).

void Panels::askPeople() {
    draw::fillRect(_surface, 1, 104, 319, 95, kBlack);
    draw::fillRect(_surface, 1, 165, 319, 35, kGreen);
    say(168, 182, kPeopleKeys, kBlack);
    say(12, 192, kHowMany, kBlack);
}

void Panels::askReturning(int seat) {
    draw::fillRect(_surface, 1, 165, 319, 35, kGreen);
    say(16, 176, _data.program.text(kIsReturning, {std::to_string(seat + 1)}), kBlack);
    say(168, 186, kReturningKeys, kBlack);
    say(168, 196, kReturningAnswers, kBlack);
}

void Panels::askName(int seat) {
    draw::fillRect(_surface, 1, 165, 319, 35, kGreen);
    say(16, 180, _data.program.text(kEnterName, {std::to_string(seat + 1)}), kBlack);
    say(16, 190, kThenReturn, kBlack);
    for (int place = 0; place < int(kLongestChampion); ++place)
        say(kName.x + place * kNameAcross, kName.y, "_", kGreen);
}

void Panels::drawStar(int place) {
    say(kName.x + place * kNameAcross, kName.y, "*", kRed);
}

void Panels::eraseStar(int place) {
    say(kName.x + place * kNameAcross, kName.y, "*", kBlack);
}

void Panels::drawLetter(int place, char letter) {
    say(kName.x + place * kNameAcross, kName.y, std::string(1, letter), kYellow);
}

void Panels::eraseLetter(int place, char letter) {
    say(kName.x + place * kNameAcross, kName.y, std::string(1, letter), kBlack);
}

void Panels::clearName() {
    draw::fillRect(_surface, 100, 130, 121, 16, kBlack);
}

// The champions (0x4561, 0x3802).

void Panels::drawChampions(std::span<const Champion> champions) {
    clear();
    draw::blit(_surface, _data.championsHeading, 0, 20);
    say(32, 62, kChampionsHead, kGreen);
    int y = kChampionsTop;
    for (const Champion &champion : champions) {
        say(32, y, champion.name, kYellow);
        say(148, y, std::to_string(champion.visits), kYellow);
        say(236, y, std::to_string(champion.winnings), kYellow);
        y += kRowDown;
    }
}

void Panels::askChampion() {
    draw::fillRect(_surface, 1, 165, 319, 35, kGreen);
    int y = 176;
    for (const size_t text : kPickChampion) {
        say(16, y, text, kBlack);
        y += kRowDown;
    }
}

void Panels::markChampion(int place) {
    const int top = kChampionsTop - 8 + place * kRowDown;
    turnOver(_surface, {28, top, 118, top + 10});
}

// The bonus round (0x2079, 0x4001, 0x41f6, 0x4101).

void Panels::askPrize(const std::string &player) {
    clearUnderBoard();
    say(10, 120, _data.program.text(kYouWin, {player}), kRed);
    say(1, 132, kPickPrize[0], kYellow);
    say(1, 140, kPickPrize[1], kYellow);
    int y = kPrizesTop;
    for (const size_t prize : kPrizeNames) {
        write(_surface, 20, y, _data.program.text(prize), kGreen, kWideSpaces);
        y += kRowDown;
    }
}

void Panels::markPrize(int prize) {
    const int top = kPrizesTop - 9 + prize * kRowDown;
    turnOver(_surface, {19, top, 310, top + 11});
}

void Panels::askConsonants() {
    say(1, kLettersAskedY, kFiveConsonants, kRed);
}

void Panels::clearConsonantsAsked() {
    say(1, kLettersAskedY, kFiveConsonants, kBlack);
}

void Panels::letterBox(int x, Ink box, char letter) {
    draw::fillRect(_surface, x, kBoxesTop, kBox, kBox, box);
    say(x + 3, kBoxesTop + 9, std::string(1, letter), kBlack);
}

void Panels::drawConsonant(int place, char letter) {
    letterBox(1 + place * kBoxAcross, kYellow, letter);
}

void Panels::eraseConsonant(int place) {
    letterBox(1 + place * kBoxAcross, kBlack, ' ');
}

void Panels::askVowel() {
    say(1, kLettersAskedY, kOneVowel, kYellow);
}

void Panels::clearVowelAsked() {
    say(1, kLettersAskedY, kOneVowel, kBlack);
}

void Panels::drawVowel(char letter) {
    letterBox(kVowelBox, kRed, letter);
}

void Panels::eraseVowel() {
    letterBox(kVowelBox, kBlack, ' ');
}

void Panels::drawOutcome(const std::string &player, bool won, int prize, int total) {
    clearUnderBoard();
    const std::string name = _data.program.text(kPrizeNames[size_t(prize)]).substr(0, kPrizeName);
    if (won) {
        say(50, 125, _data.program.text(kPrizeWon, {player}), kRed);
        say(50, 150, kEnjoy, kYellow);
        say(80, 160, name, kYellow);
    } else {
        say(20, 125, _data.program.text(kPrizeLost, {player}), kRed);
        say(80, 135, name, kYellow);
    }
    say(32, 175, _data.program.text(kDayTotal, {std::to_string(total)}), kGreen);
}

// 0x3e22
void Panels::drawExcuse(const std::string &player, int excuse) {
    say(20, 112, _data.program.text(kExcuses[size_t(excuse)]) + " " + player, kYellow);
    say(20, 122, kDeclined, kYellow);
}

} // namespace reluva::wof
