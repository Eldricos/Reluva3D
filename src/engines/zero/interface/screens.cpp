// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/interface/screens.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace reluva::zero {

namespace {

constexpr size_t kDeepest = 32;
constexpr int kNowhere = -999;
constexpr float kFirstRepeat = 0.65f;
constexpr float kNextRepeat = 0.15f;
constexpr const char *kErrorBox = "Popup_Error";
// Errors from here up wait under one another; a lower one is lost.
constexpr int kKeptErrors = 6;

// The names behind the numbers of what a player does (0x6f98b0).
constexpr const char *kInputNames[] = {
    "Accept",  "Back",       "Misc",      "Misc2",     "Select",    "Start",        "Action1",     "Action2",
    "Action3", "Action4",    "LTrigger",  "RTrigger",  "LTrigger2", "RTrigger2",    "LTrigger3",   "RTrigger3",
    "LAJoyUp", "LAJoyRight", "LAJoyDown", "LAJoyLeft", "RAJoyUp",   "RAJoyRight",   "RAJoyDown",   "RAJoyLeft",
    "DPadUp",  "DPadRight",  "DPadDown",  "DPadLeft",  "GeneralUp", "GeneralRight", "GeneralDown", "GeneralLeft",
};

bool isDirection(MenuInput input) {
    return input >= MenuInput::kUp;
}

} // namespace

InterfaceObject *InterfaceScreens::begin(std::unique_ptr<InterfaceObject> object, const std::string &fullName) {
    if (_current || fullName.empty())
        return nullptr;
    std::vector<std::string> parts(1);
    for (const char c : fullName) {
        if (c == '.')
            parts.emplace_back();
        else
            parts.back() += c;
    }
    InterfaceObject *made = object.get();
    made->name = parts.back();
    _anchor = dynamic_cast<InterfaceAnchor *>(made);
    if (parts.size() == 1) {
        const auto [it, added] = _tops.try_emplace(fullName);
        // The scripts may still hold what an earlier one had.
        if (!added)
            object->children = std::move(it->second->children);
        for (const std::unique_ptr<InterfaceObject> &child : object->children)
            child->parent = made;
        it->second = std::move(object);
    } else {
        auto &top = _tops[parts[0]];
        if (!top)
            top = std::make_unique<InterfaceAnchor>();
        InterfaceObject *parent = top.get();
        for (size_t i = 1; parent && i + 1 < parts.size(); ++i)
            parent = parent->find(parts[i]);
        if (!parent)
            return nullptr;
        if (parent == top.get() && !_anchor) {
            // Only a container has a place on the screen of its own.
            auto wrapper = std::make_unique<InterfaceAnchor>();
            _anchor = wrapper.get();
            wrapper->add(std::move(object));
            object = std::move(wrapper);
            _list.push_back(object.get());
        } else if (parent != top.get()) {
            _anchor = nullptr;
        }
        parent->add(std::move(object));
    }
    _list.push_back(made);
    _all.insert(made);
    _current = made;
    return made;
}

InterfaceObject *InterfaceScreens::find(const std::string &screen) const {
    const auto it = _tops.find(screen);
    return it == _tops.end() ? nullptr : it->second.get();
}

void InterfaceScreens::forgetMouse() {
    _mouse = {kNowhere, kNowhere};
}

void InterfaceScreens::change(const std::string &name, bool forward) {
    closePopup();
    if (_screen.empty()) {
        makeCurrent(name, forward);
    } else {
        Task task{Task::Kind::kChange};
        task.name = name;
        task.forward = forward;
        _tasks.push_back(task);
    }
    _stack.back() = name;
    forgetMouse();
}

void InterfaceScreens::set(const std::string &name) {
    change(name, true);
}

void InterfaceScreens::push(const std::string &name) {
    if (_stack.size() > kDeepest)
        return;
    _stack.push_back(name);
    change(name, true);
}

void InterfaceScreens::pop(const std::string &name) {
    if (_stack.size() < 2)
        return;
    size_t depth = _stack.size() - 1;
    if (!name.empty()) {
        while (depth > 0 && _stack[depth - 1] != name)
            --depth;
        if (depth == 0)
            return;
    }
    _stack.resize(depth);
    change(std::string(_stack.back()), false);
}

void InterfaceScreens::makeCurrent(const std::string &name, bool forward) {
    _screen = find(name) ? name : std::string();
    Task task{Task::Kind::kEnter};
    task.forward = forward;
    if (!_screen.empty())
        _tasks.push_back(task);
}

void InterfaceScreens::openPopup(const std::string &name) {
    if (_popup.empty() && find(name))
        _popup = name;
    forgetMouse();
}

void InterfaceScreens::closePopup() {
    _popup.clear();
    forgetMouse();
}

void InterfaceScreens::openError(int level, const std::u16string &text) {
    if (level <= 0)
        return;
    if (level < _errorLevel) {
        if (level >= kKeptErrors)
            _errors[level] = text;
        return;
    }
    InterfaceObject *box = find(kErrorBox);
    auto *title = box ? dynamic_cast<InterfaceText *>(box->find("title")) : nullptr;
    // What's right on a popup is in a container of its own.
    if (box && !title)
        for (const std::unique_ptr<InterfaceObject> &child : box->children)
            if (InterfaceObject *found = child->find("title"))
                title = dynamic_cast<InterfaceText *>(found);
    if (!title)
        return;
    title->text = text;
    _error = kErrorBox;
    _errorLevel = level;
    _errors[level] = text;
    forgetMouse();
    call("fnActivate", {float(level)}, true);
}

void InterfaceScreens::closeError() {
    if (_error.empty())
        return;
    _error.clear();
    _errors.erase(std::exchange(_errorLevel, 0));
    forgetMouse();
    if (_errors.empty())
        return;
    const auto [level, text] = *_errors.rbegin();
    openError(level, text);
}

void InterfaceScreens::call(const std::string &function, const ScriptResults &args, bool popupAlone) {
    // Copies: what's called may change them.
    const std::string screen = _screen;
    const std::string popup = _popup;
    if (!_error.empty()) {
        const bool entering = function == "Enter";
        _host.callIn(std::string(_error), function, args);
        if (!entering)
            return;
    }
    if (!popup.empty()) {
        _host.callIn(popup, function, args);
        if (popupAlone)
            return;
    }
    if (!screen.empty())
        _host.callIn(screen, function, args);
}

void InterfaceScreens::sendInput(MenuInput input) {
    Task task{Task::Kind::kInput};
    task.input = input;
    _tasks.push_back(task);
}

void InterfaceScreens::press(MenuInput input) {
    if (_ignored > 0)
        return;
    sendInput(input);
    if (!isDirection(input))
        return;
    // A direction goes out as itself and as the pad's.
    sendInput(MenuInput(uint8_t(input) - uint8_t(MenuInput::kUp) + uint8_t(MenuInput::kPadUp)));
    _held[input] = kFirstRepeat;
}

void InterfaceScreens::release(MenuInput input) {
    _held.erase(input);
}

void InterfaceScreens::type(char character) {
    Task task{Task::Kind::kType};
    task.number = uint8_t(character);
    if (_ignored <= 0)
        _tasks.push_back(task);
}

void InterfaceScreens::moveMouse(int x, int y) {
    _pointer = {x, y};
}

void InterfaceScreens::update(float seconds) {
    if (_ignored > 0) {
        --_ignored;
    } else {
        if (_mouse != _pointer) {
            _mouse = _pointer;
            // Before what was done with it there, but on the screen that's to be.
            const auto at = std::find_if(_tasks.begin(), _tasks.end(), [](const Task &t) {
                return t.kind == Task::Kind::kInput || t.kind == Task::Kind::kType;
            });
            _tasks.insert(at, Task{Task::Kind::kMouse});
        }
        for (auto &[input, left] : _held) {
            left -= seconds;
            if (left >= 0)
                continue;
            left = kNextRepeat;
            sendInput(input);
            sendInput(MenuInput(uint8_t(input) - uint8_t(MenuInput::kUp) + uint8_t(MenuInput::kPadUp)));
        }
    }
    Task own{Task::Kind::kUpdate};
    own.seconds = seconds;
    _tasks.push_back(own);
    while (!_tasks.empty()) {
        const Task task = std::move(_tasks.front());
        _tasks.pop_front();
        run(task);
    }
    for (InterfaceObject *object : _list) {
        if (object->kind == InterfaceKind::kFlashyText)
            static_cast<InterfaceFlashyText *>(object)->update(seconds);
        else if (object->kind == InterfaceKind::kModel)
            static_cast<InterfaceModel *>(object)->turn += static_cast<InterfaceModel *>(object)->speed;
    }
}

void InterfaceScreens::run(const Task &task) {
    const ScriptResults forward = task.forward ? ScriptResults{1} : ScriptResults{};
    switch (task.kind) {
    case Task::Kind::kInput:
        call(std::string("Input_") + kInputNames[size_t(task.input)], _tellsPlayer ? ScriptResults{0} : ScriptResults{},
             true);
        break;
    case Task::Kind::kType:
        call("Input_KeyDown", {task.number}, true);
        break;
    case Task::Kind::kMouse: {
        const std::string &top = !_error.empty() ? _error : !_popup.empty() ? _popup : _screen;
        if (!top.empty())
            _host.callIn(std::string(top), "HandleMouse", {_mouse[0], _mouse[1]});
        break;
    }
    case Task::Kind::kEnter:
        call("Enter", forward, false);
        _state = State::kRunning;
        break;
    case Task::Kind::kChange: {
        _state = State::kChanging;
        Task next = task;
        next.kind = Task::Kind::kExit;
        _tasks.push_back(next);
        next.kind = Task::Kind::kSwitch;
        _tasks.push_back(next);
        break;
    }
    case Task::Kind::kExit:
        call("Exit", forward, false);
        _state = State::kLeaving;
        break;
    case Task::Kind::kSwitch:
        makeCurrent(task.name, task.forward);
        break;
    case Task::Kind::kUpdate:
        if (_state == State::kRunning)
            call("Update", {task.seconds}, false);
        break;
    }
}

std::vector<const InterfaceObject *> InterfaceScreens::shown() const {
    std::vector<const InterfaceObject *> out;
    for (const std::string *name : {&_screen, &_popup, &_error})
        if (const InterfaceObject *top = name->empty() ? nullptr : find(*name))
            out.push_back(top);
    return out;
}

} // namespace reluva::zero
