// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/driving_screen.h"

#include "engines/testdrive/game/moment.h"

#include <utility>

namespace reluva::testdrive {

DrivingScreen::DrivingScreen(const GameData &data, bool isSmooth)
    : _isSmooth(isSmooth), _canvas(kWidth, kHeight), _road(data, isSmooth), _dashboard(data), _data(data) {
}

// By 0x1dc0.
Error DrivingScreen::start(size_t car, const DrivingState &state) {
    if (Error err = _road.load(car))
        return err;
    if (Error err = _dashboard.load(car))
        return err;
    ShapeFinder finder(_data);
    const char *file = "XROADA.PES";
    _gameOver = {finder.find(file, "govr"), finder.find(file, "gvrm")};
    _dealership = finder.find(file, "deal");
    _note = finder.find(file, "note");
    if (Error err = finder.error())
        return err;
    _dashboard.start(_canvas);
    startCar(state);
    return Error::success();
}

void DrivingScreen::startCar(const DrivingState &state) {
    _road.reset();
    _last = state;
    draw(state);
}

// By 0x1e22. The step that ends a drive leaves the view as it was: such a
// step comes by the timer while the original is drawing, and there's no
// more of that after it (0x1e69).
void DrivingScreen::draw(const DrivingState &state) {
    _before = std::exchange(_last, state);
    if (state.policeSent)
        _road.sendPolice();
    drawRoad(1);
    _dashboard.draw(_canvas, state);
}

void DrivingScreen::drawBetween(int ticks) {
    if (_isSmooth)
        drawRoad(ticks + 1);
}

// The road is seen to come to where the last step took it as the next one is due.
void DrivingScreen::drawRoad(int part) {
    if (_last.outcome != Outcome::kDriving && _last.outcome != Outcome::kRoadEnd)
        return;
    _road.draw(_isSmooth ? momentBetween(_before, _last, part, Driving::kTicksPerStep) : _last);
    showRoad();
}

void DrivingScreen::drawCracks(const DrivingState &state, size_t moment) {
    _road.drawCracks(_isSmooth ? momentBetween(state, state, 1, 1) : state, moment);
    showRoad();
}

// By 0x3af7.
void DrivingScreen::showRoad() {
    _canvas.setWindow({0, RoadPicture::kTop, kWidth, RoadPicture::kBottom});
    _canvas.copy(_road.canvas(), {});
    _canvas.openWindow();
}

// By 0x1eda.
void DrivingScreen::drawGameOver() {
    _canvas.drawInPlace(*_gameOver.outline, *_gameOver.shape);
}

// By 0x38f0.
void DrivingScreen::drawDealership() {
    _canvas.setWindow({0, RoadPicture::kTop, kWidth, kHeight});
    _canvas.drawInPlace(*_dealership, Canvas::Way::kCopy);
    _canvas.openWindow();
    _canvas.drawInPlace(_road.mirror(), Canvas::Way::kAnd);
}

void DrivingScreen::drawNote() {
    _canvas.drawInPlace(*_note, Canvas::Way::kCopy);
}

} // namespace reluva::testdrive
