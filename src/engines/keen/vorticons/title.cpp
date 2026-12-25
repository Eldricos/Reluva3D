// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/vorticons/title.h"

#include "engines/keen/vorticons/common_keys.h"
#include "engines/keen/vorticons/episode1.h"
#include "engines/keen/vorticons/episode1_words.h"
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

void drawPicture(Game &game, int column, int y, int number) {
    game.page.drawAt(game.data.graphics.pictures[size_t(number)].picture, column, y);
}

} // namespace

Title::Title(Game &game) : _game(game), _console(game.console), _level(game.level(kTitleLevel)) {
}

bool Title::pressed() const {
    return _console.controls().button() || _console.keyWaiting();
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
                drawPicture(_game, 8, 1, picture::kTitle);
                drawPicture(_game, 16, 182, picture::kHelpKey);
            }};
}

// (0x97f0)
Title::Page Title::aboutPage() const {
    return {63 * kTile, kTile + 3 * kTile / 4, [this] {
                constexpr int kLines = 11;
                constexpr uint16_t kLineSize = 40;
                Windows &windows = _game.windows;
                drawPicture(_game, 17, 23, picture::kMakers);
                for (int i = 0; i < kLines; ++i) {
                    windows.setPlace(7, 9 + i);
                    std::string line = _game.data.program.string(uint16_t(words::kAbout + i * kLineSize));
                    std::erase(line, '\n');
                    windows.print(line, Letters::kHighlit);
                }
            }};
}

// (0x986c)
Title::Page Title::scoresPage() {
    constexpr int kColumn = 84; // of the background
    constexpr int kFirstRow = 8;
    // For each part of the ship a tile, the first of four that take turns.
    constexpr std::array<uint16_t, 4> kPartTiles = {0xdd, 0xed, 0xf1, 0xf5};
    const Scores scores = loadScores(_game);
    for (size_t i = 0; i < Scores::kCount; ++i) {
        for (size_t part = 0; part < kPartTiles.size(); ++part) {
            const size_t at = (tileOf(kTop) + (kFirstRow + i * 2) / 2) * size_t(_level.width) + kColumn + 14 + part;
            if (scores.entries[i].parts[part] && at < _level.tiles.size())
                _level.tiles[at] = uint16_t(kPartTiles[part] + i % 4);
        }
    }
    return {kColumn * kTile, kTop, [this, scores] {
                Windows &windows = _game.windows;
                drawPicture(_game, 15, 7, picture::kHighScores);
                drawPicture(_game, 9, 44, picture::kNames);
                drawPicture(_game, 23, 44, picture::kScores);
                drawPicture(_game, 33, 44, picture::kParts);
                for (int i = 0; i < int(Scores::kCount); ++i) {
                    constexpr int kScoreEnd = 29;
                    const Scores::Entry &entry = scores.entries[size_t(i)];
                    const std::string digits = std::to_string(entry.score);
                    windows.setPlace(kScoreEnd - int(digits.size()), kFirstRow + i * 2);
                    windows.print(digits, Letters::kHighlit);
                    windows.setPlace(9, kFirstRow + i * 2);
                    windows.print(entry.name, Letters::kHighlit);
                }
            }};
}

// (0xa497)
Title::Page Title::orderingPage() const {
    return {22 * kTile, kTop, [this] {
                struct Part {
                    int lines;
                    int column;
                };
                constexpr std::array<Part, 4> kParts = {{{7, 12}, {1, 5}, {9, 4}, {1, 0}}};
                const Program &program = _game.data.program;
                Windows &windows = _game.windows;
                uint16_t at = words::kOrdering;
                int row = 4;
                for (const Part &part : kParts) {
                    for (int i = 0; i < part.lines; ++i) {
                        std::string line = program.string(at);
                        at = uint16_t(at + line.size() + 1);
                        const auto ends = std::ranges::count(line, '\n');
                        std::erase(line, '\n');
                        windows.setPlace(part.column, row);
                        windows.print(line, Letters::kHighlit);
                        row += int(ends);
                    }
                }
            }};
}

// (0xa33b)
void Title::showOrdering(bool forever) {
    constexpr int kTurnSteps = 6; // that a picture is shown for
    constexpr int kPlaceSteps = 500;
    constexpr int kPictures = 8;
    struct Place {
        int32_t x;
        int32_t y;
        int picture;
    };
    constexpr std::array<Place, 2> kPlaces = {
        {{0x9000, 0x9700, sprite::kYorpLook}, {0x8d00, 0x8f00, sprite::kGargLook}}};
    const Page page = orderingPage();
    drawPage(page);
    _console.fadeIn();
    _console.clearKeys();
    size_t place = 0;
    int picture = 0;
    int stepsHere = 0;
    int left = kPageTicks;
    for (int step = 0; left > 0; ++step) {
        const int ticks = _console.step();
        if (step % kTurnSteps == 0) {
            picture += _game.random.upTo(3) - 2;
            if (picture < 0 || picture >= kPictures)
                picture = _game.random.upTo(49) / 7;
        }
        if (++stepsHere > kPlaceSteps) {
            stepsHere = 0;
            place ^= 1;
        }
        const Place &at = kPlaces[place];
        _game.scene.setView(page.x, page.y);
        _game.scene.addSprite(page.x + at.x, page.y + at.y, at.picture + picture);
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
    enum { kNothing, kRising, kAll } part = kNothing;
    int y = 200;
    const Page page = {104 * kTile, kTop, [&] {
                           if (part == kAll)
                               drawPicture(_game, 22, y - 10, picture::kAn);
                           if (part != kNothing)
                               drawPicture(_game, 16, y, picture::kPublisher);
                           if (part == kAll) {
                               drawPicture(_game, 18, y + 32, picture::kPresentation);
                               drawPicture(_game, 21, 99, picture::kOfA);
                               drawPicture(_game, 19, 114, picture::kMakersOnTitle);
                               drawPicture(_game, 19, 159, picture::kProduct);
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
    windows.print(program.strings(words::kMenu, kChoices));
    windows.print(program.string(words::kUseThe));
    windows.print(program.string(words::kUseKeys));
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
    Windows &windows = _game.windows;
    const auto say = [&](uint16_t what) {
        windows.open(25, 2);
        windows.print(program.strings(what, 2));
    };
    windows.drawLetter(_menuColumn, _menuRow + int(Choice::kContinue), ' ');
    while (true) {
        say(words::kContinueWhich);
        char slot = 0;
        do {
            slot = windows.waitForKey();
        } while (slot != char(key::kEscape) && (slot < '1' || slot > '9'));
        if (slot == char(key::kEscape))
            return false;
        if (loadGame(_game, slot))
            return true;
        say(hasSave(_game, slot) ? words::kStrangeSave : words::kNoSuchSave);
        windows.waitForKey();
    }
}

// (0x9d73)
void Title::showStory() {
    drawPage({42 * kTile, kTop, {}});
    _console.fadeIn();
    readText(_game, "STORYTXT", 0, 16);
}

// (0x96e2)
void Title::showPreviews() {
    constexpr int kFrames = 300;
    _game.showScreen("PREVIEW2");
    _console.fadeIn();
    _console.frames(kFrames);
    _console.fadeOut();
    _game.showScreen("PREVIEW3");
    _console.fadeIn();
    _console.frames(kFrames);
    readText(_game, "PREVIEWS", 0, 22);
}

} // namespace reluva::keen::vorticons
