// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/journey.h"

#include "common/events.h"

#include <array>

namespace reluva::testdrive {

Journey::Journey(System &system, const GameData &data, size_t car)
    : _system(system), _data(data), _car(car), _driving(data.program), _screen(data) {
}

Error Journey::run() {
    constexpr int kColors = 16;
    if (Error err = _system.initGraphics(DrivingScreen::kWidth, DrivingScreen::kHeight, PixelFormat::kCLUT8))
        return err;
    std::array<Color, kColors> colors;
    for (size_t i = 0; i < colors.size(); ++i)
        colors[i] = _data.color(uint8_t(i));
    _system.setPalette(colors.data(), 0, kColors);
    _system.setMouseCursorVisible(false);
    _picture.create(DrivingScreen::kWidth, DrivingScreen::kHeight, PixelFormat::kCLUT8);
    _nextTick = _system.getMillis();

    for (size_t stage = 0; stage < Program::kStages; ++stage) {
        _driving.startStage(_data.cars[_car].figures, stage);
        if (Error err = _screen.start(_car, _driving.state()))
            return err;
        show();
        if (drive() == End::kOver)
            return Error::success();
    }
    // By 0x38eb.
    _screen.drawDealership();
    if (waitForKey() == End::kOver)
        return Error::success();
    _screen.drawNote();
    waitForKey();
    return Error::success();
}

// A stage, by 0x1e22 and what follows it. It's done once the car has
// stopped past the road's end.
Journey::End Journey::drive() {
    while (waitForTick() == End::kDone) {
        if (_isPaused && waitWhilePaused() == End::kOver)
            return End::kOver;
        if (!_driving.tick(_keys.controls()))
            continue;
        _keys.endStep();
        const DrivingState &state = _driving.state();
        _screen.draw(state);
        show();
        if (state.outcome == Outcome::kLeft)
            return End::kOver;
        if (state.outcome == Outcome::kRoadEnd && state.speed == 0)
            return End::kDone;
        if (state.outcome == Outcome::kWrecked && changeCar() == End::kOver)
            return End::kOver;
    }
    return End::kOver;
}

// By 0x1ec0 and 0x392c. The original cracks the windscreen as fast as it
// can draw it.
Journey::End Journey::changeCar() {
    for (size_t moment = 0; moment < Program::kCracks; ++moment) {
        _screen.drawCracks(_driving.state(), moment);
        show();
        if (waitForStep() == End::kOver)
            return End::kOver;
    }
    if (_driving.state().carsLeft > 1 && waitForKey() == End::kOver)
        return End::kOver;
    if (!_driving.nextCar()) {
        _screen.drawGameOver();
        waitForKey();
        return End::kOver;
    }
    _screen.startCar(_driving.state());
    show();
    _keys.endStep();
    _isPaused = false;
    return End::kDone;
}

void Journey::show() {
    _picture.pixels = _screen.canvas().pixels();
    _system.updateScreen(_picture);
}

// Ticks missed are made up for, but not after more than a moment, as when
// the window was being moved.
Journey::End Journey::waitForTick() {
    constexpr uint64_t kMillis = 10;
    constexpr uint64_t kMostLate = 200;
    const uint64_t now = _system.getMillis();
    if (now < _nextTick)
        _system.delayMillis(uint32_t(_nextTick - now));
    else if (now > _nextTick + kMostLate)
        _nextTick = now;
    _nextTick += kMillis;
    return takeEvents() ? End::kDone : End::kOver;
}

Journey::End Journey::waitForStep() {
    for (int i = 0; i < Driving::kTicksPerStep; ++i)
        if (waitForTick() == End::kOver)
            return End::kOver;
    return End::kDone;
}

// By 0x1f7b.
Journey::End Journey::waitForKey() {
    _isKeyTyped = false;
    while (!_isKeyTyped) {
        show();
        if (waitForStep() == End::kOver)
            return End::kOver;
    }
    return End::kDone;
}

Journey::End Journey::waitWhilePaused() {
    while (_isPaused) {
        show();
        if (waitForStep() == End::kOver)
            return End::kOver;
    }
    return End::kDone;
}

// False once the player has closed the game.
bool Journey::takeEvents() {
    Event event;
    while (_system.pollEvent(event)) {
        if (event.type == EventType::kQuit || event.type == EventType::kReturnToLauncher)
            return false;
        if (event.type == EventType::kFocusLost)
            _keys.releaseAll();
        else if (event.type == EventType::kKeyUp)
            _keys.release(event.key);
        else if (event.type == EventType::kKeyDown && !event.repeat)
            takeKey(event.key);
    }
    return true;
}

// Any key ends a pause, and one that's typed does nothing else (0x5d47).
void Journey::takeKey(uint32_t key) {
    if (key >= key::kLShift)
        return;
    const bool isTyped = DrivingKeys::isTyped(key);
    _isKeyTyped = _isKeyTyped || isTyped;
    if (!_isPaused && key == 'p') {
        _isPaused = true;
        return;
    }
    if (!_isPaused || !isTyped)
        _keys.press(key);
    _isPaused = false;
}

} // namespace reluva::testdrive
