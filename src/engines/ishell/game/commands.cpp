// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// What each command of an event does (docs/engines/ishell/games/crystalkey/systems/commands.md).

#include "common/fs.h"
#include "common/stream.h"
#include "engines/ishell/game/panorama.h"
#include "engines/ishell/game/runtime.h"

#include "audio/aiff.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace reluva::ishell {

namespace {

// More turns than any of a loop's scripts need: one that doesn't end is a fault, not a wait.
constexpr int kMostTurns = 100000;

// A value a script steps by is a number or, when flagged, a cookie's.
int stepValue(const Cookies &cookies, const Object &command, const char *value, const char *flag, int otherwise) {
    const Value &v = command.get(value);
    if (v.kind == Value::Kind::kNone)
        return otherwise;
    const std::string text = command.written(value);
    return cookieNumber(command.flag(flag) ? cookies.get(text) : text).value_or(0);
}

bool isElse(const Object &command) {
    return command.type == "cElseCookieCommand" || command.type == "cElseIfCookieCommand";
}

// Set, cleared or turned over by a command's mode.
bool switched(const Object &command, bool now) {
    const std::string mode = command.text("Mode", "Set");
    return mode == "Toggle" ? !now : mode != "Clear";
}

} // namespace

const std::map<std::string, Runtime::Handler, std::less<>> &Runtime::handlers() {
    static const std::map<std::string, Handler, std::less<>> kHandlers = {
        {"cASTableDoRowCommand", &Runtime::tableRow},
        {"cASTableDoTableCommand", &Runtime::tableFile},
        {"cASURLComputeCommand", &Runtime::urlCompute},
        {"cASURLVariableCommand", &Runtime::urlVariable},
        {"cAbortDiskChangeCommand", &Runtime::nothing},
        {"cBackCommand", &Runtime::back},
        {"cBrowseCommand", &Runtime::browse},
        {"cDiskChangeCommand", &Runtime::diskChange},
        {"cDiskCookieCommand", &Runtime::nothing}, // every disc is the game's folder
        {"cDoCookieCommand", &Runtime::doCookie},
        {"cDoVRTransitionCommand", &Runtime::swingVr},
        {"cEnableCommand", &Runtime::enableCommand},
        {"cFieldCookieCommand", &Runtime::fieldCookie},
        {"cFieldTextCommand", &Runtime::fieldText},
        {"cFocusCommand", &Runtime::focus},
        {"cGetAtListCommand", &Runtime::listItem},
        {"cGetVRCommand", &Runtime::getVr},
        {"cJoelsCommentCommand", &Runtime::nothing},
        {"cJoelsComment", &Runtime::nothing},
        {"cKR_CollectionCommand", &Runtime::collection},
        {"cKR_ScriptCommand", &Runtime::script},
        {"cKR_SwitchPlus", &Runtime::switchPlus},
        {"cMediaKeyCommand", &Runtime::nothing}, // the codec's licence
        {"cMouseCommand", &Runtime::mouseCommand},
        {"cMouseCookieCommand", &Runtime::mouseCookie},
        {"cPauseCommand", &Runtime::pause},
        {"cPositionCookieCommand", &Runtime::positionCookie},
        {"cPropertyCookieCommand", &Runtime::propertyCookie},
        {"cQuickTimeEffectCommand", &Runtime::effect},
        {"cQuitCommand", &Runtime::quit},
        {"cRefreshCommand", &Runtime::refreshCommand},
        {"cRepeatCommand", &Runtime::repeat},
        {"cRunAmbientCommand", &Runtime::ambientRun},
        {"cRunCommand", &Runtime::runClockCommand},
        {"cSetAmbientVolumeCommand", &Runtime::ambientVolume},
        {"cSetBoxCommand", &Runtime::setBox},
        {"cSetElementCursorCommand", &Runtime::setElementCursor},
        {"cSetFlipbookCommand", &Runtime::setFlipbook},
        {"cSetRateCommand", &Runtime::setRate},
        {"cSetRuntimeCursorsCommand", &Runtime::setCursors},
        {"cSetSiteURLCommand", &Runtime::nothing},
        {"cSetTimeCommand", &Runtime::setTime},
        {"cSetVRCommand", &Runtime::setVr},
        {"cShowCommand", &Runtime::showCommand},
        {"cSwitchAmbientCommand", &Runtime::ambientSwitch},
        {"cSwitchURLCommand", &Runtime::switchUrl},
        {"cTimeCookieCommand", &Runtime::timeCookie},
        {"cTokenCommand", &Runtime::token},
    };
    return kHandlers;
}

void Runtime::runCommands(Element &element, const std::vector<Value> &commands, const Args &args) {
    bool untaken = false; // an if before this didn't hold, so its else may run
    for (size_t n = 0; n < commands.size() && !_ended && !_host.leaving(); n++) {
        // Its element gone, as when it loads another document in place of its own, the rest isn't run.
        if (!element.alive)
            return;
        if (!commands[n].object || commands[n].object->flag("Commented"))
            continue;
        const Object &command = *commands[n].object;
        if (_trace)
            _trace(element, command);
        const bool otherwise = isElse(command);
        if (otherwise) {
            if (!untaken)
                continue;
            untaken = false;
        }
        if (command.type == "cIfCookieCommand" || command.type == "cElseIfCookieCommand") {
            if (testCookie(command))
                runCommands(element, command.get("Commands").list, args);
            else if (n + 1 < commands.size() && commands[n + 1].object && isElse(*commands[n + 1].object))
                untaken = true;
        } else if (otherwise) {
            runCommands(element, command.get("Commands").list, args);
        } else {
            runCommand(element, command, args);
        }
    }
}

void Runtime::runCommand(Element &element, const Object &command, const Args &args) {
    const auto it = handlers().find(command.type);
    if (it == handlers().end())
        report("no command " + command.type);
    else
        (this->*it->second)(element, command, args);
}

void Runtime::nothing(Element & /*element*/, const Object & /*command*/, const Args & /*args*/) {
}

// Cookies.

std::string Runtime::valueText(const Object &command) {
    const std::string value = command.written("Value");
    return command.flag("ValueFlag") ? _cookies.get(value) : value;
}

bool Runtime::testCookie(const Object &command) {
    if (command.get("CookieName").kind == Value::Kind::kNone)
        return true;
    const std::string left = _cookies.get(command.text("CookieName"));
    const std::string right = valueText(command);
    const auto a = cookieNumber(left);
    const auto b = cookieNumber(right);
    const int order = a && b ? (*a > *b) - (*a < *b) : left.compare(right);
    const std::string mode = command.text("Mode", "ExecuteEqual");
    if (mode == "ExecuteDifferent")
        return order != 0;
    if (mode == "ExecuteLess")
        return order < 0;
    if (mode == "ExecuteLessOrEqual")
        return order <= 0;
    if (mode == "ExecuteMore")
        return order > 0;
    if (mode == "ExecuteMoreOrEqual")
        return order >= 0;
    return order == 0;
}

void Runtime::doCookie(Element & /*element*/, const Object &command, const Args & /*args*/) {
    const std::string name = command.text("CookieName");
    const std::string mode = command.text("Mode", "ExecuteAssign");
    const std::string value = valueText(command);
    if (mode == "ExecuteAssign") {
        _cookies.set(name, value);
        return;
    }
    const std::string old = _cookies.get(name);
    const auto a = cookieNumber(old);
    const auto b = cookieNumber(value);
    if (!a || !b) {
        // Text can only be added to.
        _cookies.set(name, mode == "ExecuteAdd" ? old + value : std::string());
        return;
    }
    int result = *a + *b;
    if (mode == "ExecuteSubtract")
        result = *a - *b;
    else if (mode == "ExecuteMultiply")
        result = *a * *b;
    else if (mode == "ExecuteDivide" || mode == "ExecuteModulo") {
        if (*b == 0) {
            _cookies.set(name, "");
            return;
        }
        result = mode == "ExecuteDivide" ? *a / *b : *a % *b;
    }
    _cookies.set(name, std::to_string(result));
}

void Runtime::repeat(Element &element, const Object &command, const Args &args) {
    const std::vector<Value> &commands = command.get("Commands").list;
    int turns = 0;
    if (command.text("repeatMode", "repeatWhile") == "repeatWhile") {
        for (; testCookie(command) && element.alive && !_ended && !_host.leaving(); turns++) {
            if (turns == kMostTurns) {
                report("a loop without end on " + command.text("CookieName"));
                return;
            }
            runCommands(element, commands, args);
        }
        return;
    }
    // Counting in a cookie its own commands may change too, as a way out of it.
    const bool counting = command.flag("StartValueFlag");
    const std::string counter = command.written("StartValue");
    const int end = stepValue(_cookies, command, "EndValue", "EndValueFlag", 0);
    const int step = stepValue(_cookies, command, "StepValue", "StepValueFlag", 1);
    int n = counting ? command.number("initValue") : cookieNumber(counter).value_or(0);
    for (; n <= end && element.alive && !_ended && !_host.leaving(); turns++) {
        if (turns == kMostTurns) {
            report("a loop without end on " + counter);
            return;
        }
        if (counting)
            _cookies.set(counter, std::to_string(n));
        runCommands(element, commands, args);
        if (counting)
            n = cookieNumber(_cookies.get(counter)).value_or(0);
        n += step;
    }
}

void Runtime::fieldText(Element &element, const Object &command, const Args & /*args*/) {
    if (const ElementPtr field = target(element, command)) {
        field->text = command.written("Value");
        invalidate();
    }
}

void Runtime::fieldCookie(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr field = target(element, command);
    if (!field || field->kind != ElementKind::kField)
        return;
    const std::string name = command.text("CookieName");
    const std::string mode = command.text("Mode", "Store");
    const std::string text = field->text;
    if (mode != "Store") {
        field->text = _cookies.get(name);
        invalidate();
    }
    if (mode != "Retrieve")
        _cookies.set(name, text);
}

void Runtime::timeCookie(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr clock = target(element, command);
    if (!clock)
        return;
    const double scale = clock->object->number("TimeScale", 1000);
    const std::string name = command.text("CookieName");
    if (command.text("Mode", "Store") == "Retrieve") {
        if (const auto time = cookieNumber(_cookies.get(name)))
            goTo(*clock, *time * 1000 / std::max(scale, 1.0));
        return;
    }
    _cookies.set(name, std::to_string(int(clock->clock.at(now()) * scale / 1000)));
}

void Runtime::mouseCookie(Element & /*element*/, const Object &command, const Args &args) {
    _cookies.set(command.text("CookieName"),
                 std::to_string(command.text("Coordinate", "GetX") == "GetY" ? args.y : args.x));
}

void Runtime::positionCookie(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr moved = target(element, command);
    if (!moved)
        return;
    int &place = command.text("Coordinate", "GetX") == "GetY" ? moved->y : moved->x;
    const std::string name = command.text("CookieName");
    if (command.text("Mode", "Store") == "Store") {
        _cookies.set(name, std::to_string(place));
    } else if (const auto value = cookieNumber(_cookies.get(name))) {
        place = *value;
        // Put somewhere by a script, it isn't lined up any more.
        moved->adjustX.clear();
        moved->adjustY.clear();
        invalidate();
    }
}

void Runtime::propertyCookie(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr held = target(element, command);
    if (!held)
        return;
    const std::string field = command.text("TargetField");
    std::string value;
    if (field == "Shown")
        value = held->shown ? "true" : "false";
    else if (field == "Enabled")
        value = held->enabled ? "true" : "false";
    else if (field == "Text")
        value = held->text;
    else if (field == "X" || field == "Y")
        value = std::to_string(field == "X" ? held->x : held->y);
    else {
        report("no property " + field);
        return;
    }
    _cookies.set(command.text("CookieName"), value);
}

// Elements.

void Runtime::token(Element &element, const Object &command, const Args & /*args*/) {
    const std::string name = command.text("TokenName");
    const std::string mode = command.text("Mode", "ExecuteBroadcast");
    if (mode == "ExecuteBroadcast") {
        broadcastToken(_root, name);
        return;
    }
    const ElementPtr to = target(element, command);
    if (!to) {
        report("no element for " + name);
        return;
    }
    if (mode == "ExecuteTargetDownwards") {
        broadcastToken(to, name);
    } else if (mode == "ExecuteTargetUpwards") {
        for (Element *e = to.get(); e; e = e->parent)
            executeToken(*e, name);
    } else {
        executeToken(*to, name);
    }
}

void Runtime::showCommand(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr to = target(element, command);
    if (!to)
        return;
    const bool shown = switched(command, to->shown);
    if (shown != to->shown) {
        to->shown = shown;
        invalidate();
    }
}

void Runtime::enableCommand(Element &element, const Object &command, const Args & /*args*/) {
    if (const ElementPtr to = target(element, command))
        to->enabled = switched(command, to->enabled);
}

void Runtime::runClockCommand(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr to = target(element, command);
    if (!to || to->clock.duration < 0)
        return;
    if (command.flag("Rewind"))
        goTo(*to, to->clock.rate >= 0 ? 0 : to->clock.duration);
    runClock(*to, switched(command, to->clock.running));
}

void Runtime::setTime(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr to = target(element, command);
    if (!to || to->clock.duration < 0)
        return;
    const double time = command.real("Time") * 1000 / std::max(command.number("TimeScale", 1000), 1);
    const std::string mode = command.text("Mode", "GotoBeginning");
    if (mode == "GoBy")
        goTo(*to, to->clock.at(now()) + time);
    else if (mode == "GoTo")
        goTo(*to, time);
    else
        goTo(*to, mode == "GotoEnd" ? to->clock.duration : 0);
}

void Runtime::setRate(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr to = target(element, command);
    const double rate = command.number("Rate", 100);
    if (!to || to->clock.duration < 0 || to->clock.rate == rate)
        return;
    const bool running = to->clock.running;
    runClock(*to, false);
    to->clock.rate = rate;
    runClock(*to, running);
}

void Runtime::setElementCursor(Element &element, const Object &command, const Args & /*args*/) {
    if (const ElementPtr to = target(element, command))
        to->cursor = command.text("Cursor");
    updateCursor();
}

void Runtime::setCursors(Element & /*element*/, const Object &command, const Args & /*args*/) {
    _inCursor = command.text("InCursor", _inCursor);
    _outCursor = command.text("OutCursor", _outCursor);
    _busyCursor = command.text("BusyCursor", _busyCursor);
    updateCursor();
}

void Runtime::setBox(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr to = target(element, command);
    if (!to || to->kind != ElementKind::kBox)
        return;
    to->boxKind = command.text("Kind");
    to->brightness = 1;
    if (to->boxKind == "DrawFilter")
        to->brightness = filterBrightness(command.get("Description"));
    invalidate();
}

void Runtime::setFlipbook(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr to = target(element, command);
    if (!to || to->kind != ElementKind::kImage)
        return;
    const int last = std::max(to->object->number("ColumnCount", 1) * to->object->number("RowCount", 1), 1);
    const std::string mode = command.text("Mode", "GoToFirstCell");
    const int number = command.number("CellNumber", 1);
    int cell = 1;
    if (mode == "GoToLastCell")
        cell = last;
    else if (mode == "GoToCell")
        cell = number;
    else if (mode == "GoByCell")
        cell = to->cell + number;
    if (to->object->flag("Wrap"))
        to->cell = ((cell - 1) % last + last) % last + 1;
    else
        to->cell = std::clamp(cell, 1, last);
    invalidate();
}

void Runtime::focus(Element &element, const Object &command, const Args & /*args*/) {
    if (const ElementPtr to = target(element, command))
        _keyElement = to;
}

// Documents and files.

void Runtime::browse(Element &element, const Object &command, const Args & /*args*/) {
    const std::string url = command.text("URL");
    if (!command.flag("All"))
        for (Element *e = &element; e; e = e->parent)
            if (e->kind == ElementKind::kDocument) {
                setDocumentUrl(*e, url, command.text("URLOption", "GetRootURL"));
                return;
            }
    if (!_url.empty())
        _historic.push_back(_url);
    load(url);
}

void Runtime::back(Element &element, const Object &command, const Args & /*args*/) {
    if (!command.flag("All"))
        for (Element *e = &element; e; e = e->parent)
            if (e->kind == ElementKind::kDocument) {
                backDocument(*e);
                return;
            }
    backRoot();
}

void Runtime::switchUrl(Element &element, const Object &command, const Args & /*args*/) {
    if (const ElementPtr to = target(element, command))
        setUrl(*to, command.text("URL"), command.text("URLOption", "GetRootURL"));
}

void Runtime::switchPlus(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr to = target(element, command);
    const bool browsing = command.text("CommandType", "DoSwitch") != "DoSwitch";
    if (!to || browsing != (to->kind == ElementKind::kDocument))
        return;
    std::string url =
        command.flag("CookieFlag") ? _cookies.get(command.text("CookieName")) : command.text("URLParameter");
    if (const size_t star = url.find('*'); star != std::string::npos)
        url.replace(star, 1, to->url.substr(to->url.rfind('/') + 1));
    std::string option = to->urlOption;
    const std::string build = command.text("SwitchURLOption", "BuildRootURL");
    if (build == "BuildEmptyURL")
        url.clear();
    else if (build == "BuildRootURL" || build == "BuildSiteURL" || build == "BuildDiskURL")
        option = "Get" + build.substr(5);
    else
        report("no way " + build);
    // Told to the element and all in it, before and after.
    const auto tell = [&](bool before) {
        broadcast(to, [&](Element &e) {
            execute(e,
                    [&](const Object &event) {
                        return event.type == "cKR_SwitchPlus_Event" && event.flag("Flag", true) == before;
                    },
                    {});
        });
    };
    tell(true);
    if (command.text("CommandType") == "DoBack")
        backDocument(*to);
    else
        setUrl(*to, url, option);
    tell(false);
}

void Runtime::urlVariable(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr to = target(element, command);
    if (!to)
        return;
    const std::string name = command.text("CookieName");
    const std::string url = to->url;
    const int mode = command.number("Mode", 1);
    if (mode != 3)
        setUrl(*to, _cookies.get(name), to->urlOption);
    if (mode != 1)
        _cookies.set(name, url);
}

void Runtime::urlCompute(Element & /*element*/, const Object &command, const Args & /*args*/) {
    std::string url = _cookies.get(command.text("FromCookieName"));
    const size_t name = url.rfind('/') + 1;
    const size_t dot = std::min(url.find('.', name), url.size());
    switch (command.number("Mode", 1)) {
    case 1:
        url = url.substr(0, name);
        break;
    case 2:
        url = url.substr(name);
        break;
    case 3:
        url = url.substr(name, dot - name);
        break;
    default:
        url = url.substr(dot);
        break;
    }
    _cookies.set(command.text("ToCookieName"), url);
}

void Runtime::diskChange(Element &element, const Object &command, const Args & /*args*/) {
    // Every disc's files are in the game's folder, so the one asked for is always in.
    if (const ElementPtr to = target(element, command))
        execute(*to, "cDiskReadyEvent");
}

// The runtime.

void Runtime::mouseCommand(Element & /*element*/, const Object &command, const Args & /*args*/) {
    _mouseEnabled = command.flag("Enabled", true);
    _cursorShown = command.flag("Shown", true);
}

void Runtime::effect(Element & /*element*/, const Object &command, const Args & /*args*/) {
    _effect = command.real("Duration", 30) * 1000 / std::max(command.number("TimeScale", 60), 1);
}

void Runtime::refreshCommand(Element & /*element*/, const Object & /*command*/, const Args & /*args*/) {
    refresh();
}

void Runtime::pause(Element & /*element*/, const Object &command, const Args & /*args*/) {
    constexpr int kTicksASecond = 60;
    const double until = _host.now() + command.number("theValue") * 1000.0 / kTicksASecond;
    while (_host.now() < until && !_host.leaving())
        _host.wait(1);
}

void Runtime::quit(Element & /*element*/, const Object & /*command*/, const Args & /*args*/) {
    _ended = true;
}

// The background sound.

void Runtime::ambientSwitch(Element & /*element*/, const Object &command, const Args & /*args*/) {
    const std::string url = command.text("URL");
    _cookies.set("AmbientUrl", url);
    if (_mixer)
        _mixer->stop(_ambientHandle);
    _ambient.reset();
    _ambientHandle = audio::kNoSound;
    _ambientRunning = false;
    _ambientAt = 0;
    _ambientLoops = command.flag("Looping", true);
    const auto file = findFile(url, command.text("URLOption", "GetRootURL"));
    std::vector<uint8_t> data;
    auto sound = std::make_shared<audio::Sound>();
    if (!file || !readFile(*file, data)) {
        report("no sound " + url);
        return;
    }
    if (Error err = audio::decodeAiff(data, *sound)) {
        report(url + ": " + err.message);
        return;
    }
    _ambient = std::move(sound);
}

void Runtime::ambientRun(Element & /*element*/, const Object &command, const Args & /*args*/) {
    if (command.flag("Rewind"))
        _ambientAt = 0;
    const bool on = switched(command, _ambientRunning);
    _cookies.set("AmbientRunning", on ? "1" : "0");
    if (on == _ambientRunning)
        return;
    _ambientRunning = on && _ambient;
    if (!_mixer)
        return;
    if (_ambientRunning) {
        _ambientHandle = _mixer->play(_ambient, audio::SoundType::kMusic, _ambientVolume, 0, _ambientLoops);
        if (_ambientAt > 0)
            _mixer->seek(_ambientHandle, _ambientAt);
    } else {
        _ambientAt = _mixer->position(_ambientHandle);
        _mixer->stop(_ambientHandle);
        _ambientHandle = audio::kNoSound;
    }
}

void Runtime::ambientVolume(Element & /*element*/, const Object &command, const Args & /*args*/) {
    // The volumes its steps 1 to 8 are, of 256 (oAmbientVolumeValues in RunAmbient.dll).
    static constexpr int kVolumes[] = {0, 37, 74, 110, 147, 183, 220, 256};
    int step = command.number("Value", 1);
    if (const std::string mode = command.text("Mode", "ExecuteSet"); mode != "ExecuteSet") {
        step = 8;
        while (step > 1 && _ambientVolume < kVolumes[step - 1])
            step--;
        step += mode == "ExecuteHigher" ? 1 : -1;
    }
    _ambientVolume = kVolumes[std::clamp(step, 1, 8) - 1];
    if (_mixer && _ambientRunning)
        _mixer->setVolume(_ambientHandle, _ambientVolume);
}

// Panoramas.

void Runtime::getVr(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr to = target(element, command);
    if (!to || !to->panorama)
        return;
    _cookies.set(command.text("CookieName"),
                 to->panorama->get(command.number("DataTarget"), command.number("DataType")));
}

void Runtime::setVr(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr to = target(element, command);
    if (!to || !to->panorama)
        return;
    if (command.number("Kind", 2) == 2) {
        const int node = command.flag("Default") ? Panorama::kDefaultNode : command.number("Value");
        // The node it leaves, then the one it comes to, hear of it.
        const auto tell = [&](int action) {
            execute(*to,
                    [&](const Object &event) {
                        return event.type == "cVRToChangeEvent" && event.number("Action", 1) == action;
                    },
                    {});
        };
        if (!to->panorama->hasNode(node)) {
            report("no node " + std::to_string(node));
            return;
        }
        tell(2);
        to->panorama->goToNode(node);
        tell(1);
    } else {
        const std::string value = command.text("Value");
        const double angle =
            command.flag("VariableValue") ? std::atof(_cookies.get(value).c_str()) : command.real("Value");
        to->panorama->setAngle(command.number("Parameter"), angle,
                               command.text("FieldAction", "ExecuteSet") != "ExecuteSet");
    }
    invalidate();
}

void Runtime::swingVr(Element &element, const Object &command, const Args & /*args*/) {
    const ElementPtr to = target(element, command);
    if (!to || !to->panorama)
        return;
    to->panorama->swing(command.number("transitionSpeed", 5), now());
    invalidate();
}

} // namespace reluva::ishell
