// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// The launcher (src/gui/launcher.cpp) for tests, drawn without a display
// on SDL's offscreen video driver and software renderer, a frame at a
// time. Its controls are found by their labels as Dear ImGui drew them
// (src/gui/ui_items.h) and pressed with the events a player's mouse and
// keyboard would send; its file dialogs are answered by the test.

#include "backends/platform/sdl3/sdl_system.h"
#include "gui/launcher.h"
#include "gui/ui_items.h"
#include "tests/support/test.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** The launcher on an offscreen window, with what it drew last frame. */
struct Screen {
    SdlSystem sys;
    Config config;
    std::unique_ptr<Launcher> launcher;
    std::vector<ui::Item> items;
    /** Each dialog the launcher asked for. */
    std::vector<LauncherDialog> asked;
    /** What the next dialog answers; none cancels it. */
    std::optional<std::string> answer;
    std::optional<GameTarget> started;
    bool quit = false;

    explicit Screen(const std::filesystem::path &mainIni) {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
        SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
        CHECK(!sys.init());
        CHECK(!config.load(mainIni));
        launcher = std::make_unique<Launcher>(sys, config);
        launcher->setChooser([this](LauncherDialog kind) {
            asked.push_back(kind);
            return std::exchange(answer, std::nullopt);
        });
        ui::recordItems(true);
        frame();
    }

    void frame() {
        (void)ui::takeItems();
        if (std::optional<GameTarget> target = launcher->frame(quit))
            started = std::move(target);
        items = ui::takeItems();
    }

    /** The last control drawn that `match` takes. */
    const ui::Item *findIf(const std::function<bool(const ui::Item &)> &match) const {
        for (auto it = items.rbegin(); it != items.rend(); ++it)
            if (match(*it))
                return &*it;
        return nullptr;
    }

    /** The control last drawn with `label` as shown, if it was. */
    const ui::Item *find(const std::string &label) const {
        return findIf([&](const ui::Item &item) { return ui::shownLabel(item.label) == label; });
    }

    /** The last control drawn with the id ui::itemId gives `path`. */
    const ui::Item *byId(const std::vector<std::string> &path) const {
        const uint32_t id = ui::itemId(path);
        return findIf([&](const ui::Item &item) { return item.id == id; });
    }

    /** The first control drawn with `label` as given to ImGui ("##on"), that can be used. */
    const ui::Item *findUsable(const std::string &label) const {
        for (const ui::Item &item : items)
            if (item.label == label && !item.disabled)
                return &item;
        return nullptr;
    }

    /**
     * The control with `label` as given to ImGui ("##on") on the same line
     * as the one shown as `row`: a table row's checkbox, say.
     */
    const ui::Item *inRow(const std::string &row, const std::string &label) const {
        const ui::Item *anchor = find(row);
        if (!anchor)
            return nullptr;
        const float y = (anchor->y0 + anchor->y1) / 2;
        return findIf([&](const ui::Item &item) { return item.label == label && item.y0 <= y && y <= item.y1; });
    }

    /**
     * A player's click on `item`: the pointer there, then the button down
     * and up a frame each, as ImGui takes one change of a button a frame.
     */
    bool click(const ui::Item *item) {
        if (!item || item->disabled)
            return false;
        const float x = (item->x0 + item->x1) / 2;
        const float y = (item->y0 + item->y1) / 2;
        SDL_Event motion{};
        motion.motion.type = SDL_EVENT_MOUSE_MOTION;
        motion.motion.windowID = window();
        motion.motion.x = x;
        motion.motion.y = y;
        SDL_PushEvent(&motion);
        frame();
        for (const bool down : {true, false}) {
            SDL_Event button{};
            button.button.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            button.button.windowID = window();
            button.button.button = SDL_BUTTON_LEFT;
            button.button.down = down;
            button.button.clicks = 1;
            button.button.x = x;
            button.button.y = y;
            SDL_PushEvent(&button);
            frame();
        }
        frame();
        return true;
    }

    bool click(const std::string &label) { return click(find(label)); }

    /** Pick `option` from the combo box or popup that `opener` opens. */
    bool choose(const ui::Item *opener, const std::string &option) { return click(opener) && click(option); }

    /** Type `text` where the keyboard's focus is. */
    void type(const std::string &text) {
        // SDL keeps the pointer, not the text, until the event is read.
        _typed = text;
        SDL_Event event{};
        event.text.type = SDL_EVENT_TEXT_INPUT;
        event.text.windowID = window();
        event.text.text = _typed.c_str();
        SDL_PushEvent(&event);
        frame();
    }

    /** Press and release `key`, with `mod` (SDL_KMOD_CTRL, say) held. */
    void press(SDL_Keycode key, SDL_Scancode scancode, SDL_Keymod mod = SDL_KMOD_NONE) {
        for (const bool down : {true, false}) {
            SDL_Event event{};
            event.key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            event.key.windowID = window();
            event.key.key = key;
            event.key.scancode = scancode;
            event.key.mod = mod;
            event.key.down = down;
            SDL_PushEvent(&event);
            frame();
        }
    }

private:
    SDL_WindowID window() const { return SDL_GetWindowID(sys.window()); }

    std::string _typed;
};

} // namespace reluva::test
