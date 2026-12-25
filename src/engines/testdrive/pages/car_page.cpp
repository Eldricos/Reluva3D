// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/pages/viewers.h"

#include <algorithm>

namespace reluva::testdrive {

size_t CarPage::handleKey(uint32_t key, size_t shown) {
    constexpr size_t kStep = 5;
    if (key == key::kUp)
        _needles = std::min(_needles + kStep, Needle::kPositions - 1);
    else if (key == key::kDown)
        _needles -= std::min(_needles, kStep);
    else if (key == 'g')
        ++_gear;
    else if (key == 'p')
        _choice = !_choice;
    return shown;
}

void CarPage::draw(Surface &screen, size_t shown, uint64_t now) {
    const GameData::Car &car = _data.cars[shown];
    if (_choice)
        drawChoice(screen, car, now);
    else
        drawInside(screen, car);
    drawHeading(screen, shown, count(), car.name + (_choice ? "  the page it's chosen on" : "  from inside"));
    drawKeys(screen, "Left/Right: car  Up/Down: needles  G: gear  P: inside or its page");
}

void CarPage::drawInside(Surface &screen, const GameData::Car &car) const {
    const CarFigures &figures = car.figures;
    const std::string file = car.name + ".PES";
    const size_t gear = _gear % size_t(figures.gears + 1);
    const auto shape = [&](const char *name) { return _data.shape(file, name); };

    GameScreen inside;
    for (const char *name : {"dash", "roof", "gbox"})
        if (const Shape *part = shape(name))
            inside.draw(*part, part->place);
    if (const Shape *mirror = shape("mirr"))
        inside.drawOutline(*mirror, mirror->place);
    // The knob, its outline first (0x3563).
    const Point at = figures.leverInGear[gear];
    if (const Shape *outline = shape("gnab"))
        inside.drawOutline(*outline, {at.x - outline->hotSpot.x, at.y - outline->hotSpot.y});
    if (const Shape *knob = shape("gnob"))
        inside.drawInto(*knob, {at.x - knob->hotSpot.x, at.y - knob->hotSpot.y});
    constexpr uint8_t kWhite = 15;
    if (figures.hasNeedles)
        for (const Needle *needle : {&figures.speedometer, &figures.tachometer})
            inside.line(needle->pivot, needle->end[_needles], kWhite);
    inside.show(screen, _data);

    int y = kViewerLine + 44;
    const auto say = [&](const std::string &text) {
        write(screen, 8, y, text);
        y += 12;
    };
    say("gears " + std::to_string(figures.gears) + ", red line " + std::to_string(figures.redLine) + " revs, grip " +
        std::to_string(figures.grip) + ", slide " + std::to_string(figures.slide));
    std::string ratios = "ratios";
    for (int i = 1; i <= figures.gears; ++i)
        ratios += " " + std::to_string(figures.ratios[size_t(i)]);
    say(ratios);
    say("the lever is in " + (gear == 0 ? "neutral" : "gear " + std::to_string(gear)));
    say(figures.hasNeedles
            ? "both needles at position " + std::to_string(_needles) + " of " + std::to_string(Needle::kPositions - 1)
            : "digits, no needles");
    say("torque, for each 128 revs, the red line marked:");
    for (size_t i = 0; i < figures.torque.size(); ++i) {
        const bool past = int(i) * 128 > figures.redLine;
        const int left = 8 + int(i) * 4;
        const int bottom = kViewerLine + 216;
        fillBox(screen, {left, bottom - figures.torque[i] / 3, left + 3, bottom},
                past ? Color{220, 70, 60} : Color{120, 190, 230});
    }
}

void CarPage::drawChoice(Surface &screen, const GameData::Car &car, uint64_t now) const {
    const std::string file = car.name + "SB.PES";
    // A tick is 10 ms: a new picture of the window every 30, of the wheels every 6 (0x0f38, 0x0f68).
    constexpr uint64_t kWindow = 300;
    constexpr uint64_t kWheels = 60;
    const auto turned = [now](const std::vector<std::string> &names, uint64_t each) {
        return names.empty() ? std::string() : names[size_t(now / each % names.size())];
    };
    GameScreen page;
    // The name is over the car's corner, so it's last.
    for (const std::string &name :
         {std::string("stat"), std::string("car"), turned(car.page.frontWheel, kWheels),
          turned(car.page.rearWheel, kWheels), turned(car.page.window, kWindow), std::string("name")})
        if (const Shape *part = _data.shape(file, name))
            page.draw(*part, part->place);
    page.show(screen, _data);
}

} // namespace reluva::testdrive
