// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// How the SDL backend shows a game's picture (sdl_system.cpp): the shape it
// has in the window, and where in it the mouse is. In SDL's own window that
// isn't shown anywhere, drawn without a GPU.

#include "backends/platform/sdl3/sdl_system.h"
#include "common/system.h"
#include "tests/support/test.h"

#include <SDL3/SDL.h>

#include <cmath>
#include <filesystem>
#include <optional>

using namespace reluva;

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 200;

/** Where the picture is in the window. */
SDL_FRect shown(const SdlSystem &system) {
    SDL_FRect rect{};
    CHECK(SDL_GetRenderLogicalPresentationRect(SDL_GetRenderer(system.window()), &rect));
    return rect;
}

bool isAt(const SDL_FRect &rect, float x, float y, float w, float h) {
    const auto near = [](float a, float b) { return std::abs(a - b) < 0.01f; };
    return near(rect.x, x) && near(rect.y, y) && near(rect.w, w) && near(rect.h, h);
}

/** Where a click there in the window is for the game. */
std::optional<Event> click(SdlSystem &system, float x, float y) {
    for (const SDL_EventType type : {SDL_EVENT_MOUSE_BUTTON_DOWN, SDL_EVENT_MOUSE_BUTTON_UP}) {
        SDL_Event event{};
        event.type = type;
        event.button.windowID = SDL_GetWindowID(system.window());
        event.button.button = SDL_BUTTON_LEFT;
        event.button.x = x;
        event.button.y = y;
        SDL_PushEvent(&event);
    }
    std::optional<Event> out;
    Event event;
    while (system.pollEvent(event))
        if (event.type == EventType::kMouseDown)
            out = event;
    return out;
}

void open(SdlSystem &system, int width, int height) {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    CHECK(!system.init());
    DisplayOptions options;
    options.pauseOnFocusLoss = false;
    system.setDisplayOptions(options);
    CHECK(SDL_SetWindowSize(system.window(), width, height) && SDL_SyncWindow(system.window()));
}

void testShape() {
    SdlSystem system;
    open(system, 1280, 960);
    CHECK(!system.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8));
    CHECK(isAt(shown(system), 0, 80, 1280, 800));
    system.setScreenShape(4, 3);
    CHECK(!system.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8));
    CHECK(isAt(shown(system), 0, 0, 1280, 960));
    // Of every size the game changes to.
    CHECK(!system.initGraphics(640, 350, PixelFormat::kCLUT8));
    CHECK(isAt(shown(system), 0, 0, 1280, 960));
    // The next game's is its own.
    system.resetForLauncher();
    CHECK(!system.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8));
    CHECK(isAt(shown(system), 0, 80, 1280, 800));
}

void testWindowSize() {
    SdlSystem system;
    open(system, 1000, 700);
    DisplayOptions options;
    options.windowScale = 2;
    system.setDisplayOptions(options);
    system.setScreenShape(4, 3);
    CHECK(!system.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8));
    int w = 0;
    int h = 0;
    CHECK(SDL_GetWindowSize(system.window(), &w, &h) && w == 640 && h == 480);
}

void testMouse() {
    SdlSystem system;
    open(system, 1280, 960);
    system.setScreenShape(4, 3);
    CHECK(!system.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8));
    const std::optional<Event> middle = click(system, 642, 482);
    CHECK(middle && middle->mouseX == 160 && middle->mouseY == 100);
    const std::optional<Event> last = click(system, 1279, 959);
    CHECK(last && last->mouseX == kWidth - 1 && last->mouseY == kHeight - 1);
}

void testDrawn() {
    SdlSystem system;
    open(system, 640, 480);
    system.setScreenShape(4, 3);
    CHECK(!system.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8));
    const Color colors[] = {{255, 0, 0}, {0, 0, 255}};
    system.setPalette(colors, 0, 2);
    Surface picture;
    picture.create(kWidth, kHeight, PixelFormat::kCLUT8);
    for (int y = kHeight / 2; y < kHeight; ++y)
        for (int x = 0; x < kWidth; ++x)
            picture.row(y)[x] = 1;
    system.updateScreen(picture);
    SDL_Surface *window = SDL_RenderReadPixels(SDL_GetRenderer(system.window()), nullptr);
    CHECK(window && window->w == 640 && window->h == 480);
    const auto isBlue = [&](int y) {
        Uint8 r = 0;
        Uint8 g = 0;
        Uint8 b = 0;
        Uint8 a = 0;
        CHECK(SDL_ReadSurfacePixel(window, 320, y, &r, &g, &b, &a) && r != b);
        return b > r;
    };
    CHECK(!isBlue(1) && !isBlue(237) && isBlue(242) && isBlue(478));
    SDL_DestroySurface(window);
}

const test::Suite kSuite("common.unit.sdl_picture",
                         {
                             {"shape", [](const std::filesystem::path &) { testShape(); }},
                             {"window size", [](const std::filesystem::path &) { testWindowSize(); }},
                             {"mouse", [](const std::filesystem::path &) { testMouse(); }},
                             {"drawn", [](const std::filesystem::path &) { testDrawn(); }},
                         });

} // namespace
