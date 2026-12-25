// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/game.h"

#include "common/log.h"
#include "common/save_replace.h"
#include "common/stream.h"
#include "engines/testdrive/game/driving.h"
#include "engines/testdrive/game/sound.h"
#include "engines/testdrive/game_files.h"

#include <algorithm>
#include <array>
#include <utility>

namespace reluva::testdrive {

namespace {

constexpr uint8_t kWhite = 15;

} // namespace

Game::Game(Display &display, const GameData &data, StageDriver &driver, std::filesystem::path saves)
    : _display(display), _data(data), _driver(driver), _saves(std::move(saves)), _intro(display, data),
      _carPages(display, data), _gasStation(display, data), _scoreScreens(display, data) {
}

Error Game::load() {
    if (Error err = _intro.load())
        return err;
    if (Error err = _carPages.load())
        return err;
    if (Error err = _gasStation.load())
        return err;
    if (Error err = _scoreScreens.load())
        return err;
    // The install's own are the first there are, and stay as they were.
    std::vector<uint8_t> bytes;
    _scores = !_saves.empty() && readFile(_saves / kScores, bytes) ? readScores(bytes) : _data.scores;
    return Error::success();
}

// By 0x10e.
Error Game::run() {
    if (Error err = load())
        return err;
    if (Error err = _display.open())
        return err;
    Error error = Error::success();
    Next next = Next::kIntro;
    while (next != Next::kNothing && !error && !_display.isClosed()) {
        switch (next) {
        case Next::kIntro:
            next = showIntro();
            break;
        case Next::kScores:
            next = showScores();
            break;
        case Next::kPlay:
            next = play(error);
            break;
        case Next::kLeave:
            next = askToLeave();
            break;
        case Next::kNothing:
            break;
        }
    }
    return error;
}

// A player who does nothing is shown the rest, and a demonstration.
Game::Next Game::showIntro() {
    _display.sound().playTune(Sound::Screen::kIntro);
    const DosKey key = _intro.play();
    _display.sound().stopTune();
    _isDemonstration = key == doskey::kNone;
    if (key == doskey::kEscape)
        return Next::kLeave;
    return _isDemonstration ? Next::kScores : Next::kPlay;
}

// By 0x12db.
Game::Next Game::showScores() {
    if (isBestScore(_scores, _points))
        enterScore();
    DosKey key = _scoreScreens.showTable(_scores, _points, _isDemonstration);
    if (key == doskey::kNone)
        key = _scoreScreens.showCredits();
    _points = 0;
    if (key == doskey::kEscape)
        return Next::kLeave;
    _isDemonstration = key == doskey::kNone;
    return Next::kPlay;
}

void Game::enterScore() {
    _display.sound().playTune(Sound::Screen::kName);
    const std::string name = _scoreScreens.askName(_car);
    _display.sound().stopTune();
    addScore(_scores,
             {name.substr(0, name.find_last_not_of(' ') + 1), ScoreScreens::nameInTable(_data.cars[_car]), _points});
    if (!_saves.empty() && !replaceSaveFile(_saves / kScores, writeScores(_scores)))
        log::warning("testdrive: the scores can't be saved");
}

// By 0x163.
Game::Next Game::play(Error &error) {
    if (!chooseCar())
        return Next::kLeave;
    if (_display.isClosed())
        return Next::kNothing;
    return driveStages(error) == StageEnd::Way::kLeft ? Next::kIntro : Next::kScores;
}

// False if the player would rather leave.
bool Game::chooseCar() {
    if (_isCarChosen && !_isDemonstration) {
        bool isSame = true;
        const DosKey key = askSameCar(isSame);
        if (key == doskey::kEscape)
            return false;
        _isDemonstration = key == doskey::kNone;
        if (isSame)
            return true;
    }
    _display.sound().playTune(Sound::Screen::kCars);
    const CarPages::Choice choice = _carPages.choose(_isDemonstration, _seed);
    _display.sound().stopTune();
    _carLastSeen = choice.car;
    if (choice.key == doskey::kEscape)
        return false;
    _car = choice.car;
    _isCarChosen = choice.key == doskey::kEnter;
    _isDemonstration = choice.key == doskey::kNone;
    return true;
}

// By 0x2bf.
DosKey Game::askSameCar(bool &isSame) {
    constexpr int kTicks = 12000;
    const ProgramTexts &texts = _data.program.texts;
    Canvas &screen = _display.screen();
    screen.clear();
    while (true) {
        const auto draw = [&](const CentredLine &line, bool isChosen) {
            screen.drawCentred(_data.program, line.text, line.y, isChosen ? 0 : kWhite, isChosen ? kWhite : 0);
        };
        draw(texts.sameCar, isSame);
        draw(texts.newCar, !isSame);
        _display.startWait(kTicks);
        const DosKey key = _display.waitForKey();
        if (key == doskey::kNone || key == doskey::kEnter || key == doskey::kEscape || key == doskey::kClosed)
            return key;
        if (key == doskey::kUp || key == doskey::kDown)
            isSame = key == doskey::kUp;
    }
}

// By 0x1030. A demonstration is the last stage's beginning.
StageEnd::Way Game::driveStages(Error &error) {
    constexpr int kCars = 5;
    constexpr int kMoreCars = 2;
    constexpr int kTicksBefore = 400;
    constexpr size_t kLast = Program::kStages - 1;
    constexpr int kStepsPerSecond = 12; // nearly: there are 12.5
    int carsLeft = kCars;
    _points = 0;
    for (size_t stage = _isDemonstration ? kLast : 0;; ++stage) {
        _display.pause(kTicksBefore);
        _display.dropKeys();
        if (_display.isClosed())
            return StageEnd::Way::kLeft;
        StageEnd end;
        error = _driver.drive({_car, stage, _isDemonstration, carsLeft}, end);
        _display.sound().cut();
        _display.screen().openWindow();
        if (error || _display.isClosed())
            return StageEnd::Way::kLeft;
        if (end.way != StageEnd::Way::kDone) {
            if (end.way == StageEnd::Way::kGameOver)
                darken();
            else
                _points = 0;
            return end.way;
        }
        const int steps = std::max(end.steps, 1);
        StageReport report{stage, end.stretches * Driving::kStretch / steps, steps / kStepsPerSecond, 0};
        report.points = _isDemonstration ? 0 : pointsFor(stage, report.seconds);
        _points += report.points;
        if (stage == kLast)
            return end.way;
        carsLeft = end.carsLeft + kMoreCars;
        _display.sound().playTune(Sound::Screen::kGasStation);
        // The original finds the picture by the name that its page left (0x19b6).
        _gasStation.visit(_carLastSeen, report, _seed);
        _display.sound().stopTune();
        if (report.isTooSlow())
            return StageEnd::Way::kGameOver;
    }
}

// By 0x125d: the points go by how much longer it took than it might, and
// what there is to be had for that, where each stage has its own.
int Game::pointsFor(size_t stage, int seconds) {
    constexpr std::array<int, Program::kStages> kLeastSeconds = {98, 134, 131, 123, 153};
    constexpr std::array<int, Program::kStages> kMillions = {4, 5, 6, 7, 8};
    constexpr int kMillion = 1000000;
    constexpr int kPerSecond = 12;
    constexpr int kLeast = 100;
    const int late = (seconds - kLeastSeconds[stage]) * kPerSecond;
    return kMillions[stage] * kMillion / std::max(late, kLeast) + std::max(kLeast - late, 0);
}

// By 0x11f4, which gives each step a tick but doesn't wait for it.
void Game::darken() {
    constexpr int kSteps = 8;
    const Canvas black(Display::kWidth, Display::kHeight);
    for (int step = 0; step < kSteps; ++step) {
        _display.startWait(1);
        _display.screen().dissolveTo(black, step);
        _display.waitOut();
    }
}

// By 0x1de.
Game::Next Game::askToLeave() {
    constexpr uint8_t kBlue = 1;
    const CentredLine &question = _data.program.texts.leave;
    Canvas &screen = _display.screen();
    screen.clear();
    screen.drawCentred(_data.program, question.text, question.y, kWhite, kBlue);
    const DosKey key = _display.waitForAnyKey();
    return key == 'y' || key == 'Y' ? Next::kNothing : Next::kIntro;
}

} // namespace reluva::testdrive
