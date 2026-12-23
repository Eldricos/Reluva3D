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
#include "tests/support/content_fixture.h"
#include "tests/support/test.h"
#include "tests/support/zip_writer.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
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
    /** Each URL the launcher would have the system's programs open; none is. */
    std::vector<std::string> opened;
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
        launcher->setOpener([this](const std::string &url) {
            opened.push_back(url);
            return true;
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
    const ui::Item *byId(const std::vector<std::variant<std::string, int>> &path) const {
        const uint32_t id = ui::itemId(path);
        return findIf([&](const ui::Item &item) { return item.id == id; });
    }

    /** The control drawn just after `item`: a combo box beside a text box, say. */
    const ui::Item *after(const ui::Item *item) const {
        for (size_t i = 0; item && i + 1 < items.size(); ++i)
            if (&items[i] == item)
                return &items[i + 1];
        return nullptr;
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

    /** The mouse wheel turned `notches` (negative: down) over `item`, as a player scrolls a panel. */
    bool scroll(const ui::Item *item, float notches) {
        if (!item)
            return false;
        SDL_Event motion{};
        motion.motion.type = SDL_EVENT_MOUSE_MOTION;
        motion.motion.windowID = window();
        motion.motion.x = (item->x0 + item->x1) / 2;
        motion.motion.y = (item->y0 + item->y1) / 2;
        SDL_PushEvent(&motion);
        frame();
        SDL_Event wheel{};
        wheel.wheel.type = SDL_EVENT_MOUSE_WHEEL;
        wheel.wheel.windowID = window();
        wheel.wheel.y = notches;
        wheel.wheel.mouse_x = motion.motion.x;
        wheel.wheel.mouse_y = motion.motion.y;
        SDL_PushEvent(&wheel);
        frame();
        frame();
        return true;
    }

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

    /** Escape: closes the launcher's window on top, as a player does to go back to the list. */
    void escape() { press(SDLK_ESCAPE, SDL_SCANCODE_ESCAPE); }

private:
    SDL_WindowID window() const { return SDL_GetWindowID(sys.window()); }

    std::string _typed;
};

/**
 * Click the main window's action shown as `label`, scrolled to first: the
 * panel of actions is shorter than its buttons, and those it clips aren't
 * drawn.
 */
inline bool clickAction(Screen &screen, const std::string &label) {
    for (const float notches : {-10.0f, 20.0f})
        if (!screen.find(label))
            screen.scroll(screen.find("Mods..."), notches);
    return screen.click(label);
}

/**
 * The launcher with `fixture`'s game selected and its Mods window open.
 *
 * @param library Where the launcher keeps the games it imported; the
 *                fixture's game is one when it is inside.
 */
inline std::unique_ptr<Screen> openMods(ContentFixture &fixture, const std::filesystem::path &library = {}) {
    {
        Config config;
        CHECK(!config.load(fixture.main));
        config.set(Config::kGlobalSection, "last_target", fixture.target);
        config.set(fixture.target, "description", fixture.target);
        CHECK(!config.save());
    }
    auto screen = std::make_unique<Screen>(fixture.main);
    screen->launcher->setContentStorage({fixture.data, fixture.data, fixture.data, fixture.data}, fixture.main);
    if (!library.empty())
        screen->launcher->setLibraryDir(library);
    screen->frame();
    CHECK(screen->click("Mods..."));
    CHECK(screen->find("Add Mod Folder...") != nullptr);
    return screen;
}

/** A zip of `files` (name, text) at `path`. */
inline std::filesystem::path writeZip(const std::filesystem::path &path,
                                      const std::vector<std::pair<std::string, std::string>> &files) {
    std::vector<ZipFile> entries;
    for (const auto &[name, text] : files) {
        ZipFile entry;
        entry.name = name;
        entry.data = toBytes(text);
        entries.push_back(std::move(entry));
    }
    const std::vector<uint8_t> bytes = buildZip(entries);
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return path;
}

} // namespace reluva::test
