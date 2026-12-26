// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/testdrive/game/player_driver.h"

#include <cstdlib>
#include <optional>

namespace reluva::testdrive {

PlayerDriver::PlayerDriver(Display &display, const GameData &data, bool isSmooth)
    : _display(display), _data(data), _driving(data.program), _screen(data, isSmooth) {
}

// By 0x1dc0.
Error PlayerDriver::drive(const StageStart &start, StageEnd &end) {
    _driving.setCarsLeft(start.carsLeft);
    _driving.startStage(_data.cars[start.car].figures, start.stage, start.isDemonstration);
    if (Error err = _screen.start(start.car, _driving.state()))
        return err;
    _keys.releaseAll();
    _display.input().setPlace(PlayerInput::Place::kDriving);
    setPaused(false);
    Sound &sound = _display.sound();
    sound.cut();
    sound.startDriving(_driving.state());
    show();
    end.way = driveOn();
    sound.stopDriving();
    if (end.way == StageEnd::Way::kDone && start.stage + 1 == Program::kStages) {
        // By 0x38eb.
        _screen.drawDealership();
        waitForKey();
        _screen.drawNote();
        waitForKey();
    }
    _display.input().setPlace(PlayerInput::Place::kScreens);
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
    const DrivingState &state = _driving.state();
    while (waitForTick()) {
        while (_isPaused && waitForTick())
            ;
        const bool isStep = _driving.tick(controls());
        _display.sound().follow(state);
        if (!isStep) {
            _screen.drawBetween(int(state.ticks % Driving::kTicksPerStep));
            show();
            continue;
        }
        _keys.endStep();
        _screen.draw(state);
        if (Dashboard::isRadarNear(state))
            _display.sound().beep();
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
    _display.sound().stopDriving();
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
    _display.sound().startDriving(_driving.state());
    show();
    _keys.endStep();
    _display.input().resetGear();
    setPaused(false);
    return !_display.isClosed();
}

void PlayerDriver::show() {
    _display.screen() = _screen.canvas();
}

// False once the player has closed the game.
bool PlayerDriver::waitForTick() {
    if (!_display.waitForTick())
        return false;
    Input input;
    while (_display.nextInput(input)) {
        if (input.event.type == EventType::kFocusLost)
            _keys.releaseAll();
        else if (input.change == Input::Change::kReleased)
            _keys.release(input.act);
        else if (input.change == Input::Change::kPressed)
            takeInput(input);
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

// Any key ends a pause (0x5d47), and one that's typed does nothing else,
// but for the sound's, which don't end it.
void PlayerDriver::takeInput(const Input &input) {
    if (input.act == Act::kNone && (input.event.type != EventType::kKeyDown || input.event.key >= key::kLShift))
        return;
    const bool isSound = _display.takeSound(input);
    if (isSound && _isPaused)
        return;
    const bool isTyped = DrivingKeys::isTyped(input);
    _isKeyTyped = _isKeyTyped || (isTyped && !isSound);
    if (!_isPaused && input.act == Act::kPause) {
        setPaused(true);
        return;
    }
    if (!_isPaused || !isTyped)
        _keys.press(input);
    setPaused(false);
}

// A wheel is followed by steering to where it is, as far as the original's
// steps go: by 230 to where the road goes, and by 115 past it.
Controls PlayerDriver::controls() {
    constexpr int kFurthest = 3776;
    constexpr int kNear = 58; // half a step, so that it settles
    const DrivingState &state = _driving.state();
    if (state.demonstration)
        return _keys.controls();
    PlayerInput &input = _display.input();
    int turn = 0;
    if (const std::optional<float> wheel = input.wheel()) {
        const int right = int(*wheel * float(kFurthest)) + state.steering; // it's below 0 to the right
        turn = std::abs(right) < kNear ? 0 : right > 0 ? 1 : -1;
    }
    Controls controls = _keys.controls(turn);
    controls.joystick = input.hasController();
    controls.gear = input.gear(_driving.gears(), state.gear);
    return controls;
}

void PlayerDriver::setPaused(bool isPaused) {
    _isPaused = isPaused;
    _display.sound().setPaused(isPaused);
}

} // namespace reluva::testdrive
