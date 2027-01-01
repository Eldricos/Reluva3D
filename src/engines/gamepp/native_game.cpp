// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/native_game.h"

#include "engines/gamepp/world/known_land.h"

#include "engines/gamepp/formats/script_libraries.h"

#include <algorithm>

namespace reluva::gamepp {

namespace {

// The object that Focom.ini's Run line names by its numbers, 2 1 6.
constexpr const char *kFirstObject = "Force Commander/Game/GameLoader";

// Longer than this without a picture, time is let go rather than caught up with.
constexpr uint32_t kMostTime = 250;
constexpr uint32_t kStepsASecond = ScriptMachine::kFramesASecond * ScriptMachine::kStepsAFrame;

// The events' values, by the numbers scripts ask for them by.
enum : uint32_t {
    kKeyCode = 10,
    kKeyDown = 15,
    kKeyShift = 20,
    kKeyControl = 30,
    kKeyAlt = 40,
    kMousePoint = 20,
    kMouseLeft = 40,
    kMouseRight = 50,
};
// A button's: ButtonState's values, by their names in the program (0x851d50).
enum : uint32_t { kUp = 0, kPressed = 1, kHeld = 2, kReleased = 3 };

} // namespace

Error NativeGame::start(const std::filesystem::path &saveFolder) {
    if (Error err = _templates.open(_files.main()))
        return err;
    const ScriptTemplate *first = _templates.find(kFirstObject);
    if (!first)
        return Error::fail(std::string("The game has no ") + kFirstObject);
    _machine = std::make_unique<ScriptMachine>(_templates);
    _settings = std::make_unique<SettingsCommands>(*_machine, _files, saveFolder);
    _session = std::make_unique<SessionCommands>(*_machine);
    _scene = std::make_unique<Scene>(_files);
    _pictures = std::make_unique<PictureCommands>(*_machine, *_scene);
    _models = std::make_unique<ModelCommands>(*_machine, *_scene);
    _landscapes = std::make_unique<Landscapes>(_files);
    _landscape = std::make_unique<LandscapeCommands>(*_machine, *_scene, *_landscapes);
    _units = std::make_unique<UnitCommands>(*_machine, *_landscapes);
    _radar = std::make_unique<RadarCommands>(*_machine, *_scene, _units->units());
    _shadows = std::make_unique<ShadowCommands>(*_machine, *_scene, *_landscapes);
    _particles = std::make_unique<ParticleCommands>(*_machine, *_scene);
    _sounds = std::make_unique<SoundCommands>(*_machine, _files, *_settings);
    _machine->boot(*first);
    return Error::success();
}

void NativeGame::run(uint32_t milliseconds) {
    constexpr uint32_t kStep = 1000; // of what's owed
    _owed += std::min(milliseconds, kMostTime) * kStepsASecond;
    for (; _owed >= kStep && !ended(); _owed -= kStep)
        step();
    draw();
}

void NativeGame::step() {
    _session->update();
    _machine->step();
    _pictures->clearUnused();
    _particles->clearUnused();
    _units->clean();
}

void NativeGame::draw() {
    constexpr auto kSteps = uint32_t(ScriptMachine::kStepsAFrame);
    const auto inFrame = float(_machine->steps() % kSteps);
    _machine->draw((inFrame + float(_owed) / 1000) / float(kSteps));
    _models->drawShapes();
    _landscape->drawSky();
    _scene->clearDrawn();
    _shadows->draw();
    _particles->draw();
    _radar->draw(_shadows->ground());
    _scene->setShade(shadeOf(_units->units()));
}

void NativeGame::moveMouse(float x, float y) {
    const std::array<uint32_t, 2> to = {uint32_t(std::clamp(x, 0.0f, 1.0f) * (kPointsAcross - 1)),
                                        uint32_t(std::clamp(y, 0.0f, 1.0f) * (kPointsDown - 1))};
    if (to == _point)
        return;
    _point = to;
    sendMouse();
}

void NativeGame::pressMouse(Button button, bool down) {
    uint32_t &state = _buttons[size_t(button)];
    state = down ? kPressed : kReleased;
    sendMouse();
    state = down ? kHeld : kUp;
}

void NativeGame::sendMouse() {
    _machine->event(kEventMouse, {{kMousePoint, {kPoint, {_point[0], _point[1]}}},
                                  {kMouseLeft, {kInt, {_buttons[0]}}},
                                  {kMouseRight, {kInt, {_buttons[1]}}}});
}

void NativeGame::pressKey(uint32_t virtualKey, bool down, Modifiers with) {
    _machine->event(kEventKey, {{kKeyCode, {kInt, {virtualKey}}},
                                {kKeyDown, {kBool, {down}}},
                                {kKeyShift, {kBool, {with.shift}}},
                                {kKeyControl, {kBool, {with.control}}},
                                {kKeyAlt, {kBool, {with.alt}}}});
}

void NativeGame::type(uint8_t character) {
    _machine->event(kEventKeyAscii, {{kKeyCode, {kChar, {character}}}});
}

} // namespace reluva::gamepp
