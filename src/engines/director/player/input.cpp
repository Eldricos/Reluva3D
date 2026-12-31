// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/player/input.h"

#include <algorithm>

namespace reluva::director {

void Input::configure(const std::map<std::string, std::string> &settings) {
    _pointer.configure(kCommands, settings);
    _bindsKeys = std::any_of(settings.begin(), settings.end(), [](const auto &setting) {
        return setting.first.starts_with("binding.interface.") && setting.second.find("key:") != std::string::npos;
    });
}

bool Input::poll(Event &event) {
    const bool isEvent = _pointer.poll(_sys, event, _width, _height);
    if (_pointer.virtualPointer() != _isDrawn) {
        _isDrawn = !_isDrawn;
        _hasMoved = true;
        _sys.setMouseCursorVisible(!_isDrawn);
    }
    _hasMoved |= isEvent && _isDrawn && event.type == EventType::kMouseMove;
    return isEvent;
}

void Input::show(const Surface &screen) {
    _width = screen.w;
    _height = screen.h;
    _hasMoved = false;
    if (!_isDrawn)
        return _sys.updateScreen(screen);
    Surface marked = screen;
    _pointer.drawMarker(marked);
    _sys.updateScreen(marked);
}

void Input::setTextInput(bool isOn) {
    _sys.setTextInput(isOn);
    // A controller can still press a box's buttons, unless a letter is one of the controls.
    _pointer.textInput(isOn && _bindsKeys);
}

} // namespace reluva::director
