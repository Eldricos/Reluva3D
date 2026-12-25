// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/title.h"

#include "engines/keen/vorticons/art.h"
#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/episode.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/objects.h"
#include "engines/keen/vorticons/saves.h"

#include <algorithm>
#include <array>
#include <string>

namespace reluva::keen::vorticons {

namespace {

using Letters = Windows::Letters;

constexpr int kPageTicks = 2400; // that a page is shown for
constexpr int32_t kTop = 2 * kTile;
constexpr uint8_t kCursor = 9; // the first of its letters
constexpr int kCursorPictures = 3;

} // namespace

Title::Title(Game &game) : _game(game), _console(game.console), _level(game.level(kTitleLevel)) {
}

bool Title::pressed() const {
    return _console.controls().button() || _console.keyWaiting();
}

void Title::drawPicture(int column, int y, int number) const {
    _game.page.drawAt(_game.data.graphics.pictures[size_t(number)].picture, column, y);
}

void Title::printScores(const Scores &scores, int name, int end) const {
    constexpr int kFirstRow = 8;
    Windows &windows = _game.windows;
    for (int i = 0; i < int(Scores::kCount); ++i) {
        const Scores::Entry &entry = scores.entries[size_t(i)];
        const std::string digits = std::to_string(entry.score);
        windows.setPlace(end - int(digits.size()), kFirstRow + i * 2);
        windows.print(digits, Letters::kHighlit);
        windows.setPlace(name, kFirstRow + i * 2);
        windows.print(entry.name, Letters::kHighlit);
    }
}

void Title::printLines(uint16_t at, std::span<const Lines> parts, int row) const {
    Windows &windows = _game.windows;
    for (const Lines &part : parts) {
        for (int i = 0; i < part.count; ++i) {
            std::string line = _game.data.program.string(at);
            at = uint16_t(at + line.size() + 1);
            const auto ends = std::erase(line, '\n');
            windows.setPlace(part.column, row);
            windows.print(line, Letters::kHighlit);
            row += int(ends);
        }
    }
}

void Title::drawPage(const Page &page) {
    _game.scene.setLevel(_level);
    _game.scene.setView(page.x, page.y);
    _game.scene.draw(_game.page, _console.lastStep(), Game::kTilePace, page.draw);
    _console.show(_game.page);
}

int Title::stepPage(const Page &page) {
    const int ticks = _console.step();
    drawPage(page);
    functionKey(_game, kTitleLevel);
    return ticks;
}

void Title::showPage(const Page &page) {
    _console.step();
    drawPage(page);
    _console.fadeIn();
    _console.clearKeys();
    do {
        stepPage(page);
    } while (!pressed());
}

Title::Page Title::titlePage() const {
    return {2 * kTile, kTop, [this] {
                drawPicture(8, 1, picture::kTitle);
                drawPicture(helpKeyColumn(), 182, picture::kHelpKey);
            }};
}

// (0x97f0)
Title::Page Title::aboutPage() const {
    return {63 * kTile, kTile + 3 * kTile / 4, [this] {
                constexpr int kLines = 11;
                constexpr uint16_t kLineSize = 40;
                Windows &windows = _game.windows;
                drawPicture(17, 23, picture::kMakers);
                int row = 9;
                for (int i = 0; i < kLines; ++i) {
                    windows.setPlace(7, row);
                    std::string line = _game.data.program.string(uint16_t(_game.episode.words().about + i * kLineSize));
                    // The last one of a paragraph has two.
                    row += int(std::erase(line, '\n'));
                    windows.print(line, Letters::kHighlit);
                }
            }};
}

// (0xa33b)
void Title::showOrdering(bool forever) {
    const Page page = orderingPage();
    startFigure();
    drawPage(page);
    _console.fadeIn();
    _console.clearKeys();
    int left = kPageTicks;
    for (int step = 0; left > 0; ++step) {
        const int ticks = _console.step();
        _game.scene.setView(page.x, page.y);
        moveFigure(page, step);
        drawPage(page);
        if (!forever)
            left -= ticks;
        functionKey(_game, kTitleLevel);
        if (pressed())
            return;
    }
}

// (0xa262)
void Title::showCredits() {
    constexpr int kSteps = 300;
    constexpr int kWait = 31; // steps before the first
    constexpr int kTo = 55;
    const Pictures &pictures = _game.episode.pictures();
    enum { kNothing, kRising, kAll } part = kNothing;
    int y = 200;
    const Page page = {104 * kTile, kTop, [&] {
                           if (part == kAll)
                               drawPicture(22, y - 10, pictures.an);
                           if (part != kNothing)
                               drawPicture(16, y, pictures.publisher);
                           if (part == kAll) {
                               drawPicture(18, y + 32, pictures.presentation);
                               drawPicture(21, 99, pictures.ofA);
                               drawPicture(19, 114, pictures.makers);
                               drawPicture(19, 159, pictures.product);
                           }
                       }};
    drawPage(page);
    _console.fadeIn();
    _console.clearKeys();
    for (int step = 1; step <= kSteps && !_skipped; ++step) {
        _console.step();
        drawPage(page);
        if (part == kNothing && step == kWait)
            part = kRising;
        else if (part == kRising && y == kTo)
            part = kAll;
        else if (part == kRising)
            --y;
        _skipped = pressed();
    }
    _console.fadeOut();
}

// (0x8ff0)
void Title::show() {
    enum { kTitle, kAbout, kScores, kOrdering, kPages };
    while (true) {
        _game.startNew();
        _level = _game.level(kTitleLevel);
        if (!_creditsShown) {
            _creditsShown = true;
            showCredits();
        }
        Page page = titlePage();
        _console.step();
        drawPage(page);
        _console.fadeIn();
        _console.clearKeys();
        int number = kTitle;
        int left = kPageTicks;
        while (!_skipped && !pressed()) {
            left -= stepPage(page);
            if (left > 0)
                continue;
            _console.fadeOut();
            left = kPageTicks;
            number = (number + 1) % kPages;
            if (number == kOrdering) {
                showOrdering(false);
                if (pressed())
                    break;
                _console.fadeOut();
                number = kTitle;
            }
            page = number == kAbout ? aboutPage() : number == kScores ? scoresPage() : titlePage();
            _console.step();
            drawPage(page);
            _console.fadeIn();
        }
        _skipped = false;
        if (number != kTitle)
            _console.fadeOut();
        const bool started = showMenu();
        _console.clearKeys();
        if (started) {
            _console.fadeOut();
            return;
        }
    }
}

void Title::showScores() {
    const Page page = scoresPage();
    drawPage(page);
    _console.fadeIn();
    int left = kPageTicks;
    do {
        left -= stepPage(page);
    } while (left > 0 && !pressed());
    _console.fadeOut();
}

// (0x928f)
bool Title::showMenu() {
    while (true) {
        openMenu();
        if (_console.light() != Light::kNormal)
            _console.fadeIn();
        _console.clearKeys();
        const auto choice = Choice(choose());
        if (choice == Choice::kNewGame)
            return true;
        if (choice == Choice::kContinue) {
            if (askContinue())
                return true;
            continue;
        }
        _console.fadeOut();
        switch (choice) {
        case Choice::kStory:
            showStory();
            break;
        case Choice::kAbout:
            showPage(aboutPage());
            break;
        case Choice::kScores:
            showPage(scoresPage());
            break;
        case Choice::kOrdering:
            showOrdering(true);
            break;
        case Choice::kPreviews:
            showPreviews();
            break;
        default:
            return false;
        }
        _console.fadeOut();
    }
}

// (0x95fd)
void Title::openMenu() {
    drawPage(titlePage());
    Windows &windows = _game.windows;
    windows.open(18, 10);
    _menuColumn = windows.column() + 1;
    _menuRow = windows.row();
    const Program &program = _game.data.program;
    const Words &words = _game.episode.words();
    windows.print(program.strings(words.menu, kChoices));
    windows.print(program.string(words.useThe));
    windows.print(program.string(words.useKeys));
    windows.show();
}

void Title::moveCursor(int from, int direction) {
    constexpr int kPixels = 8;
    Windows &windows = _game.windows;
    for (int i = 0; i < kPixels; ++i) {
        windows.drawLetter(_menuColumn, _menuRow + from, uint8_t(kCursor + _cursorPicture), i * direction);
        windows.show();
        _console.frames(1);
        windows.drawLetter(_menuColumn, _menuRow + from, ' ', i * direction);
        _cursorPicture = (_cursorPicture + 1) % kCursorPictures;
    }
}

int Title::choose() {
    constexpr int kTurnFrames = 6;   // that a picture of the cursor is shown for
    constexpr int kAgainFrames = 20; // until a key held counts again
    constexpr int kOtherFrames = 7;
    Windows &windows = _game.windows;
    int line = 0;
    while (true) {
        Controls controls;
        for (int i = 0; i < kTurnFrames && controls.direction == Controls::kNoDirection && !controls.button(); ++i) {
            _console.frames(1);
            controls = _console.controls();
        }
        windows.drawLetter(_menuColumn, _menuRow + line, uint8_t(kCursor + _cursorPicture));
        windows.show();
        _cursorPicture = (_cursorPicture + 1) % kCursorPictures;
        if (controls.direction == 0 || controls.direction == 4) {
            const int way = controls.direction == 0 ? -1 : 1;
            const int next = (line + way + kChoices) % kChoices;
            if (next == line + way)
                moveCursor(line, way);
            else
                windows.drawLetter(_menuColumn, _menuRow + line, ' ');
            line = next;
            windows.drawLetter(_menuColumn, _menuRow + line, uint8_t(kCursor + _cursorPicture));
            windows.show();
            for (int i = 0; i < kAgainFrames && _console.controls().direction != Controls::kNoDirection; ++i)
                _console.frames(1);
            _console.clearKeys();
        } else {
            _console.frames(kOtherFrames);
        }
        const char key = _console.keyWaiting();
        const bool chosen = controls.button() || key == ' ' || key == '\r';
        if (functionKey(_game, kTitleLevel))
            openMenu();
        if (chosen) {
            _console.clearKeys();
            _console.frames(8);
            return line;
        }
    }
}

// (0x9c4e)
bool Title::askContinue() {
    const Program &program = _game.data.program;
    const Words &words = _game.episode.words();
    Windows &windows = _game.windows;
    const auto say = [&](uint16_t what) {
        windows.open(25, 2);
        windows.print(program.strings(what, 2));
    };
    windows.drawLetter(_menuColumn, _menuRow + int(Choice::kContinue), ' ');
    while (true) {
        say(words.continueWhich);
        char slot = 0;
        do {
            slot = windows.waitForKey();
        } while (slot != char(key::kEscape) && (slot < '1' || slot > '9'));
        if (slot == char(key::kEscape))
            return false;
        if (loadGame(_game, slot))
            return true;
        say(hasSave(_game, slot) ? words.strangeSave : words.noSuchSave);
        windows.waitForKey();
    }
}

// (0x9d73)
void Title::showStory() {
    drawPage({42 * kTile, kTop, {}});
    _console.fadeIn();
    readText(_game, "STORYTXT", 0, 16);
}

} // namespace reluva::keen::vorticons
