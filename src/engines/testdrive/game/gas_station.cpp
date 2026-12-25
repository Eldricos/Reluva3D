// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/gas_station.h"

#include "common/random.h"
#include "engines/testdrive/game/shape_finder.h"

#include <algorithm>

namespace reluva::testdrive {

namespace {

constexpr int kLeastSpeed = 50;

// How fast that was, from 0, as ProgramTexts::remarks has it (0x1b7f).
size_t paceOf(int averageSpeed) {
    constexpr std::array kAbove = {105, 95, 65, kLeastSpeed - 1};
    return size_t(std::ranges::find_if(kAbove, [&](int speed) { return averageSpeed > speed; }) - kAbove.begin());
}

} // namespace

bool StageReport::isTooSlow() const {
    return averageSpeed < kLeastSpeed;
}

// The attendants' names are at DS:0x7bc.
Error GasStation::load() {
    ShapeFinder finder(_data);
    const char *file = "GAS.PES";
    _station = finder.find(file, "gas");
    _attendants = {finder.find(file, "don"), finder.find(file, "john"), finder.find(file, "kevn"),
                   finder.find(file, "tony")};
    _cars.clear();
    for (const GameData::Car &car : _data.cars)
        _cars.push_back(finder.find(car.name + "SB.PES", "gcar"));
    return finder.error();
}

// By 0x1993.
void GasStation::visit(size_t car, const StageReport &report, uint32_t &seed) {
    Canvas picture(Display::kWidth, Display::kHeight);
    dissolveTo(picture);
    for (const Shape *shape : {_station, _attendants[report.stage], _cars[car]})
        picture.drawInPlace(*shape, Canvas::Way::kCopy);
    dissolveTo(picture);
    say(remarks(report, seed));
    _display.waitForAnyKey();
    _display.screen().clear();
}

void GasStation::dissolveTo(const Canvas &picture) {
    constexpr int kSteps = 8;
    constexpr int kTicks = 10;
    for (int step = 0; step < kSteps; ++step) {
        _display.startWait(kTicks);
        _display.screen().dissolveTo(picture, step);
        _display.waitOut();
    }
}

// By 0x1b36. Some remarks have no second line.
std::vector<std::string> GasStation::remarks(const StageReport &report, uint32_t &seed) const {
    constexpr int kMinute = 60;
    const ProgramTexts &texts = _data.program.texts;
    const auto pick = [&] { return size_t(random::msvcRand(seed)) % ProgramTexts::kRemarks; };
    const auto &remark = texts.remarks[paceOf(report.averageSpeed)][pick()];
    std::vector<std::string> lines(remark.begin(), remark.end());
    lines.push_back(withNumbers(texts.average, {report.averageSpeed}));
    const int minutes = report.seconds / kMinute;
    if (minutes == 0)
        lines.push_back(withNumbers(texts.seconds, {report.seconds}));
    else
        lines.push_back(
            withNumbers(minutes == 1 ? texts.oneMinute : texts.minutes, {minutes, report.seconds % kMinute}));
    lines.push_back(texts.worth);
    lines.push_back(withNumbers(texts.points, {report.points}));
    if (!report.isTooSlow())
        lines.push_back(texts.warnings[pick()]);
    lines.push_back(texts.pressKey);
    std::erase(lines, "");
    return lines;
}

// By 0x1d20: the lines come up from below the screen, one after another. A
// key has them come as fast as they can.
void GasStation::say(const std::vector<std::string> &lines) {
    constexpr int kRow = 8;
    constexpr int kTop = 176;
    constexpr uint8_t kWhite = 15;
    constexpr int kTicksBefore = 50;
    constexpr int kTicksPerPixel = 15;
    constexpr int kTicksPerLine = 100;
    Canvas picture(Display::kWidth, Display::kHeight);
    for (size_t i = 0; i < lines.size(); ++i)
        picture.drawText(_data.program, lines[i], {0, int(i) * kRow}, kWhite, 0);
    _display.pause(kTicksBefore);
    Canvas &screen = _display.screen();
    int ticks = kTicksPerPixel;
    int y = Display::kHeight - 1;
    for (size_t i = 0; i < lines.size(); ++i) {
        for (int row = 0; row < kRow; ++row) {
            _display.startWait(ticks);
            screen.setWindow({0, kTop, Display::kWidth, Display::kHeight});
            screen.copy(picture, {0, y});
            screen.openWindow();
            if (_display.waitForKey() != doskey::kNone)
                ticks = 1;
            y--;
        }
        _display.pause(kTicksPerLine);
    }
}

} // namespace reluva::testdrive
