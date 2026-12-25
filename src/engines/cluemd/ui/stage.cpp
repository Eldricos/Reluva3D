// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/cluemd/ui/stage.h"

#include "engines/cluemd/game/game_data.h"
#include "engines/cluemd/ui/shortcuts.h"

#include <algorithm>

namespace reluva::cluemd {

namespace {

constexpr uint32_t kFrameMs = 10; // so there are no more than cluemd.cpp's maximumSafeFps

// A wait that starts later than this after the last has nothing to do with it.
constexpr uint64_t kNextWaitMs = 100;

// Where the pointer can go, and where it starts (0ca8:0525).
constexpr Rect kReach = {6, 4, 311, 189};
constexpr Point kStart = {152, 92};

// The magnifying glass is looked through: its middle is where it points.
constexpr int kGlassMiddle = 6;

} // namespace

Stage::Stage(System &system, const GameData &data, const std::map<std::string, std::string> &settings)
    : _system(system), _pointers(data.program.pointers), _bell(system, settings), _canvas(data.font, data.display),
      _pointer(kStart) {
    _source.configure(input::PointerCommands::kBasic, settings, shortcutActions());
    _keysBound = std::ranges::any_of(settings, [](const auto &setting) {
        return setting.first.starts_with("binding.") && setting.second.find("key:") != std::string::npos;
    });
}

void Stage::show() {
    _frame = _canvas.surface();
    if (_pointerShown) {
        const int offset = _shape == kMagnifyingGlass ? kGlassMiddle : 0;
        draw::blit(_frame, _pointers[_shape], _pointer.x - offset, _pointer.y - offset, kSeeThrough);
    }
    _system.updateScreen(_frame);
}

uint64_t Stage::in(uint64_t ms) const {
    return (now() - _overAt < kNextWaitMs ? _overAt : now()) + ms;
}

Input Stage::next(uint64_t until) {
    for (;;) {
        Event event;
        while (_inputs.empty() && _source.poll(_system, event, kScreenW, kScreenH))
            take(event);
        for (const std::string &id : _source.takeCommands())
            _inputs.push_back({.kind = Input::Kind::kCommand, .command = shortcut(id)});
        if (!_inputs.empty()) {
            const Input input = _inputs.front();
            if (input.kind != Input::Kind::kLeave)
                _inputs.pop_front();
            if (input.kind == Input::Kind::kPress)
                _down = true;
            if (input.kind == Input::Kind::kRelease || input.kind == Input::Kind::kLetGo)
                _down = false;
            _overAt = 0;
            return input;
        }
        if (now() >= until) {
            _overAt = until;
            return {};
        }
        show();
        _system.delayMillis(kFrameMs);
    }
}

Stage::Held Stage::hold(uint64_t ms) {
    using enum Input::Kind;
    const uint64_t until = in(ms);
    for (;;) {
        const Input input = next(until);
        if (input.kind == kLeave)
            return Held::kLeave;
        if (input.kind == kNone)
            return Held::kOver;
        if (input.kind == kPress || (input.kind == kKey && (input.key == key::kReturn || input.key == key::kEscape)))
            return Held::kCut;
    }
}

void Stage::waitForRelease() {
    while (_down && next().kind != Input::Kind::kLeave) {}
}

void Stage::take(const Event &event) {
    using enum Input::Kind;
    const auto point = [&] {
        _pointer = {std::clamp(event.mouseX, kReach.left, kReach.right - 1),
                    std::clamp(event.mouseY, kReach.top, kReach.bottom - 1)};
    };
    switch (event.type) {
    case EventType::kQuit:
    case EventType::kReturnToLauncher:
        _inputs.push_back({kLeave});
        break;
    case EventType::kMouseMove:
        point();
        _inputs.push_back({kMove});
        break;
    case EventType::kMouseDown:
    case EventType::kMouseUp:
        if (event.button != MouseButton::kLeft)
            break;
        // What's let go of because the window lost the focus comes after that.
        if (!_focused) {
            _inputs.push_back({kLetGo});
            break;
        }
        point();
        _inputs.push_back({event.type == EventType::kMouseDown ? kPress : kRelease});
        break;
    case EventType::kFocusLost:
    case EventType::kFocusGained:
        _focused = event.type == EventType::kFocusGained;
        break;
    case EventType::kKeyDown:
        _inputs.push_back({kKey, event.key == key::kKpEnter ? key::kReturn : event.key});
        break;
    case EventType::kTextInput:
        for (const char *c = event.text; _typing && *c; ++c)
            if (*c >= ' ' && *c <= '~')
                _inputs.push_back({kLetter, 0, *c});
        break;
    default:
        break;
    }
}

void Stage::setTyping(bool typing) {
    _typing = typing;
    _system.setTextInput(typing);
    // Typed letters aren't the commands they're bound to. With none bound,
    // the controller goes on working: it may be all the player has to hand.
    if (_keysBound)
        _source.textInput(typing);
}

} // namespace reluva::cluemd
