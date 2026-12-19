// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for the launcher (src/gui/launcher.cpp), drawn without a display
// on SDL's offscreen video driver and software renderer, a frame at a
// time. Its controls are found by their labels as Dear ImGui draws them
// (src/gui/ui_items.h) and pressed with the mouse events a player's would
// send; its file dialogs are answered by the test.

#include "backends/platform/sdl3/sdl_system.h"
#include "gui/launcher.h"
#include "gui/ui_items.h"
#include "tests/support/content_fixture.h"
#include "tests/support/test.h"

#include <SDL3/SDL.h>

#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace {

using namespace reluva;
using test::ContentFixture;

// The launcher on an offscreen window, with what it drew last frame.
struct Screen {
    SdlSystem sys;
    Config config;
    std::unique_ptr<Launcher> launcher;
    std::vector<ui::Item> items;
    std::vector<LauncherDialog> asked; // each dialog the launcher asked for
    std::optional<std::string> answer; // what the next dialog answers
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

    // The control last drawn with `label` as shown, if it was.
    const ui::Item *find(const std::string &label) const {
        for (auto it = items.rbegin(); it != items.rend(); ++it)
            if (ui::shownLabel(it->label) == label)
                return &*it;
        return nullptr;
    }

    // A player's click on it: the pointer there, then the button down and
    // up a frame each, as ImGui takes one change of a button a frame.
    bool click(const std::string &label) {
        const ui::Item *item = find(label);
        if (!item || item->disabled)
            return false;
        const float x = (item->x0 + item->x1) / 2;
        const float y = (item->y0 + item->y1) / 2;
        const SDL_WindowID window = SDL_GetWindowID(sys.window());
        SDL_Event motion{};
        motion.motion.type = SDL_EVENT_MOUSE_MOTION;
        motion.motion.windowID = window;
        motion.motion.x = x;
        motion.motion.y = y;
        SDL_PushEvent(&motion);
        frame();
        for (const bool down : {true, false}) {
            SDL_Event button{};
            button.button.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            button.button.windowID = window;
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
};

// An empty list: nothing to start or change, and Quit ends it; with no
// content storage, no Mods button.
void testEmpty(const std::filesystem::path &tmp) {
    Screen screen(tmp / "reluva.ini");
    const ui::Item *start = screen.find("Start");
    CHECK(start && start->disabled);
    CHECK(screen.find("Add Game...") && !screen.find("Add Game...")->disabled);
    CHECK(!screen.find("Mods..."));
    CHECK(!screen.quit);
    CHECK(screen.click("Quit"));
    CHECK(screen.quit && !screen.started);
}

// Add Game... asks for a folder; cancelled, nothing is added, and the
// button can be used again.
void testCancelledDialog(const std::filesystem::path &tmp) {
    Screen screen(tmp / "reluva.ini");
    CHECK(screen.click("Add Game..."));
    CHECK(screen.asked.size() == 1 && screen.asked[0] == LauncherDialog::kOpenFolder);
    CHECK(screen.config.targets().empty());
    CHECK(!screen.find("Add Game...")->disabled);
}

// With content storage and a game selected, Mods... opens its window, with
// its mods; Add Mod Folder... takes the folder the dialog
// answers as a mod, kept in the content system's files.
void testModsWindow(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
    {
        Config config;
        CHECK(!config.load(fixture.main));
        config.set(Config::kGlobalSection, "last_target", fixture.target);
        config.set(fixture.target, "description", "Elite Force");
        CHECK(!config.save());
    }
    test::writeFile(fixture.mods / "gamma" / "reluva.mod.ini", "[mod]\nschema=1\nname=Gamma\n");
    Screen screen(fixture.main);
    screen.launcher->setContentStorage({fixture.data, fixture.data, fixture.data, fixture.data}, fixture.main);
    screen.frame();
    CHECK(screen.click("Mods..."));
    CHECK(screen.find("Alpha") && screen.find("Beta") && !screen.find("Gamma"));
    CHECK(screen.find("Add Mod Folder..."));
    screen.answer = (fixture.mods / "gamma").string();
    CHECK(screen.click("Add Mod Folder..."));
    screen.frame();
    CHECK(screen.asked.size() == 1 && screen.asked[0] == LauncherDialog::kOpenFolder);
    CHECK(screen.find("Gamma"));

    CHECK(test::succeeded(fixture.manager.refresh()));
    // As the same folder, not the same text: Windows keeps it in its own
    // spelling.
    bool found = false;
    for (const RegisteredModObservation &mod : fixture.manager.mods()) {
        std::error_code error;
        found = found || std::filesystem::equivalent(mod.record.folder, fixture.mods / "gamma", error);
    }
    CHECK(found);
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.launcher", {
                                                                 {"empty", testEmpty},
                                                                 {"cancelled dialog", testCancelledDialog},
                                                                 {"mods window", testModsWindow},
                                                             });
