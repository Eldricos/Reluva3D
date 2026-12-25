// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for how the SDL backend shows a game's picture (sdl_system.cpp), on
// SDL's dummy display with its software renderer: no screen is needed.

#include "backends/platform/sdl3/sdl_system.h"
#include "image/image.h"
#include "tests/support/test.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

using namespace reluva;

namespace {

constexpr int kWidth = 320;
constexpr int kHeight = 200;

// What a screenshot of the window has: its size, and where the picture's
// one white block is in it.
struct Shown {
    int width = 0;
    int height = 0;
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

// The picture is black but for a white block of 40x40 at (200, 100).
Shown show(SdlSystem &sys, const std::filesystem::path &screenshots) {
    Surface screen;
    screen.create(kWidth, kHeight, PixelFormat::kCLUT8);
    for (int y = 100; y < 140; ++y)
        std::fill_n(screen.row(y) + 200, 40, uint8_t(1));
    const Color colors[2] = {{0, 0, 0}, {255, 255, 255}};
    sys.setPalette(colors, 0, 2);
    sys.setScreenshotDirectory(screenshots, SDLK_F12);
    SDL_Event key{};
    key.type = SDL_EVENT_KEY_DOWN;
    key.key.key = SDLK_F12;
    SDL_PushEvent(&key);
    Event event;
    while (sys.pollEvent(event)) {}
    sys.updateScreen(screen);

    Shown shown;
    for (const auto &entry : std::filesystem::directory_iterator(screenshots)) {
        std::ifstream in(entry.path(), std::ios::binary);
        const std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
        image::Image picture;
        if (image::decode(bytes, picture))
            continue;
        shown = {picture.w, picture.h, picture.w, picture.h, 0, 0};
        for (int y = 0; y < picture.h; ++y)
            for (int x = 0; x < picture.w; ++x)
                if (picture.rgba[(size_t(y) * size_t(picture.w) + size_t(x)) * 4] > 127) {
                    shown.left = std::min(shown.left, x);
                    shown.top = std::min(shown.top, y);
                    shown.right = std::max(shown.right, x + 1);
                    shown.bottom = std::max(shown.bottom, y + 1);
                }
    }
    return shown;
}

// Where the game is told the mouse is, moved to (x, y) in the window.
Event mouseAt(SdlSystem &sys, float x, float y) {
    SDL_Event move{};
    move.type = SDL_EVENT_MOUSE_MOTION;
    move.motion.windowID = SDL_GetWindowID(sys.window());
    move.motion.x = x;
    move.motion.y = y;
    move.motion.yrel = 48;
    SDL_PushEvent(&move);
    // To the last of them: SDL ends what's polled at a time with a mark of its own.
    Event event;
    Event moved;
    while (sys.pollEvent(event))
        if (event.type == EventType::kMouseMove)
            moved = event;
    return moved;
}

// The other suites of a run get SDL as it was.
struct DummyDisplay {
    DummyDisplay() {
        SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
        SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    }
    ~DummyDisplay() {
        SDL_ResetHint(SDL_HINT_VIDEO_DRIVER);
        SDL_ResetHint(SDL_HINT_RENDER_DRIVER);
    }
    DummyDisplay(const DummyDisplay &) = delete;
    DummyDisplay &operator=(const DummyDisplay &) = delete;
};

void testScreenShape(const std::filesystem::path &tmp) {
    const DummyDisplay dummy;
    SdlSystem sys;
    const Error failed = sys.init();
    CHECK(!failed);
    if (failed)
        return;
    DisplayOptions options;
    options.windowScale = 2;
    sys.setDisplayOptions(options);

    // Square pixels, as each game starts with.
    CHECK(!sys.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8));
    std::filesystem::create_directories(tmp / "square");
    const Shown square = show(sys, tmp / "square");
    CHECK(square.width == 640 && square.height == 400);
    CHECK(square.left == 400 && square.right == 480 && square.top == 200 && square.bottom == 280);

    // At 4:3 the window and the block are a fifth taller, and the mouse is
    // still given in the game's own pixels.
    sys.setScreenShape(4, 3);
    CHECK(!sys.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8));
    std::filesystem::create_directories(tmp / "tall");
    const Shown tall = show(sys, tmp / "tall");
    CHECK(tall.width == 640 && tall.height == 480);
    CHECK(tall.left == 400 && tall.right == 480 && tall.top == 240 && tall.bottom == 336);
    const Event mouse = mouseAt(sys, 401, 241);
    CHECK(mouse.type == EventType::kMouseMove && mouse.mouseX == 200 && mouse.mouseY == 100 && mouse.moveY == 20);

    // The next game starts with square pixels again.
    sys.resetForLauncher();
    sys.setDisplayOptions(options);
    CHECK(!sys.initGraphics(kWidth, kHeight, PixelFormat::kCLUT8));
    std::filesystem::create_directories(tmp / "again");
    CHECK(show(sys, tmp / "again").height == 400);
}

} // namespace

static const test::Suite kSuite("common.unit.sdl_window", {{"screen shape", testScreenShape}});
