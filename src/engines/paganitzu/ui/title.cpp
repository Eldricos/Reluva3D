// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/paganitzu/ui/title.h"

#include "common/log.h"
#include "common/random.h"

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace reluva::paganitzu {

namespace {

/** The menu's items, by their lines' numbers. */
constexpr int kPlay = 1;
constexpr int kScores = 2;
constexpr int kAbout = 3;
constexpr int kOrder = 4;
constexpr int kLeave = 5;

namespace text {
constexpr int kMakers = 285;
constexpr int kAbout = 303;
constexpr int kMoreAbout = 320;
constexpr int kCheats = 339;
constexpr int kParts = 358;
constexpr int kPrices = 380;
constexpr int kGuidePrice = 389;
constexpr int kGuide = 396;
constexpr int kPressAKey = 407;
constexpr int kNewScore = 408;
} // namespace text

// The title's window, and the first of the page's, which come in it: the menu, the scores and the makers.
constexpr Point kWindowAt(43, 136);
constexpr Rect kWindow(0, 0, 239, 64);
constexpr int kNextWindow = 67; // to its top from the last one's

// What the text left of Al's picture is written on.
constexpr Rect kAlsPage(5, 5, 190, 200);
constexpr int kPageGrain = 16;

struct GleamStep {
    const char *picture;
    Point at;
};
constexpr Point kNameAt(20, 60);
constexpr Point kStarAt(290, 36);
// 0x3220
constexpr std::array<GleamStep, 9> kGleamSteps{{{"P1_ROSE2.PCC", kNameAt},
                                                {"P1_ROSE3.PCC", kNameAt},
                                                {"P1_ROSE4.PCC", kNameAt},
                                                {"P1_ROSE1.PCC", kNameAt},
                                                {"P1SPARK1.PCC", kStarAt},
                                                {"P1SPARK2.PCC", kStarAt},
                                                {"P1SPARK3.PCC", kStarAt},
                                                {"P1SPARK2.PCC", kStarAt},
                                                {"P1SPARK1.PCC", kStarAt}}};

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
    screen.arrows(left, right, ticks % kBlinkTicks < kLitTicks ? ega::kYellow : ega::kGreen);
}

} // namespace

Title::Title(Scene &scene, ScoreTable &scores) : _scene(scene), _scores(scores) {
    for (size_t i = 0; i < _gleam.size(); ++i)
        _gleam.at(i) = Scene::load(scene.art().title, kGleamSteps.at(i).picture);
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
    constexpr int kPlaceX = 35;
    constexpr int kNameX = 60;
    constexpr int kScoreX = 171;
    constexpr int kFirstY = 93;
    constexpr int kLineHeight = 7;
    constexpr std::array<std::string_view, 5> kPlaces{"1ST", "2ND", "3RD", "4TH", "5TH"};
    Painter &screen = _scene.screen();
    Painter &page = _scene.page();
    const PictureLibrary &library = _scene.art().title;
    screen.clear();
    _scene.darken();
    screen.picture(Scene::load(library, "P1_TITEG.PCC"), {});
    page.clear();
    page.part(Scene::load(library, "P2BAKTIT.PCC"), kWindows, {});
    Rect scores = kWindow;
    scores.translate(0, kNextWindow);
    page.picture(page.grab(scores), {scores.left, scores.top + kNextWindow});
    page.fill(kScoresTitle, ega::kBlack);
    page.message(text::kMakers);
    for (size_t i = 0; i < kPlaces.size(); ++i) {
        const HighScore &score = _scores.scores().at(i);
        const int y = kFirstY + int(i) * kLineHeight;
        Point pen(kPlaceX, y);
        page.write(kPlaces.at(i), pen, ega::kGreen);
        pen = {kNameX, y};
        page.write(score.name, pen, ega::kGreen);
        pen = {kScoreX, y};
        page.write(sixDigits(score.score), pen, ega::kGreen);
    }
    _scene.fadeIn();
}

void Title::showWindow(Window window) {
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
    constexpr int kLastStep = int(kGleamSteps.size()) + 1;
    constexpr int kStepTicks = 2;
    constexpr int kOdds = 40; // of its starting again, a step
    constexpr size_t kAtRest = 3;
    constexpr std::array<Rect, 2> kStarsPlace{{{290, 36, 320, 60}, {304, 60, 320, 71}}};
    const uint64_t now = _scene.console().tick();
    if (now < _gleamMovesAt)
        return;
    _gleamMovesAt = now + kStepTicks;
    if (_gleamStep == kLastStep && random::below(_scene.random(), kOdds) != 0)
        return;
    _gleamStep = _gleamStep % kLastStep + 1;
    if (_gleamStep < kLastStep) {
        _scene.put(_gleam.at(size_t(_gleamStep - 1)), kGleamSteps.at(size_t(_gleamStep - 1)).at);
        return;
    }
    _scene.put(_gleam.at(kAtRest), kNameAt);
    for (const Rect place : kStarsPlace)
        _scene.screen().fill(place, ega::kBlack);
}

/** Al's portrait, with an empty page for what's beside it. */
void Title::showAl() {
    constexpr Point kAlAt(197, 5);
    _scene.screen().clear();
    _scene.fadeIn();
    _scene.appear(Reveal::kFromRight, Scene::load(_scene.art().title, "P1ALSPIE.PCC"), kAlAt);
    _scene.page().clear();
}

// 0x263d
void Title::about() {
    showAl();
    for (const int message : {text::kAbout, text::kMoreAbout}) {
        _scene.page().clear();
        _scene.page().message(message);
        _scene.showPage(kAlsPage, {kAlsPage.left, kAlsPage.top}, kPageGrain);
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
    Painter &page = _scene.page();
    const auto show = [&] { _scene.showPage({0, 0, page.screen().w, page.screen().h}, {}, kPageGrain); };
    const auto read = [&] {
        _scene.screen().message(text::kPressAKey);
        return _scene.console().nextKey() != Console::Answer::kSelect;
    };
    page.clear();
    page.message(text::kCheats);
    _scene.fadeIn();
    show();
    if (!waitForEnter())
        return;
    page.clear();
    page.picture(Scene::load(_scene.art().title, "CARDSE.PCC"), kCardsAt);
    page.message(text::kGuide);
    page.message(text::kGuidePrice);
    show();
    if (read())
        return;
    page.fill(kAbove, ega::kBlack);
    page.fill(kBeside, ega::kBlack);
    page.message(text::kParts);
    show();
    if (read())
        return;
    page.fill({kAbove.left, kBelowTitle, kAbove.right, kAbove.bottom}, ega::kBlack);
    page.fill(kBeside, ega::kBlack);
    page.message(text::kPrices);
    show();
    read();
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
    constexpr Rect kNameBox(11, 146, 151, 165);
    if (!_scores.takes(score))
        return;
    showAl();
    Painter &page = _scene.page();
    page.message(text::kNewScore);
    Point pen = kScoreAt;
    page.write(_scene.art().titleTexts.yourScore + sixDigits(score) + ".", pen, ega::kLightCyan);
    page.box(kNameBox);
    _scene.showPage(kAlsPage, {kAlsPage.left, kAlsPage.top}, kPageGrain);
    const std::string name = typeName();
    if (_scene.console().isLeaving())
        return;
    if (const Error err = _scores.add(name, score))
        log::warning("paganitzu: %s", err.message.c_str());
    _scoreIsNew = true;
    _scene.fadeOut();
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
            else
                screen.fill({x + 3, kTop + 3, x + 5, kTop + 5}, ega::kWhite);
        }
        console.pause(1);
    }
    console.setTyping(false);
    return name;
}

} // namespace reluva::paganitzu
