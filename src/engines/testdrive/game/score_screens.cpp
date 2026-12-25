// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/score_screens.h"

#include "common/text.h"
#include "engines/testdrive/game/shape_finder.h"

namespace reluva::testdrive {

namespace {

constexpr uint8_t kBlue = 1;
constexpr uint8_t kTurquoise = 3;
constexpr uint8_t kBrightTurquoise = 12;
constexpr uint8_t kWhite = 15;
constexpr int kLetter = 8;

} // namespace

std::string ScoreScreens::nameInTable(const GameData::Car &car) {
    return text::toLower(car.name);
}

Error ScoreScreens::load() {
    constexpr size_t kShapeName = 4;
    ShapeFinder finder(_data);
    _bigLogos.clear();
    _smallLogos.clear();
    for (const GameData::Car &car : _data.cars) {
        const std::string name = nameInTable(car).substr(0, kShapeName);
        _bigLogos.push_back(finder.find("LLOGO.PES", name));
        _smallLogos.push_back(finder.find("SLOGO.PES", name));
    }
    return finder.error();
}

// By 0x1482.
std::string ScoreScreens::askName(size_t car) {
    constexpr Point kQuestion(20, 180);
    constexpr Rect kFrame(172, 175, 317, 191);
    constexpr int kTicks = 3000;
    const ProgramTexts &texts = _data.program.texts;
    Canvas &screen = _display.screen();
    screen.clear();
    screen.drawInPlace(*_bigLogos[car], Canvas::Way::kCopy);
    for (const CentredLine &line : texts.qualified)
        screen.drawCentred(_data.program, line.text, line.y, kTurquoise, 0);
    screen.drawText(_data.program, texts.enterName, kQuestion, kTurquoise, 0);
    screen.drawFrame(kFrame, kWhite);

    _display.setTyping(true);
    NameEntry name;
    DosKey key = doskey::kNone;
    do {
        name.type(key);
        drawName(name);
        _display.startWait(kTicks);
        key = _display.waitForKey();
    } while (key != doskey::kNone && key != doskey::kEnter && key != doskey::kClosed);
    _display.setTyping(false);
    return name.text();
}

void ScoreScreens::drawName(const NameEntry &name) {
    constexpr Point kPlace(184, 180);
    constexpr int kLine = 2; // what's under a letter that's to be typed over
    Canvas &screen = _display.screen();
    screen.drawText(_data.program, name.text(), kPlace, kTurquoise, 0);
    const int x = kPlace.x + int(name.cursor()) * kLetter;
    const int height = name.isInserting() ? kLetter : kLine;
    screen.invert({x, kPlace.y + kLetter - height, x + kLetter, kPlace.y + kLetter});
}

// By 0x16d7. The first four have their cars' pictures.
DosKey ScoreScreens::showTable(const std::vector<Score> &scores, int points, bool isDemonstration) {
    constexpr size_t kWithCars = 4;
    constexpr int kScoreX = 90;
    constexpr int kFirstY = 15;
    constexpr int kSmallFirstY = 105;
    constexpr int kSmallRow = 10;
    constexpr int kCarRow = 35;
    constexpr Point kFirstCar(34, 20);
    constexpr int kMessageY = 190;
    constexpr size_t kDigits = 7;
    constexpr int kTicks = 2000;
    const Program &program = _data.program;
    Canvas &screen = _display.screen();
    screen.clear();
    screen.drawCentred(program, program.texts.bestScores.text, program.texts.bestScores.y, kBrightTurquoise, 0);
    for (size_t i = 0; i < kMostScores; ++i) {
        const Score score = i < scores.size() ? scores[i] : Score{};
        const int row = int(i);
        const bool hasCar = i < kWithCars;
        for (size_t car = 0; hasCar && car < _data.cars.size(); ++car)
            if (text::toLower(score.car) == nameInTable(_data.cars[car]))
                screen.draw(*_smallLogos[car], {kFirstCar.x, kFirstCar.y + row * kCarRow}, Canvas::Way::kCopy);
        std::string line = std::to_string(score.points);
        line.insert(0, kDigits - std::min(kDigits, line.size()), ' ');
        const int y = hasCar ? kFirstY + row * kCarRow : kSmallFirstY + row * kSmallRow;
        screen.drawText(program, line + "  " + score.driver, {kScoreX, y}, kWhite, 0);
    }
    if (isDemonstration)
        screen.drawCentred(program, program.texts.joystickKeys.text, kMessageY, kWhite, 0);
    else if (points > 0)
        screen.drawCentred(program, withNumbers(program.texts.yourScore, {points}), kMessageY, kWhite, 0);
    _display.dropKeys();
    _display.startWait(kTicks);
    return _display.waitForKey();
}

// By 0x186e.
DosKey ScoreScreens::showCredits() {
    constexpr int kTicks = 1000;
    const Program &program = _data.program;
    Canvas &screen = _display.screen();
    screen.clear();
    for (const CentredLine &line : program.texts.creditHeadings)
        screen.drawCentred(program, line.text, line.y, kWhite, kBlue);
    for (const CentredLine &line : program.texts.credits)
        screen.drawCentred(program, line.text, line.y, kWhite, 0);
    _display.startWait(kTicks);
    return _display.waitForKey();
}

} // namespace reluva::testdrive
