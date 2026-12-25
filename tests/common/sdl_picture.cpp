// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for how the SDL backend shows a game's picture: with pixels taller
// than they're wide, the window's shape and the mouse's place in the
// picture. SDL's dummy video driver stands in for a screen.

#include "backends/platform/sdl3/sdl_system.h"
#include "tests/support/test.h"

#include <SDL3/SDL.h>

#include <filesystem>

namespace {

using namespace reluva;

// Moves the mouse to a place in the window, and gives where in the picture the game has it.
Event moveTo(SdlSystem &system, float x, float y) {
    SDL_Event move{};
    move.type = SDL_EVENT_MOUSE_MOTION;
    move.motion.windowID = SDL_GetWindowID(SDL_GetWindows(nullptr)[0]);
    move.motion.x = x;
    move.motion.y = y;
    SDL_PushEvent(&move);
    // SDL may say once that there are no more with this one still to come.
    for (int empty = 0; empty < 3;) {
        Event event;
        if (!system.pollEvent(event))
            ++empty;
        else if (event.type == EventType::kMouseMove)
            return event;
    }
    return {};
}

void testPixelHeight() {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    SdlSystem system;
    CHECK(!system.init());
    DisplayOptions options;
    options.windowScale = 2;
    options.vsync = false;
    options.pauseOnFocusLoss = false;
    system.setDisplayOptions(options);
    int w = 0;
    int h = 0;
    SDL_Window *window = SDL_GetWindows(nullptr)[0];

    CHECK(!system.initGraphics(320, 200, PixelFormat::kCLUT8));
    SDL_GetWindowSize(window, &w, &h);
    CHECK(w == 640);
    CHECK(h == 400);
    CHECK(moveTo(system, 638, 398).mouseY == 199);

    system.setPixelHeight(1.2F);
    CHECK(!system.initGraphics(320, 200, PixelFormat::kCLUT8));
    SDL_GetWindowSize(window, &w, &h);
    CHECK(w == 640);
    CHECK(h == 480);
    const Event corner = moveTo(system, 638, 478);
    CHECK(corner.mouseX == 319);
    CHECK(corner.mouseY == 199);
    CHECK(moveTo(system, 0, 240).mouseY == 100);

    // The next game starts with square ones.
    system.resetForLauncher();
    system.setDisplayOptions(options);
    CHECK(!system.initGraphics(320, 200, PixelFormat::kCLUT8));
    SDL_GetWindowSize(window, &w, &h);
    CHECK(h == 400);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.sdl_picture",
                                        {{"tall pixels", [](const std::filesystem::path &) { testPixelHeight(); }}});
