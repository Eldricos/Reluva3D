// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/player_driver.h"

#include "common/events.h"

namespace reluva::testdrive {

PlayerDriver::PlayerDriver(Display &display, const GameData &data)
    : _display(display), _data(data), _driving(data.program), _screen(data) {
}

// By 0x1dc0.
Error PlayerDriver::drive(const StageStart &start, StageEnd &end) {
    _driving.setCarsLeft(start.carsLeft);
    _driving.startStage(_data.cars[start.car].figures, start.stage, start.isDemonstration);
    if (Error err = _screen.start(start.car, _driving.state()))
        return err;
    _keys.releaseAll();
    _isPaused = false;
    show();
    end.way = driveOn();
    if (end.way == StageEnd::Way::kDone && start.stage + 1 == Program::kStages) {
        // By 0x38eb.
        _screen.drawDealership();
        waitForKey();
        _screen.drawNote();
        waitForKey();
    }
    const DrivingState &state = _driving.state();
    end.stretches = state.place - Driving::kStart;
    end.steps = state.time;
    end.carsLeft = state.carsLeft;
    return Error::success();
}

// By 0x1e22 and what follows it. The stage is done once the car has stopped
// past the road's end.
StageEnd::Way PlayerDriver::driveOn() {
    constexpr int kDemonstrationSteps = 720;
    while (waitForTick()) {
        while (_isPaused && waitForStep())
            ;
        if (!_driving.tick(_keys.controls()))
            continue;
        _keys.endStep();
        const DrivingState &state = _driving.state();
        _screen.draw(state);
        show();
        if (state.outcome == Outcome::kLeft || (state.demonstration && state.time > kDemonstrationSteps))
            return StageEnd::Way::kLeft;
        if (state.outcome == Outcome::kRoadEnd && state.speed == 0)
            return StageEnd::Way::kDone;
        if (state.outcome == Outcome::kWrecked && !changeCar())
            return StageEnd::Way::kGameOver;
    }
    return StageEnd::Way::kLeft;
}

// By 0x1ec0 and 0x392c. The original cracks the windscreen as fast as it
// can draw it.
bool PlayerDriver::changeCar() {
    for (size_t moment = 0; moment < Program::kCracks; ++moment) {
        _screen.drawCracks(_driving.state(), moment);
        show();
        if (!waitForStep())
            return false;
    }
    if (_driving.state().carsLeft > 1)
        waitForKey();
    if (!_driving.nextCar()) {
        _screen.drawGameOver();
        waitForKey();
        return false;
    }
    _screen.startCar(_driving.state());
    show();
    _keys.endStep();
    _isPaused = false;
    return !_display.isClosed();
}

void PlayerDriver::show() {
    _display.screen() = _screen.canvas();
}

// False once the player has closed the game.
bool PlayerDriver::waitForTick() {
    if (!_display.waitForTick())
        return false;
    Event event;
    while (_display.nextEvent(event)) {
        if (event.type == EventType::kFocusLost)
            _keys.releaseAll();
        else if (event.type == EventType::kKeyUp)
            _keys.release(event.key);
        else if (event.type == EventType::kKeyDown && event.repeat)
            _keys.repeat(event.key);
        else if (event.type == EventType::kKeyDown)
            takeKey(event.key);
    }
    return !_display.isClosed();
}

bool PlayerDriver::waitForStep() {
    for (int i = 0; i < Driving::kTicksPerStep; ++i)
        if (!waitForTick())
            return false;
    return true;
}

// By 0x1f7b, which waits for none in a demonstration.
bool PlayerDriver::waitForKey() {
    show();
    _isKeyTyped = _driving.state().demonstration;
    while (!_isKeyTyped)
        if (!waitForStep())
            return false;
    return true;
}

// Any key ends a pause, and one that's typed does nothing else (0x5d47).
void PlayerDriver::takeKey(uint32_t key) {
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
