// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tgb/program.h"

#include "engines/tgb/cipher.h"
#include "engines/tgb/interface/canvas.h"
#include "engines/tgb/scene/scene.h"
#include "engines/tgb/sound.h"

#include <utility>

namespace reluva::tgb {

namespace {

const char *const kResolution = "1024 768 32";

// A character as Windows' code page 1252 has it, which is what the game's
// fonts go by; 0 for one it hasn't got.
char windowsCharacter(const char *text) {
    const auto first = uint8_t(text[0]);
    if (first < 0x80)
        return char(first);
    // From Latin-1's upper half, which the code page has in the same places.
    const auto second = uint8_t(text[1]);
    if ((first == 0xc2 || first == 0xc3) && (second & 0xc0) == 0x80 && (first == 0xc3 || second >= 0xa0))
        return char(((first & 3) << 6) | (second & 0x3f));
    return 0;
}

} // namespace

Program::Program(ProgramOptions options) {
    _machine = std::make_unique<Machine>(ScriptFiles(std::move(options.game), std::move(options.written)),
                                         std::move(options.host));
    _interface = std::make_unique<Interface>(*_machine, options.key);
    _sounds = std::make_unique<SoundBoard>(*_interface, options.mixer);
    _interface->onSound = [this](const std::string &profile) { _sounds->play(profile); };
    _scenes = std::make_unique<Scenes>(*_interface);
    addCipher(*_machine, options.key);
    addScreenFunctions();
    addOtherFunctions();
}

Program::~Program() = default;

void Program::addScreenFunctions() {
    Machine &machine = *_machine;
    machine.addFunction("createCanvas", 1, 1, [this](Machine &, const Arguments &a) -> Answer {
        _title = a[0];
        _interface->createCanvas();
        return true;
    });
    // The game always shows itself at one size, whatever the window's.
    for (const char *const name : {"setScreenMode", "setRes"})
        machine.addFunction(name, 3, 4, [](Machine &, const Arguments &) -> Answer { return true; });
    machine.addFunction("getRes", 0, 0, [](Machine &, const Arguments &) -> Answer { return kResolution; });
    machine.addFunction("getDesktopResolution", 0, 0,
                        [](Machine &, const Arguments &) -> Answer { return kResolution; });
    machine.addFunction("getResolutionList", 1, 1, [](Machine &, const Arguments &) -> Answer { return kResolution; });
    machine.addFunction("isFullScreen", 0, 0, [](Machine &, const Arguments &) -> Answer { return true; });
    machine.addFunction("toggleFullScreen", 0, 0, [](Machine &, const Arguments &) -> Answer { return true; });
    for (const char *const name : {"videoSetGammaCorrection", "lockMouse"})
        machine.addFunction(name, 1, 1, [](Machine &, const Arguments &) -> Answer { return {}; });
    machine.addFunction("initDisplayDeviceInfo", 0, 0, [](Machine &, const Arguments &) -> Answer { return {}; });
    machine.addFunction("flushTextureCache", 0, 0, [this](Machine &, const Arguments &) -> Answer {
        _interface->resources().forgetPictures();
        return {};
    });
}

void Program::addOtherFunctions() {
    Machine &machine = *_machine;
    // Reluva has screenshots of its own, and no console that can be cleared.
    machine.addFunction("screenShot", 2, 2, [](Machine &, const Arguments &) -> Answer { return {}; });
    machine.addFunction("cls", 0, 0, [](Machine &, const Arguments &) -> Answer { return {}; });
    machine.addFunction("setLogMode", 1, 1, [](Machine &, const Arguments &) -> Answer { return {}; });
    machine.addFunction("getT2DVersion", 0, 0, [](Machine &, const Arguments &) -> Answer { return "v1.1.3"; });
    // As they are for a game that no trial's program has started.
    machine.addFunction("RegisteredVersion", 0, 0, [](Machine &, const Arguments &) -> Answer { return true; });
    machine.addFunction("getTrialTimeLeft", 0, 0, [](Machine &, const Arguments &) -> Answer { return ""; });
    machine.addFunction("gotoWebPage", 1, 1, [](Machine &m, const Arguments &a) -> Answer {
        m.log(Machine::Tone::kPlain, "Not opened: " + a[0]);
        return {};
    });
}

bool Program::start() {
    _machine->setVariable("$Game::argc", "1");
    _machine->setVariable("$Game::argv0", "GHOST Hunters.exe");
    return _machine->runFile("main.cs");
}

void Program::advance(uint32_t milliseconds) {
    _machine->advance(milliseconds);
    _scenes->advance(milliseconds);
    _sounds->advance(milliseconds);
    _interface->setTime(_machine->time());
}

void Program::draw(Surface &screen) {
    Painter painter(screen);
    if (Canvas *const canvas = _interface->canvas())
        canvas->draw(painter, {0, 0});
    else
        painter.fill(painter.clip(), {0, 0, 0, 255});
}

Cursor Program::pointer() {
    const Canvas *const canvas = _interface->canvas();
    const PointerObject *const pointer = canvas && canvas->isPointerShown() ? canvas->pointer() : nullptr;
    const std::shared_ptr<const image::Image> picture =
        pointer ? _interface->resources().picture(pointer->bitmap.path) : nullptr;
    if (!picture)
        return {};
    return {picture->w, picture->h, pointer->hotSpot.x + int(pointer->renderOffset[0] * float(picture->w)),
            pointer->hotSpot.y + int(pointer->renderOffset[1] * float(picture->w)), picture->rgba};
}

bool Program::takesText() {
    const Canvas *const canvas = _interface->canvas();
    return canvas && canvas->focus();
}

void Program::handle(const Event &event) {
    Canvas *const canvas = _interface->canvas();
    if (!canvas)
        return;
    const MouseInput mouse = {{event.mouseX, event.mouseY}, event.clicks, event.mods};
    switch (event.type) {
    case EventType::kMouseMove:
        canvas->onMouseMoved(mouse);
        break;
    case EventType::kMouseDown:
        if (event.button == MouseButton::kLeft)
            canvas->onMouseDown(mouse);
        break;
    case EventType::kMouseUp:
        if (event.button == MouseButton::kLeft)
            canvas->onMouseUp(mouse);
        break;
    case EventType::kMouseWheel:
        canvas->onMouseWheel(mouse, event.wheelY);
        break;
    case EventType::kKeyDown:
    case EventType::kKeyUp:
        onKey(event);
        break;
    case EventType::kTextInput:
        for (const char *at = event.text; *at; at++)
            // The bytes that go on from a character's first aren't one.
            if (const char character = (uint8_t(*at) & 0xc0) == 0x80 ? char(0) : windowsCharacter(at))
                canvas->onKey({0, event.mods, character});
        break;
    case EventType::kFocusLost:
    case EventType::kFocusGained:
        if (event.type == EventType::kFocusLost)
            canvas->onLeft();
        // By the program (0x4d1736).
        if (_machine->findFunction("windowFocusChanged"))
            _machine->call("windowFocusChanged", {event.type == EventType::kFocusGained ? "1" : "0"});
        break;
    default:
        break;
    }
}

void Program::onKey(const Event &event) {
    const bool isDown = event.type == EventType::kKeyDown;
    ActionMaps &actions = _interface->actions();
    if (!event.repeat && actions.onGlobalKey(event.key, event.mods, isDown))
        return;
    if (isDown && _interface->canvas()->onKey({event.key, event.mods, 0}))
        return;
    if (!event.repeat)
        actions.onKey(event.key, event.mods, isDown);
}

void Program::stop() {
    if (_hasStopped)
        return;
    _hasStopped = true;
    if (_machine->findFunction("onExit"))
        _machine->call("onExit", {});
}

} // namespace reluva::tgb
