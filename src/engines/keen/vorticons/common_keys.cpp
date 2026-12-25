// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/common_keys.h"

#include "engines/keen/vorticons/episode1.h"
#include "engines/keen/vorticons/episode1_words.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/saves.h"
#include "engines/keen/vorticons/text.h"

#include <algorithm>
#include <array>

namespace reluva::keen::vorticons {

namespace {

using Letters = Windows::Letters;

// A letter pressed, as a capital.
char waitForLetter(Game &game) {
    return upperCase(game.windows.waitForKey());
}

void print(Game &game, uint16_t words, int lines = 1) {
    game.windows.print(game.data.program.strings(words, lines));
}

void cheatItems(Game &game) {
    constexpr int kShots = 100;
    game.console.clearKeys();
    game.windows.open(26, 4);
    print(game, words::kCheating, 4);
    game.progress.pogo = true;
    game.progress.shots = kShots;
    game.progress.keys.fill(1);
    game.windows.waitForKey();
    game.console.clearKeys();
}

void cheatGod(Game &game) {
    game.console.clearKeys();
    game.windows.open(20, 1);
    game.god = !game.god;
    print(game, game.god ? words::kGodOn : words::kGodOff);
    game.windows.waitForKey();
}

void askSound(Game &game) {
    game.windows.open(13, 1);
    print(game, words::kSound);
    const char answer = waitForLetter(game);
    if (answer == 'N')
        game.console.setSoundOn(false);
    else if (answer == 'Y')
        game.console.setSoundOn(true);
    saveControls(game);
}

// A key's name in the keyboard window (0x51fa).
std::string keyName(const Game &game, uint8_t code) {
    if (code >= scan::kF1 && code < scan::kF1 + 10)
        return game.data.program.string(words::kFunctionKey) + std::to_string(code - scan::kF1 + 1);
    const auto name = std::ranges::find(words::kKeyNames, code, &words::KeyName::scanCode);
    if (name != words::kKeyNames.end())
        return game.data.program.string(name->at);
    return std::string(1, char(game.data.program.words(uint16_t(words::kKeyLetters + code), 1)[0]));
}

// Which keys are Keen's (0x53c0).
void chooseKeys(Game &game) {
    constexpr int kNameColumn = 26;
    constexpr int kFirstRow = 7;
    Windows &windows = game.windows;
    windows.open(22, 14);
    print(game, words::kKeyboard, 13);
    const int column = windows.column();
    const int row = windows.row();
    KeyChoice choice = game.console.keyChoice();
    const auto show = [&](size_t i) {
        windows.setPlace(kNameColumn, kFirstRow + int(i));
        windows.print(keyName(game, choice[i]));
    };
    for (size_t i = 0; i < choice.size(); ++i)
        show(i);
    while (true) {
        windows.setPlace(column, row);
        const char which = windows.waitForKey();
        if (which < '0' || which > '9')
            break;
        const size_t i = size_t(which - '0');
        windows.drawLetter(windows.column(), windows.row(), uint8_t(which));
        print(game, words::kPressNewKey);
        windows.show();
        game.console.clearKeys();
        game.console.setTyping(true);
        while (!game.console.lastKey())
            game.console.frames(1);
        game.console.setTyping(false);
        choice[i] = game.console.lastKey();
        game.console.clearKeys();
        print(game, words::kNoNewKey);
        windows.setPlace(kNameColumn, kFirstRow + int(i));
        print(game, words::kNoKeyName);
        show(i);
    }
    game.console.setKeyChoice(choice);
    saveControls(game);
}

// Also asks before overwriting (0x9ab4).
void askSave(Game &game, bool onMap) {
    Windows &windows = game.windows;
    if (!onMap) {
        windows.open(22, 3);
        print(game, words::kSaveOnMap, 3);
        game.console.clearKeys();
        windows.waitForAnything();
        return;
    }
    char slot = 0;
    char answer = 'N';
    while (answer == 'N') {
        windows.open(20, 3);
        print(game, words::kWhichSave, 3);
        do {
            slot = windows.waitForKey();
        } while (slot != char(key::kEscape) && (slot < '1' || slot > '9'));
        if (slot == char(key::kEscape))
            return;
        if (!hasSave(game, slot))
            break;
        windows.open(20, 3);
        print(game, words::kOverwrite, 3);
        do {
            answer = waitForLetter(game);
        } while (answer != char(key::kEscape) && answer != 'Y' && answer != 'N');
        if (answer == char(key::kEscape))
            return;
    }
    if (!saveGame(game, slot))
        return;
    windows.open(29, 3);
    print(game, words::kSaved, 3);
    windows.waitForKey();
}

void askQuit(Game &game, int level) {
    game.console.clearKeys();
    if (level == kTitleLevel) {
        game.windows.open(12, 1);
        print(game, words::kQuit);
        if (waitForLetter(game) == 'Y')
            throw GameLeft{};
        return;
    }
    game.windows.open(20, 2);
    print(game, words::kQuitTo, 2);
    const char answer = waitForLetter(game);
    if (answer == 'D')
        throw GameLeft{};
    if (answer == 'T')
        game.toTitle = true;
}

} // namespace

bool functionKey(Game &game, int level) {
    const uint8_t code = game.console.lastKey();
    if (code != scan::kEscape && (code < scan::kF1 || code > scan::kF5 || code == scan::kF4))
        return false;
    const uint32_t clock = game.console.clock();
    game.console.holdSound();
    game.console.clearKeys();
    switch (code) {
    case scan::kF1:
        readText(game, "HELPTEXT", 1, 20);
        break;
    case scan::kF2:
        askSound(game);
        break;
    case scan::kF3:
        chooseKeys(game);
        break;
    case scan::kF5:
        askSave(game, level == kMapLevel);
        break;
    default:
        askQuit(game, level);
        break;
    }
    game.console.setClock(clock);
    game.console.clearKeys();
    game.console.releaseSound();
    return true;
}

bool commonKeys(Game &game, int level) {
    Console &console = game.console;
    if (console.held(scan::kC) && console.held(scan::kT) && console.held(scan::kSpace)) {
        const uint32_t clock = console.clock();
        cheatItems(game);
        console.setClock(clock);
    }
    if (console.held(scan::kG) && console.held(scan::kO) && console.held(scan::kD)) {
        cheatGod(game);
    } else if (console.held(scan::kSpace)) {
        console.holdSound();
        showStatus(game);
        console.releaseSound();
    }
    return functionKey(game, level);
}

// (0x0e3a)
void showStatus(Game &game) {
    constexpr int kMostKeens = 6;
    // Tiles in it: what Keen has besides his ship's parts.
    constexpr int kKey = 0x1a8;
    constexpr int kRaygun = 0x19e;
    constexpr int kPogo = 0x19f;

    const uint32_t clock = game.console.clock();
    const Progress &progress = game.progress;
    Windows &windows = game.windows;
    const Graphics &graphics = game.data.graphics;
    game.console.clearKeys();
    windows.open(28, 13);
    const int left = windows.column();
    const int top = windows.row();

    // What's between the highlit words is left blank, by moving on.
    for (const words::StatusPart &part : words::kStatus) {
        windows.setPlace(part.column < 0 ? windows.column() - part.column : left + part.column, windows.row());
        windows.print(game.data.program.string(part.at), Letters::kHighlit);
    }
    const auto number = [&](int32_t value, int end, int row) {
        const std::string digits = std::to_string(value);
        windows.setPlace(left + end - int(digits.size()), top + row);
        windows.print(digits);
    };
    number(progress.score, 10, 1);
    number(game.lastExtraLife + Progress::kPointsToLife, 26, 1);

    Page &page = game.page;
    const auto draw = [&](int number, int column, int row, int pixels) {
        page.drawAt(graphics.tiles[size_t(number)], left + column, (top + row) * 8 + pixels);
    };
    for (int i = 0; i < std::min<int>(progress.lives, kMostKeens); ++i)
        page.drawAt(graphics.sprites[sprite::kWalkRight].picture, left + 1 + i * 2, (top + 3) * 8);
    for (int i = 0; i < 4; ++i)
        draw((progress.parts[size_t(i)] ? tile::kPart : tile::kMissingPart) + i, 16 + i * 3, 3, 4);
    for (int i = 0; i < 4; ++i)
        if (progress.keys[size_t(i)])
            draw(kKey + i, 19 + i % 2 * 4, 7, i < 2 ? 3 : 21);
    draw(kRaygun, 3, 7, 4);
    windows.setPlace(left + 3, top + 11);
    windows.print(std::to_string(progress.shots));
    if (progress.pogo)
        draw(kPogo, 11, 8, 4);
    windows.show();

    game.console.clearKeys();
    while (!game.console.keyWaiting() && !game.console.controls().button())
        game.console.frames(1);
    game.console.clearKeys();
    game.console.setClock(clock);
}

// (0x9fb2)
void readText(Game &game, const std::string &name, int top, int bottom) {
    constexpr int kLeft = 4;
    constexpr int kRight = kLeft + kTextColumns + 1;
    Console &console = game.console;
    Windows &windows = game.windows;
    const auto text = std::ranges::find(game.data.texts, name, &Data::Text::name);
    if (text == game.data.texts.end())
        return;
    const std::vector<TextLine> lines = layOutText(text->bytes);
    const int count = int(lines.size());
    const int rows = bottom - top - 1;
    int first = 0;

    // The page can't be off by a part of a tile, as the text takes all its width.
    game.page.setPan(0, 0);
    const auto draw = [&] {
        windows.drawAt(kLeft, top, kRight, bottom);
        for (int row = 0; row < rows && first + row < count; ++row) {
            const TextLine &line = lines[size_t(first + row)];
            windows.setPlace(kLeft + 1, top + 1 + row);
            std::string shown = line.text;
            if (line.highlight)
                shown.resize(size_t(kTextColumns), ' ');
            windows.print(shown, line.highlight ? Letters::kHighlit : Letters::kNormal);
        }
        // What the keys do, below. Its frame is a window's top.
        windows.setPlace(kLeft + 1, bottom + 1);
        windows.print(game.data.program.string(words::kReadingKeys), Letters::kHighlit);
        windows.drawLetter(kLeft, bottom + 1, 4);
        windows.drawLetter(kRight, bottom + 1, 4);
        for (int column = kLeft; column <= kRight; ++column)
            windows.drawLetter(column, bottom + 2, column == kLeft ? 1 : column == kRight ? 3 : 2);
        windows.show();
    };
    draw();
    console.frames(8);
    const auto pageKey = [&](uint8_t scanCode, int direction) {
        return console.held(scanCode) || console.controls().direction == direction;
    };
    while (true) {
        const Controls controls = console.controls();
        const int before = first;
        if (controls.direction == 0 && first > 0)
            --first;
        else if (controls.direction == 4 && first <= count - rows)
            ++first;
        if (first != before) {
            draw();
            console.frames(2);
        }
        if (pageKey(scan::kPageUp, 1)) {
            first = std::max(first - (rows - 1), 0);
            draw();
            while (pageKey(scan::kPageUp, 1))
                console.frames(1);
        }
        if (pageKey(scan::kPageDown, 3)) {
            first = first + rows * 2 < count ? first + rows - 1 : std::max(count - rows + 1, 0);
            draw();
            while (pageKey(scan::kPageDown, 3))
                console.frames(1);
        }
        if (console.held(scan::kEscape) || controls.button())
            break;
        console.frames(1);
    }
    while (console.controls().button())
        console.frames(1);
    console.clearKeys();
}

} // namespace reluva::keen::vorticons
