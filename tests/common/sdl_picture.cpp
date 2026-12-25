// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for how the SDL backend shows a game's 2D picture (sdl_system.cpp):
// how much of the window it has, and where in it the mouse is. The window is
// one that SDL only pretends to have, so no screen is needed.

#include "backends/platform/sdl3/sdl_system.h"
#include "tests/support/test.h"

#include <SDL3/SDL.h>

#include <cmath>

using namespace reluva;

namespace {

/** SDL's own stand-ins for a screen and a graphics card, while it lives. */
struct PretendScreen {
    PretendScreen() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, SDL_SOFTWARE_RENDERER);
    }
    ~PretendScreen() {
        SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
        SDL_ResetHint(SDL_HINT_RENDER_DRIVER);
    }
};

/** Moves the mouse to a point of the window and presses there: both have to say that pixel. */
void checkMouse(SdlSystem &sys, SDL_Window *window, float x, float y, int pixelX, int pixelY) {
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
    SDL_Event move{};
    move.type = SDL_EVENT_MOUSE_MOTION;
    move.motion.windowID = SDL_GetWindowID(window);
    move.motion.x = x;
    move.motion.y = y;
    CHECK(SDL_PushEvent(&move));
    SDL_Event button{};
    button.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    button.button.windowID = SDL_GetWindowID(window);
    button.button.button = SDL_BUTTON_LEFT;
    button.button.x = x;
    button.button.y = y;
    CHECK(SDL_PushEvent(&button));
    button.type = SDL_EVENT_MOUSE_BUTTON_UP;
    CHECK(SDL_PushEvent(&button));
    for (const EventType type : {EventType::kMouseMove, EventType::kMouseDown, EventType::kMouseUp}) {
        Event out{};
        CHECK(sys.pollEvent(out) && out.type == type);
        CHECK(out.mouseX == pixelX && out.mouseY == pixelY);
    }
}

void testShape() {
    const PretendScreen screen;
    SdlSystem sys;
    if (const Error err = sys.init())
        return test::fail(err.message);
    DisplayOptions options;
    options.pauseOnFocusLoss = false;
    sys.setDisplayOptions(options);
    int count = 0;
    SDL_Window **windows = SDL_GetWindows(&count);
    SDL_Window *window = count == 1 ? windows[0] : nullptr;
    SDL_free(windows);
    if (!window)
        return test::fail("no window");
    CHECK(SDL_SetWindowSize(window, 1280, 960) && SDL_SyncWindow(window));
    const auto shownAs = [&](float w, float h) {
        SDL_FRect rect{};
        return SDL_GetRenderLogicalPresentationRect(SDL_GetRenderer(window), &rect) && std::fabs(rect.w - w) < 0.01f &&
               std::fabs(rect.h - h) < 0.01f;
    };

    // Taller pixels: all of a 4:3 window.
    sys.setPictureShape(4, 3);
    CHECK(!sys.initGraphics(320, 200, PixelFormat::kCLUT8));
    CHECK(shownAs(1280, 960));
    checkMouse(sys, window, 2, 2, 0, 0);
    checkMouse(sys, window, 642, 482, 160, 100);
    checkMouse(sys, window, 1278, 958, 319, 199);

    // Wider ones.
    sys.setPictureShape(4, 3);
    CHECK(!sys.initGraphics(320, 480, PixelFormat::kCLUT8));
    CHECK(shownAs(1280, 960));
    checkMouse(sys, window, 1278, 482, 319, 241);

    // The next picture hasn't the shape: its pixels are square, with borders.
    CHECK(!sys.initGraphics(320, 200, PixelFormat::kCLUT8));
    CHECK(shownAs(1280, 800));
    checkMouse(sys, window, 642, 482, 160, 100);
    checkMouse(sys, window, 1278, 878, 319, 199);
}

} // namespace

static const test::Suite kSuite("common.unit.sdl_picture",
                                {
                                    {"shape", [](const std::filesystem::path &) { testShape(); }},
                                });
