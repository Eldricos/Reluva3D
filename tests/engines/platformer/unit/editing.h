// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Platformer's unit tests: the level editor driven by its mouse and keys,
// on a new game, for the editor's suites.

#pragma once

#include "common/headless_system.h"
#include "engines/platformer/editor/editor.h"
#include "engines/platformer/sample/sample_game.h"

#include "tests/support/test.h"

#include <algorithm>
#include <deque>
#include <filesystem>
#include <memory>
#include <string>

namespace reluva::platformer::editing {

// The headless System, with events to give.
class QueueSystem : public HeadlessSystem {
public:
    std::deque<Event> events;
    std::string quitAsked; // the last question confirmQuit asked
    bool quitLeaves = true;
    bool noClipboard = false; // as a system without one
    bool setClipboardText(const std::string &text) override {
        return !noClipboard && HeadlessSystem::setClipboardText(text);
    }
    bool clipboardText(std::string &out) override {
        out.clear();
        return !noClipboard && HeadlessSystem::clipboardText(out);
    }
    std::string clipboard() {
        std::string text;
        clipboardText(text);
        return text;
    }
    bool confirmQuit(const std::string &text, bool, const std::string &) override {
        quitAsked = text;
        return quitLeaves;
    }
    bool pollEvent(Event &ev) override {
        if (events.empty())
            return false;
        ev = events.front();
        events.pop_front();
        return true;
    }
    void key(uint32_t k, uint16_t mods = 0) {
        Event ev;
        ev.type = EventType::kKeyDown;
        ev.key = k;
        ev.mods = mods;
        events.push_back(ev);
        ev.type = EventType::kKeyUp;
        events.push_back(ev);
    }
    void mouse(EventType type, int x, int y, MouseButton button = MouseButton::kLeft, uint16_t mods = 0) {
        Event ev;
        ev.type = type;
        ev.mouseX = x;
        ev.mouseY = y;
        ev.button = button;
        ev.mods = mods;
        events.push_back(ev);
    }
    void click(int x, int y, MouseButton button = MouseButton::kLeft, uint16_t mods = 0) {
        mouse(EventType::kMouseMove, x, y);
        mouse(EventType::kMouseDown, x, y, button, mods);
        mouse(EventType::kMouseUp, x, y, button, mods);
    }
    void doubleClick(int x, int y) {
        click(x, y);
        mouse(EventType::kMouseDown, x, y);
        events.back().clicks = 2;
        mouse(EventType::kMouseUp, x, y);
        events.back().clicks = 2;
    }
    void drag(int x0, int y0, int x1, int y1, uint16_t mods = 0) {
        mouse(EventType::kMouseMove, x0, y0);
        mouse(EventType::kMouseDown, x0, y0, MouseButton::kLeft, mods);
        mouse(EventType::kMouseMove, x1, y1);
        mouse(EventType::kMouseUp, x1, y1, MouseButton::kLeft, mods);
    }
    void wheel(int x, int y, int by) {
        mouse(EventType::kMouseMove, x, y);
        Event ev;
        ev.type = EventType::kMouseWheel;
        ev.mouseX = x;
        ev.mouseY = y;
        ev.wheelY = by;
        events.push_back(ev);
    }
    void type(const std::string &text) {
        Event ev;
        ev.type = EventType::kTextInput;
        text.copy(ev.text, sizeof(ev.text) - 1);
        events.push_back(ev);
    }
};

struct Editing {
    QueueSystem sys;
    GameTarget target;
    std::unique_ptr<Editor> editor;

    // A new game; with `made`, the one an Editing before it made, opened afresh.
    explicit Editing(const std::filesystem::path &tmp, bool made = false) {
        target.path = tmp / "game";
        target.savePath = tmp / "saves";
        if (!made)
            CHECK(!writeNewGame(target.path, "Edits", true));
        editor = std::make_unique<Editor>(sys, target, nullptr);
        CHECK(!editor->open());
    }
    Editor &ed() const { return *editor; }
    const Level &level() const { return editor->level(); }
    int count(const std::string &type) const {
        return int(std::count_if(level().objects.begin(), level().objects.end(),
                                 [&](const LevelObject &o) { return o.type == type; }));
    }
};

} // namespace reluva::platformer::editing
