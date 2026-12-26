// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/mission_controls.h"

#include "emulation/x86/win32.h"

#include <algorithm>
#include <utility>

namespace reluva::jedi {

namespace {

// Where the settings' file has them.
constexpr size_t kKeysAt = 201;
constexpr size_t kButtonsAt = 242;

// When an action's key works, but for those that always do.
enum class When { kAlways, kWalking, kStrafing };

struct Action {
    size_t place;
    bool PlayerControls::*control;
    When when = When::kAlways;
};

// The words at 0xe62b8 say when each works. 19, 20, 23 and 24 never do.
constexpr Action kKeyActions[] = {
    {0, &PlayerControls::turnRight, When::kWalking},
    {1, &PlayerControls::turnLeft, When::kWalking},
    {2, &PlayerControls::forward},
    {3, &PlayerControls::back},
    {4, &PlayerControls::run},
    {5, &PlayerControls::slow},
    {6, &PlayerControls::fire},
    {7, &PlayerControls::fireSecond},
    {8, &PlayerControls::stepRight},
    {9, &PlayerControls::stepLeft},
    {10, &PlayerControls::stepRight, When::kStrafing},
    {11, &PlayerControls::stepLeft, When::kStrafing},
    {12, &PlayerControls::crouch},
    {13, &PlayerControls::use},
    {14, &PlayerControls::jump},
    {15, &PlayerControls::lookAhead},
    {21, &PlayerControls::lookUp},
    {22, &PlayerControls::lookDown},
};
constexpr size_t kRunKey = 4;
constexpr size_t kSlowKey = 5;
constexpr size_t kStrafeKey = 16;

// The map's, by scan code, whatever the settings say.
constexpr size_t kLooseMap = 0x29;
constexpr size_t kZoomIn = 0xd;
constexpr size_t kZoomOut = 0xc;
constexpr std::array<size_t, 4> kArrows{0x48, 0x50, 0x4b, 0x4d};

// The words at 0xe630a.
constexpr Action kButtonActions[] = {
    {2, &PlayerControls::forward}, {3, &PlayerControls::back}, {5, &PlayerControls::crouch},
    {6, &PlayerControls::use},     {7, &PlayerControls::jump}, {8, &PlayerControls::lookAhead},
    {11, &PlayerControls::fire},   {12, &PlayerControls::run}, {13, &PlayerControls::slow},
};
constexpr size_t kMouseTurn = 0;
constexpr size_t kMouseForward = 1;
constexpr size_t kMouseStep = 4;
constexpr size_t kStrafeButton = 9;

// What the original tells the mouse's driver for each sensitivity (0x1800b):
// in hundredths, of which 50 are the mouse's own steps.
struct Sensitivity {
    int across;
    int down;
};
constexpr Sensitivity kSensitivities[GameSettings::kMaxMouseSensitivity + 1] = {
    {0, 0}, {20, 26}, {35, 27}, {55, 28}, {65, 29}, {70, 30}, {75, 31}, {80, 32}, {85, 33}, {100, 34},
};
constexpr double kOwnSteps = 50;

int takeWhole(double &moved) {
    const int whole = int(moved);
    moved -= whole;
    return whole;
}

} // namespace

void MissionControls::set(const GameSettings &settings) {
    std::copy_n(&settings.file[kKeysAt], _keys.size(), _keys.begin());
    std::copy_n(&settings.file[kButtonsAt], _buttons.size(), _buttons.begin());
    const Sensitivity &sensitivity = kSensitivities[size_t(settings.mouseSensitivity)];
    _across = sensitivity.across / kOwnSteps;
    _down = sensitivity.down / kOwnSteps;
    if (settings.mouseSensitivity == 0)
        _buttons.fill(kNothing);
}

void MissionControls::handle(const Event &event) {
    switch (event.type) {
    case EventType::kKeyDown:
    case EventType::kKeyUp: {
        uint32_t windowsCode = 0;
        uint32_t scanCode = 0;
        // Keys alike but for their place, such as the arrows and the keypad's, are one to the game.
        if (x86::windowsKey(event.key, windowsCode, scanCode) && (scanCode & 0x7f) != 0)
            _isDown[scanCode & 0x7f] = event.type == EventType::kKeyDown;
        break;
    }
    case EventType::kMouseMove:
        _movedAcross += event.moveX * _across;
        _movedDown += event.moveY * _down;
        break;
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        const Input button = event.button == MouseButton::kLeft     ? kLeft
                             : event.button == MouseButton::kRight  ? kRight
                             : event.button == MouseButton::kMiddle ? kMiddle
                                                                    : kNothing;
        _isPressed[button] = button != kNothing && event.type == EventType::kMouseDown;
        break;
    }
    case EventType::kFocusLost:
        release();
        break;
    default:
        break;
    }
}

void MissionControls::release() {
    _isDown.fill(false);
    _isPressed.fill(false);
    _movedAcross = _movedDown = 0;
}

PlayerControls MissionControls::take(bool areArrowsTheirs) {
    std::array<bool, 4> arrows{};
    for (size_t i = 0; i < arrows.size() && !areArrowsTheirs; ++i)
        arrows[i] = std::exchange(_isDown[kArrows[i]], false);
    PlayerControls controls;
    const bool isStrafing = isKeyDown(kStrafeKey) || isButtonDown(kStrafeButton);
    const auto works = [isStrafing](When when) {
        return when == When::kAlways || (when == When::kStrafing) == isStrafing;
    };
    for (const Action &action : kKeyActions)
        if (works(action.when) && isKeyDown(action.place))
            controls.*action.control = true;
    for (const Action &action : kButtonActions)
        if (isButtonDown(action.place))
            controls.*action.control = true;
    for (size_t i = 0; i < arrows.size() && !areArrowsTheirs; ++i)
        _isDown[kArrows[i]] = arrows[i];

    // 0x2ae00: turning goes by where the mouse is, walking by how fast it goes.
    const int across = takeWhole(_movedAcross);
    const int down = takeWhole(_movedDown);
    if (!isStrafing)
        controls.mouseTurn = _buttons[kMouseTurn] == kAcross      ? across * 2
                             : _buttons[kMouseTurn] == kDownwards ? down
                                                                  : 0;
    const auto speedOf = [across, down](uint8_t input) {
        return input == kAcrossSlowly ? across << 7 : input == kDownwardsSlowly ? down << 6 : 0;
    };
    if (isStrafing)
        controls.mouseStep = speedOf(_buttons[kMouseStep]);
    controls.mouseForward = -speedOf(_buttons[kMouseForward]);
    return controls;
}

Automap::Controls MissionControls::mapControls() const {
    Automap::Controls controls;
    controls.isLoose = _isDown[kLooseMap];
    controls.up = _isDown[kArrows[0]];
    controls.down = _isDown[kArrows[1]];
    controls.left = _isDown[kArrows[2]];
    controls.right = _isDown[kArrows[3]];
    controls.zoomIn = _isDown[kZoomIn];
    controls.zoomOut = _isDown[kZoomOut];
    controls.run = isKeyDown(kRunKey);
    controls.slow = isKeyDown(kSlowKey);
    return controls;
}

} // namespace reluva::jedi
