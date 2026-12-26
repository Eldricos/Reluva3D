// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/game/mission_controls.h"

#include "emulation/x86/win32.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace reluva::jedi {

namespace {

// Where the settings' file has them.
constexpr size_t kKeysAt = 201;
constexpr size_t kJoystickAt = 226;
constexpr size_t kMouseAt = 242;

struct Held {
    Control control;
    bool PlayerControls::*does;
};

// The words at 0xe62b8, 0xe62ea and 0xe630a say when each action works.
// Turning isn't here: with strafe mode it's stepping aside.
constexpr Held kHeld[] = {
    {Control::kForward, &PlayerControls::forward},     {Control::kBackward, &PlayerControls::back},
    {Control::kSpeedMode, &PlayerControls::run},       {Control::kSlowMode, &PlayerControls::slow},
    {Control::kFirePrimary, &PlayerControls::fire},    {Control::kFireSecondary, &PlayerControls::fireSecond},
    {Control::kStrafeLeft, &PlayerControls::stepLeft}, {Control::kStrafeRight, &PlayerControls::stepRight},
    {Control::kCrouch, &PlayerControls::crouch},       {Control::kNudge, &PlayerControls::use},
    {Control::kJump, &PlayerControls::jump},           {Control::kCentreView, &PlayerControls::lookAhead},
    {Control::kViewUp, &PlayerControls::lookUp},       {Control::kViewDown, &PlayerControls::lookDown},
};
// The keys that step aside in strafe mode have places of their own.
constexpr size_t kStrafeRightKey = 10;
constexpr size_t kStrafeLeftKey = 11;

// What the mouse and the joystick do across in strafe mode is an action of its own.
constexpr size_t kMouseStep = 4;
constexpr size_t kStickStrafe = 2;

// The map's keys, by scan code, whatever the settings say.
constexpr size_t mapKeyOf(Control control) {
    switch (control) {
    case Control::kMoveMap:
        return 0x29;
    case Control::kMapUp:
        return 0x48;
    case Control::kMapDown:
        return 0x50;
    case Control::kMapLeft:
        return 0x4b;
    case Control::kMapRight:
        return 0x4d;
    case Control::kZoomIn:
        return 0x0d;
    case Control::kZoomOut:
        return 0x0c;
    default:
        return 0;
    }
}
constexpr std::array<Control, 4> kArrows{Control::kMapUp, Control::kMapDown, Control::kMapLeft, Control::kMapRight};

/** The control a key does once each time, if there's one (0x120b2). */
Control commandOf(uint32_t pressed, bool withAlt) {
    struct Key {
        uint32_t key;
        Control control;
    };
    constexpr Key kKeys[] = {
        {key::kF1, Control::kDataPad},
        {key::kF1 + 1, Control::kGoggles},
        {key::kF1 + 2, Control::kCleats},
        {key::kF1 + 3, Control::kMask},
        {key::kF1 + 4, Control::kHeadlight},
        {key::kF1 + 5, Control::kHeadMoves},
        {key::kF1 + 6, Control::kStatusDisplay},
        {key::kF1 + 7, Control::kStowWeapon},
        {key::kF1 + 8, Control::kPreviousWeapon},
        {key::kF1 + 9, Control::kNextWeapon},
        {key::kBackspace, Control::kLastWeapon},
        {key::kTab, Control::kMap},
        {'[', Control::kLayerDown},
        {']', Control::kLayerUp},
        {key::kEscape, Control::kMenu},
    };
    constexpr Key kAltKeys[] = {
        {key::kF1 + 7, Control::kMountWeapons}, {key::kTab, Control::kMapLayers}, {'-', Control::kSmallerScreen},
        {'=', Control::kLargerScreen},          {key::kEscape, Control::kMenu},
    };
    if (!withAlt && pressed >= '0' && pressed <= '9')
        return Control(int(Control::kWeapon1) + int(pressed + 9 - '0') % 10);
    const auto keys = withAlt ? std::span<const Key>(kAltKeys) : std::span<const Key>(kKeys);
    const auto found = std::ranges::find(keys, pressed, &Key::key);
    return found == keys.end() ? Control::kCount : found->control;
}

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
// The speeds that a step of it, across and down, is in a frame (0x2ae4c).
constexpr int kAcrossSpeed = 1 << 7;
constexpr int kDownSpeed = 1 << 6;

int takeWhole(double &moved) {
    const int whole = int(moved);
    moved -= whole;
    return whole;
}

bool isWheel(const std::string &input) {
    return input.starts_with("wheel:");
}
bool isMotion(const std::string &input) {
    return input.starts_with("motion:");
}

} // namespace

MissionControls::MissionControls(const std::map<std::string, std::string> &bindings) {
    std::vector<input::Action> plain;
    std::vector<input::Action> chords;
    for (const ControlInfo &info : controlList()) {
        const auto setting = bindings.find(bindingKeyOf(info));
        if (setting == bindings.end())
            continue;
        const size_t i = size_t(info.control);
        _isOurs[i] = true;
        _bound[i] = input::bindings(setting->second);
        _inputs.insert(_inputs.end(), _bound[i].begin(), _bound[i].end());
        input::Action action{info.id, info.label, "mission", {}, isAnalogue(info.control)};
        for (const std::string &input : _bound[i]) {
            // The wheel gives commands notch by notch, and the mouse's way is counted here.
            if ((isAnalogue(info.control) && isMotion(input)) || (!isHeld(info.control) && isWheel(input)))
                continue;
            action.defaultBindings.push_back(input);
        }
        chords.push_back(action);
        std::erase_if(action.defaultBindings, [](const std::string &input) {
            return input.starts_with("key:") && input.find('+') != std::string::npos;
        });
        plain.push_back(std::move(action));
    }
    _keys.configure(plain, {});
    _keys.setContext("mission");
    _chords.configure(chords, {});
    _chords.setContext("mission");
}

void MissionControls::set(const GameSettings &settings) {
    std::copy_n(&settings.file[kKeysAt], _keyboard.size(), _keyboard.begin());
    std::copy_n(&settings.file[kMouseAt], _mouse.size(), _mouse.begin());
    std::copy_n(&settings.file[kJoystickAt], _joystickActions.size(), _joystickActions.begin());
    _hasJoystick = settings.joystick;
    const Sensitivity &sensitivity = kSensitivities[size_t(settings.mouseSensitivity)];
    _across = sensitivity.across / kOwnSteps;
    _down = sensitivity.down / kOwnSteps;
    if (settings.mouseSensitivity == 0)
        _mouse.fill(kNothing);
}

void MissionControls::handle(const Event &event) {
    // Speed mode's key is Shift: it mustn't keep the others from working.
    Event plain = event;
    plain.mods = 0;
    _keys.event(plain);
    _chords.event(event);
    switch (event.type) {
    case EventType::kKeyDown:
    case EventType::kKeyUp: {
        const bool isPressed = event.type == EventType::kKeyDown;
        _isAltDown = (event.mods & keymod::kAlt) != 0;
        if (isPressed && input::reservesNativeKey(_inputs, event.key))
            break;
        uint32_t windowsCode = 0;
        uint32_t scanCode = 0;
        // Keys alike but for their place, such as the arrows and the keypad's, are one to the game.
        if (x86::windowsKey(event.key, windowsCode, scanCode) && (scanCode & 0x7f) != 0)
            _isDown[scanCode & 0x7f] = isPressed;
        if (isPressed && !event.repeat)
            press(event);
        break;
    }
    case EventType::kMouseMove:
        moveMouse(event.moveX, event.moveY);
        break;
    case EventType::kMouseDown:
    case EventType::kMouseUp: {
        const bool isPressed = event.type == EventType::kMouseDown;
        if (event.button == MouseButton::kLeft)
            _isPressed[kLeft] = isPressed && !isTaken("mouse:left");
        else if (event.button == MouseButton::kRight)
            _isPressed[kRight] = isPressed && !isTaken("mouse:right");
        else if (event.button == MouseButton::kMiddle)
            _isPressed[kMiddle] = isPressed && !isTaken("mouse:middle");
        break;
    }
    case EventType::kMouseWheel:
        for (const ControlInfo &info : controlList())
            if (!isHeld(info.control) && !isAnalogue(info.control) &&
                std::ranges::count(_bound[size_t(info.control)], event.wheelY > 0 ? "wheel:up" : "wheel:down"))
                _commands.push_back(info.control);
        break;
    case EventType::kFocusLost:
    case EventType::kFocusGained: // after a pause, when nothing told what was let go of in it
        release();
        break;
    default:
        break;
    }
}

void MissionControls::press(const Event &event) {
    const Control command = commandOf(event.key, _isAltDown);
    if (command != Control::kCount && !isOurs(command))
        _commands.push_back(command);
}

void MissionControls::moveMouse(float x, float y) {
    _way.across += input::unreservedMouseMotion(_inputs, 'x', x) * _across;
    _way.down += input::unreservedMouseMotion(_inputs, 'y', y) * _down;
    for (Control control = Control::kTurn; control <= Control::kLook; control = Control(int(control) + 1)) {
        Way &way = _ways[size_t(control)];
        const std::vector<std::string> &bound = _bound[size_t(control)];
        if (input::reservesNativeBinding(bound, x < 0 ? "motion:x-" : "motion:x+", {}))
            way.across += x * _across;
        if (input::reservesNativeBinding(bound, y < 0 ? "motion:y-" : "motion:y+", {}))
            way.down += y * _down;
    }
}

void MissionControls::read(const GamepadState *pad, uint32_t clock) {
    _keys.controller(0, pad);
    _chords.controller(0, pad);
    if (pad && _hasJoystick) {
        GamepadState left = *pad;
        input::maskReservedController(left, _inputs, {});
        _joystick.read(left, clock);
    } else {
        _joystick.release();
    }
    for (const ControlInfo &info : controlList()) {
        if (isHeld(info.control) || isAnalogue(info.control) || !isOurs(info.control))
            continue;
        const bool isNow = isOursDone(info.control);
        if (isNow && !_wasDone[size_t(info.control)])
            _commands.push_back(info.control);
        _wasDone[size_t(info.control)] = isNow;
    }
}

void MissionControls::release() {
    _keys.clear();
    _chords.clear();
    _isAltDown = false;
    // What's still held of a controller has to be let go of first.
    _wasDone.fill(true);
    _ways.fill({});
    _isDown.fill(false);
    _isPressed.fill(false);
    _way = {};
    _joystick.release();
    _commands.clear();
}

std::vector<Control> MissionControls::takeCommands() {
    return std::exchange(_commands, {});
}

bool MissionControls::isOursDone(Control control) const {
    const char *id = infoOf(control).id;
    // With Alt a key is another command.
    const bool isPlain = isHeld(control) || !_isAltDown;
    return (isPlain && _keys.value(id) != 0) || _chords.value(id) != 0;
}

float MissionControls::placeOf(Control control) const {
    return std::clamp(_keys.value(infoOf(control).id), -1.0F, 1.0F);
}

bool MissionControls::isDone(Control control) const {
    if (isOurs(control))
        return isOursDone(control);
    if (const size_t scanCode = mapKeyOf(control))
        return _isDown[scanCode];
    const ControlInfo &info = infoOf(control);
    return (info.key >= 0 && _isDown[_keyboard[size_t(info.key)] & 0x7f]) ||
           (info.mouse >= 0 && _mouse[size_t(info.mouse)] < kInputs && _isPressed[_mouse[size_t(info.mouse)]]) ||
           (info.joystick >= 0 && _joystick.value(_joystickActions[size_t(info.joystick)]) != 0);
}

PlayerControls MissionControls::take(bool areArrowsTheirs) {
    std::array<bool, kArrows.size()> arrows{};
    for (size_t i = 0; i < arrows.size() && !areArrowsTheirs; ++i)
        arrows[i] = std::exchange(_isDown[mapKeyOf(kArrows[i])], false);
    PlayerControls controls;
    for (const Held &held : kHeld)
        controls.*held.does = isDone(held.control);
    const bool isStrafing = isDone(Control::kStrafeMode);
    const auto isTurning = [&](Control control, size_t strafeKey) {
        return isOurs(control) || !isStrafing ? isDone(control) : _isDown[_keyboard[strafeKey] & 0x7f];
    };
    (isStrafing ? controls.stepLeft : controls.turnLeft) |= isTurning(Control::kTurnLeft, kStrafeLeftKey);
    (isStrafing ? controls.stepRight : controls.turnRight) |= isTurning(Control::kTurnRight, kStrafeRightKey);
    for (size_t i = 0; i < arrows.size() && !areArrowsTheirs; ++i)
        _isDown[mapKeyOf(kArrows[i])] = arrows[i];

    addMouse(controls, isStrafing);
    addStick(controls, isStrafing);
    _keys.beginFrame();
    _chords.beginFrame();
    return controls;
}

// 0x2ae00: turning goes by where the mouse is, walking by how fast it goes.
void MissionControls::addMouse(PlayerControls &controls, bool isStrafing) {
    const int across = takeWhole(_way.across);
    const int down = takeWhole(_way.down);
    const auto speedOf = [across, down](uint8_t input) {
        return input == kAcrossSlowly ? across * kAcrossSpeed : input == kDownwardsSlowly ? down * kDownSpeed : 0;
    };
    const auto wayOf = [across, down](uint8_t input) {
        return input == kAcross ? across * 2 : input == kDownwards ? down : 0;
    };
    const auto mouseOf = [this](Control control) { return _mouse[size_t(infoOf(control).mouse)]; };
    if (!isOurs(Control::kTurn)) {
        controls.mouseTurn = isStrafing ? 0 : wayOf(mouseOf(Control::kTurn));
        controls.mouseStep = isStrafing ? speedOf(_mouse[kMouseStep]) : 0;
    }
    if (!isOurs(Control::kWalk))
        controls.mouseForward = -speedOf(mouseOf(Control::kWalk));

    // The launcher's: whichever way the mouse goes, it does as much as the game's own way does.
    const auto oursOf = [this](Control control) {
        Way &way = _ways[size_t(control)];
        return std::pair(takeWhole(way.across), takeWhole(way.down));
    };
    const auto [turnAcross, turnDown] = oursOf(Control::kTurn);
    if (isStrafing)
        controls.mouseStep += turnAcross * kAcrossSpeed + turnDown * kDownSpeed;
    else
        controls.mouseTurn += turnAcross * 2 + turnDown;
    const auto [stepAcross, stepDown] = oursOf(Control::kStep);
    controls.mouseStep += stepAcross * kAcrossSpeed + stepDown * kDownSpeed;
    const auto [walkAcross, walkDown] = oursOf(Control::kWalk);
    controls.mouseForward += walkAcross * kAcrossSpeed - walkDown * kDownSpeed;
    const auto [lookAcross, lookDown] = oursOf(Control::kLook);
    controls.mouseLook = (lookAcross - lookDown) * 2;
}

void MissionControls::addStick(PlayerControls &controls, bool isStrafing) const {
    const auto stickOf = [this](Control control) {
        return isOurs(control) ? Joystick::curve(placeOf(control))
                               : _joystick.value(_joystickActions[size_t(infoOf(control).joystick)]);
    };
    const Fixed turn = stickOf(Control::kTurn);
    controls.stickStep = stickOf(Control::kStep);
    if (!isStrafing)
        controls.stickTurn = turn;
    else if (controls.stickStep == 0)
        controls.stickStep = isOurs(Control::kTurn) ? turn : _joystick.value(_joystickActions[kStickStrafe]);
    controls.stickForward = -stickOf(Control::kWalk); // up is negative on a stick
    // In the game's own settings, the hat's up looks down.
    controls.stickLook = isOurs(Control::kLook) ? -stickOf(Control::kLook) : stickOf(Control::kLook);
}

Automap::Controls MissionControls::mapControls() const {
    Automap::Controls controls;
    controls.isLoose = isDone(Control::kMoveMap);
    controls.up = isDone(Control::kMapUp);
    controls.down = isDone(Control::kMapDown);
    controls.left = isDone(Control::kMapLeft);
    controls.right = isDone(Control::kMapRight);
    controls.zoomIn = isDone(Control::kZoomIn);
    controls.zoomOut = isDone(Control::kZoomOut);
    controls.run = isDone(Control::kSpeedMode);
    controls.slow = isDone(Control::kSlowMode);
    return controls;
}

} // namespace reluva::jedi
