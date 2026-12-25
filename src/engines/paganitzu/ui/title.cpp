// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/title.h"

#include "common/log.h"
#include "common/random.h"
#include "audio/pc_speaker.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::paganitzu {

namespace {

/** The menu's items, by their lines' numbers. */
constexpr int kPlay = 1;
constexpr int kScores = 2;
constexpr int kAbout = 3;
constexpr int kOrder = 4;
constexpr int kLeave = 5;

// The title's window, and the first of the page's, which come in it: the menu, the scores and the makers.
constexpr Point kWindowAt(43, 136);
constexpr Rect kWindow(0, 0, 239, 64);
constexpr int kNextWindow = 67; // to its top from the last one's

// What the text beside a picture is written on: a page from 5 to 189, and what fills its last byte.
constexpr Rect kTextPage(5, 5, 197, 200);
constexpr int kPageGrain = 16;

constexpr int kLetterPictures = 5; // of each letter that gleams

std::string sixDigits(int score) {
    std::string digits = std::to_string(score);
    if (digits.size() < 6)
        digits.insert(0, 6 - digits.size(), '0');
    return digits;
}

/** The arrows that point at a line from both sides, lit most of the time. */
void blink(Painter &screen, Point left, Point right, uint64_t ticks) {
    constexpr int kLitTicks = 8;
    constexpr int kBlinkTicks = 10;
    constexpr Ink kLit{ega::kYellow, 3};
    constexpr Ink kDim{ega::kGreen, 2};
    screen.arrows(left, right, ticks % kBlinkTicks < kLitTicks ? kLit : kDim);
}

} // namespace

Title::Title(Scene &scene, ScoreTable &scores) : _look(titleLook(scene.art().part)), _scene(scene), _scores(scores) {
    if (scene.screen().isCga())
        return; // nothing gleams there
    for (const GleamStep &step : _look.gleam)
        _gleam.push_back(scene.load(scene.art().title, step.picture));
    if (_look.letterPictures)
        cutLetters();
}

/** Each letter's pictures one after another. */
void Title::cutLetters() {
    constexpr int kApart = 33;
    constexpr Rect kPicture(0, 0, 25, 25);
    Painter &page = _scene.page();
    page.clear();
    page.picture(_scene.load(_scene.art().title, _look.letterPictures), {});
    for (const GleamLetter &letter : _look.letters)
        for (int i = 0; i < kLetterPictures; ++i) {
            Rect place = kPicture;
            place.translate(letter.first.x, letter.first.y + i * kApart);
            _gleam.push_back(page.grab(place));
        }
    _letterSteps.assign(_look.letters.size(), 0);
}

// 0x1113
Title::Choice Title::run() {
    constexpr int kPageTicks = 138; // seven and a half seconds
    constexpr Rect kInWindow(70, 142, 250, 194);
    Console &console = _scene.console();
    draw();
    _item = kPlay;
    while (!console.isLeaving()) {
        Answer answer = Answer::kChosen;
        if (std::exchange(_scoreIsNew, false))
            _item = kScores;
        else
            answer = choose();
        if (answer == Answer::kBack || (answer == Answer::kChosen && _item == kLeave))
            break;
        if (answer == Answer::kChosen && _item == kPlay)
            return Choice::kPlay;
        if (answer == Answer::kChosen && (_item == kAbout || _item == kOrder)) {
            _scene.startAnew();
            if (_item == kAbout)
                about();
            else
                order();
            _scene.startAnew();
            draw();
            _item = kPlay;
            continue;
        }
        const bool stays = answer == Answer::kChosen;
        if (readWindow(Window::kScores, stays ? 0 : kPageTicks) || readWindow(Window::kMakers, kPageTicks))
            _scene.screen().fill(kInWindow, ega::kBlack);
        showWindow(Window::kMenu);
    }
    return Choice::kLeave;
}

void Title::draw() {
    constexpr Rect kWindows(0, 0, 241, 131);
    constexpr Rect kScoresTitle(40, 140, 200, 151); // within the window's copy
    Painter &screen = _scene.screen();
    Painter &page = _scene.page();
    const PictureLibrary &library = _scene.art().title;
    screen.clear();
    if (screen.isCga()) {
        const Surface title = _scene.load(library, _look.title);
        _scene.appear(_scene.art().part == 3 ? Reveal::kSpiral : Reveal::kFromRight, title, {});
        showWindow(Window::kMenu);
        return;
    }
    _scene.darken();
    screen.picture(_scene.load(library, _look.title), {});
    page.clear();
    page.part(_scene.load(library, "P2BAKTIT.PCC"), kWindows, {});
    Rect scores = kWindow;
    scores.translate(0, kNextWindow);
    page.picture(page.grab(scores), {scores.left, scores.top + kNextWindow});
    page.fill(kScoresTitle, ega::kBlack);
    page.message(_look.makers);
    writeScores(page, {35, 93}, ega::kGreen);
    _scene.fadeIn();
}

void Title::writeScores(Painter &onto, Point at, Ink ink) {
    constexpr int kNameX = 25;
    constexpr int kScoreX = 136;
    constexpr int kLineHeight = 7;
    constexpr std::array<std::string_view, 5> kPlaces{"1ST", "2ND", "3RD", "4TH", "5TH"};
    for (size_t i = 0; i < kPlaces.size(); ++i, at.y += kLineHeight) {
        const HighScore &score = _scores.scores().at(i);
        Point pen = at;
        onto.write(kPlaces.at(i), pen, ink);
        pen = {at.x + kNameX, at.y};
        onto.write(score.name, pen, ink);
        pen = {at.x + kScoreX, at.y};
        onto.write(sixDigits(score.score), pen, ink);
    }
}

// 0x1b3a, 0x1f5e and 0x24b0
void Title::showCgaWindow(Window window) {
    constexpr std::array<Rect, 3> kCleared{{{65, 142, 256, 194}, {70, 142, 250, 194}, {67, 142, 255, 194}}};
    Painter &screen = _scene.screen();
    screen.fill(kCleared.at(size_t(window)), ega::kBlack);
    screen.message(std::array{_look.cga.menu, _look.cga.scores, _look.cga.makers}.at(size_t(window)));
    if (window == Window::kScores)
        writeScores(screen, {75, 162}, 2);
}

void Title::showWindow(Window window) {
    if (_scene.screen().isCga()) {
        showCgaWindow(window);
        return;
    }
    Rect part = kWindow;
    part.translate(0, int(window) * kNextWindow);
    _scene.showPage(part, kWindowAt);
}

// 0x2cfd
Title::Answer Title::choose() {
    constexpr int kIdleTicks = 210;
    constexpr int kArrowsY = 143;
    constexpr int kLineHeight = 8;
    constexpr Rect kLeftArrow(80, 142, 91, 194);
    constexpr Rect kRightArrow(229, 142, 240, 194);
    Console &console = _scene.console();
    Controls &controls = console.controls();
    Painter &screen = _scene.screen();
    uint64_t movedAt = console.tick();
    while (!console.isLeaving() && console.tick() < movedAt + kIdleTicks) {
        if (controls.take(Command::kSelect))
            return Answer::kChosen;
        if (controls.take(Command::kBack))
            return Answer::kBack;
        if (const int by = int(controls.take(Command::kDown)) - int(controls.take(Command::kUp))) {
            screen.fill(kLeftArrow, ega::kBlack);
            screen.fill(kRightArrow, ega::kBlack);
            _item = (_item - kPlay + by + kLeave) % kLeave + kPlay;
            movedAt = console.tick();
        }
        const int y = kArrowsY + _item * kLineHeight;
        blink(screen, {kLeftArrow.right - 1, y}, {kRightArrow.left, y}, console.tick() - movedAt);
        moveGleam();
        console.pause(1);
    }
    return Answer::kNothing;
}

/** Shows it for so many ticks, or 0 for no end; true once the player has read it. */
bool Title::readWindow(Window window, int ticks) {
    Console &console = _scene.console();
    Controls &controls = console.controls();
    showWindow(window);
    const uint64_t until = console.tick() + uint64_t(ticks);
    while (!console.isLeaving() && (ticks == 0 || console.tick() < until)) {
        if (controls.take(Command::kSelect) || controls.take(Command::kBack))
            return true;
        moveGleam();
        console.pause(1);
    }
    return false;
}

/** The next step of the gleam that runs over the part's name and ends in a star, when it's time. */
void Title::moveGleam() {
    if (_gleam.empty())
        return;
    const int lastStep = int(_gleam.size()) + int(_look.gleamRests);
    constexpr int kStepTicks = 2;
    constexpr int kOdds = 40; // of its starting again, a step
    constexpr size_t kAtRest = 3;
    constexpr std::array<Rect, 2> kStarsPlace{{{290, 36, 320, 60}, {304, 60, 320, 71}}};
    const uint64_t now = _scene.console().tick();
    if (now < _gleamMovesAt)
        return;
    _gleamMovesAt = now + kStepTicks;
    if (!_letterSteps.empty()) {
        moveLetters();
        return;
    }
    if (_look.gleamRests && _gleamStep == lastStep && random::below(_scene.random(), kOdds) != 0)
        return;
    _gleamStep = _gleamStep % lastStep + 1;
    if (_gleamStep <= int(_gleam.size())) {
        _scene.put(_gleam.at(size_t(_gleamStep - 1)), _look.gleam.at(size_t(_gleamStep - 1)).at);
        return;
    }
    _scene.put(_gleam.at(kAtRest), _look.gleam.at(kAtRest).at);
    for (const Rect place : kStarsPlace)
        _scene.screen().fill(place, ega::kBlack);
}

/** Each starts by chance, and goes through its pictures and back (0x3320). */
void Title::moveLetters() {
    constexpr int kOdds = 50; // a step
    constexpr int kSteps = 2 * kLetterPictures - 1;
    for (int &step : _letterSteps)
        if (step == 0 && random::below(_scene.random(), kOdds) == 0)
            step = 1;
    for (size_t i = 0; i < _letterSteps.size(); ++i) {
        int &step = _letterSteps.at(i);
        if (step == 0)
            continue;
        const int picture = (step <= kLetterPictures ? step : 2 * kLetterPictures - step) - 1;
        // These go where they're told to, unlike the other pictures.
        _scene.screen().picture(_gleam.at(i * size_t(kLetterPictures) + size_t(picture)), _look.letters.at(i).at);
        step = step == kSteps ? 0 : step + 1;
    }
}

/** Al's portrait, the dagger or the skull, with an empty page for what's beside it. */
void Title::showBesideText() {
    Console &console = _scene.console();
    Painter &screen = _scene.screen();
    const int kStride = screen.isCga() ? 4 : 8;
    const int kStepUs = screen.isCga() ? 5850 : 11'700; // about, on the PCs the game was made for
    screen.clear();
    _scene.fadeIn();
    const Surface picture = _scene.load(_scene.art().title, _look.besideText);
    Point at = _look.besideTextAt;
    _scene.appear(Reveal::kFromRight, picture, at);
    uint64_t next = console.clock();
    for (; at.x < _look.besideTextMovesTo; next += uint64_t(kStepUs) * audio::kPcTimerClock / 1'000'000) {
        console.waitForClock(next);
        at.x += kStride;
        screen.fill({at.x - kStride, 0, at.x + 1, 200}, ega::kBlack);
        _scene.put(picture, at);
    }
    _scene.page().clear();
}

// 0x263d
void Title::about() {
    showBesideText();
    for (const int message : _look.about) {
        if (_scene.screen().isCga()) {
            _scene.screen().fill({10, 5, 192, 200}, ega::kBlack);
            _scene.screen().message(message);
            if (!waitForEnter())
                return;
            continue;
        }
        _scene.page().clear();
        _scene.page().message(message);
        _scene.showPage(kTextPage, {kTextPage.left, kTextPage.top}, kPageGrain);
        if (!waitForEnter())
            return;
    }
}

// 0x26c4
void Title::order() {
    constexpr Point kCardsAt(174, 105);
    constexpr Rect kAbove(0, 0, 320, 105);
    constexpr Rect kBeside(0, 105, 174, 200);
    constexpr int kBelowTitle = 7;
    const bool isCga = _scene.screen().isCga(); // where it's all drawn straight on the screen
    Painter &page = isCga ? _scene.screen() : _scene.page();
    const auto show = [&] {
        if (!isCga)
            _scene.showPage({0, 0, page.screen().w, page.screen().h}, {}, kPageGrain);
    };
    page.clear();
    page.message(_look.cheats);
    _scene.fadeIn();
    show();
    if (!waitForEnter())
        return;
    page.clear();
    page.picture(_scene.load(_scene.art().title, "CARDSE.PCC"), kCardsAt);
    for (const OrderPage &shown : _look.order) {
        page.fill({kAbove.left, shown.hasLastTitle ? kBelowTitle : kAbove.top, kAbove.right, kAbove.bottom},
                  ega::kBlack);
        page.fill(kBeside, ega::kBlack);
        for (const int message : shown.messages)
            page.message(message);
        show();
        _scene.screen().message(_look.pressAKey);
        if (_scene.console().nextKey() != Console::Answer::kSelect)
            return;
    }
}

/** Asks for Enter at the bottom, with arrows; false if the player would rather go back. */
bool Title::waitForEnter() {
    constexpr Point kTextAt(121, 199);
    constexpr Rect kPrompt(90, 193, 230, 200);
    constexpr Point kLeftArrow(106, 196);
    constexpr Point kRightArrow(215, 196);
    Console &console = _scene.console();
    Painter &screen = _scene.screen();
    Point pen = kTextAt;
    screen.write(_scene.art().titleTexts.pressEnter, pen, ega::kWhite);
    const uint64_t start = console.tick();
    while (!console.isLeaving() && !console.controls().take(Command::kBack)) {
        if (console.controls().take(Command::kSelect)) {
            screen.fill(kPrompt, ega::kBlack);
            return true;
        }
        blink(screen, kLeftArrow, kRightArrow, console.tick() - start);
        console.pause(1);
    }
    return false;
}

// 0x406a
void Title::enterScore(int score) {
    constexpr Point kScoreAt(10, 118);
    if (!_scores.takes(score))
        return;
    showBesideText();
    const bool isCga = _scene.screen().isCga();
    Painter &page = isCga ? _scene.screen() : _scene.page();
    page.message(_look.newScore);
    Point pen = kScoreAt;
    page.write(_scene.art().titleTexts.yourScore + sixDigits(score) + ".", pen, ega::kLightCyan);
    page.box(_look.nameBox);
    if (!isCga)
        _scene.showPage(kTextPage, {kTextPage.left, kTextPage.top}, kPageGrain);
    const std::string name = typeName();
    if (_scene.console().isLeaving())
        return;
    if (const Error err = _scores.add(name, score))
        log::warning("paganitzu: %s", err.message.c_str());
    _scoreIsNew = true;
    if (isCga && _scene.art().part == 3)
        _scene.wipe();
    else
        _scene.fadeOut();
}

/** CGA's sign for a letter still to come, 8 pixels by 5. */
static void drawAsterisk(Painter &screen, Point at) {
    for (const int y : {at.y, at.y + 4}) {
        screen.fill({at.x + 1, y, at.x + 3, y + 1}, ega::kWhite);
        screen.fill({at.x + 5, y, at.x + 7, y + 1}, ega::kWhite);
    }
    screen.fill({at.x + 2, at.y + 1, at.x + 6, at.y + 4}, ega::kWhite);
    screen.fill({at.x, at.y + 2, at.x + 8, at.y + 3}, ega::kWhite);
}

std::string Title::typeName() {
    constexpr size_t kLongest = 15;
    constexpr int kFirstX = 16;
    constexpr int kTop = 152;
    constexpr int kCell = 8;
    constexpr int kCursorTicks = 4; // shown, and then not
    constexpr std::string_view kSigns = " !?-.$";
    constexpr std::array<Beep, 2> kTypedBeeps{{{3000, 0.05f}, {4000, 0.05f}}};
    constexpr std::array<Beep, 2> kErasedBeeps{{{2000, 0.05f}, {1000, 0.05f}}};
    Console &console = _scene.console();
    Painter &screen = _scene.screen();
    std::string name;
    uint64_t typedAt = console.tick();
    console.setTyping(true);
    // Only a controller can select while the keyboard types.
    while (!console.isLeaving() && !console.controls().take(Command::kSelect)) {
        if (const std::optional<char> typed = console.controls().takeCharacter()) {
            const char character = *typed >= 'a' && *typed <= 'z' ? char(*typed - 'a' + 'A') : *typed;
            if (character == '\r')
                break;
            const bool erases = character == '\b';
            if (!erases && !(character >= 'A' && character <= 'Z') && kSigns.find(character) == std::string_view::npos)
                continue;
            console.play(erases ? kErasedBeeps : kTypedBeeps);
            if (erases && !name.empty())
                name.pop_back();
            else if (!erases && name.size() < kLongest)
                name += character;
            typedAt = console.tick();
        }
        screen.fill({kFirstX, kTop, kFirstX + int(kLongest + 1) * kCell, kTop + kCell}, ega::kBlack);
        const bool cursor = (console.tick() - typedAt) % (2 * kCursorTicks) < kCursorTicks;
        for (size_t i = 0; i <= kLongest; ++i) {
            const int x = kFirstX + int(i) * kCell;
            Point pen(x, kTop + kCell - 2);
            if (i < name.size())
                screen.write(name.substr(i, 1), pen, ega::kWhite);
            else if (i == name.size() && cursor)
                screen.fill({x + 1, kTop + 4, x + 7, kTop + 7}, ega::kWhite);
            else if (screen.isCga())
                drawAsterisk(screen, {x, kTop + 1});
            else
                screen.fill({x + 3, kTop + 3, x + 5, kTop + 5}, ega::kWhite);
        }
        console.pause(1);
    }
    console.setTyping(false);
    return name;
}

} // namespace reluva::paganitzu
