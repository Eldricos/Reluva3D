// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game picture's presenter (backends/platform/sdl3/sdl_presenter.h,
// docs/common/graphics/presentation.md), on SDL's software renderer: where
// a picture, and one rendered larger, is drawn, the mouse mapped back into
// it, and nothing changed without a picture.
//
//   reluva-tests common.unit.sdl_presenter

#include "backends/platform/sdl3/sdl_presenter.h"
#include "tests/support/test.h"

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>

using namespace reluva;

namespace {

struct Target {
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface{
        SDL_CreateSurface(100, 100, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface};
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface.get());

    Target(const Target &) = delete;
    Target &operator=(const Target &) = delete;
    Target() = default;
    ~Target() { SDL_DestroyRenderer(renderer); }

    // Each of the picture's pixels its own red, `scale` of the texture's
    // to one of the picture's.
    SDL_Texture *picture(int scale) const {
        SDL_Texture *t =
            SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 4 * scale, 2 * scale);
        std::array<uint8_t, 4 * 8 * 4 * 4> rgba{};
        for (int y = 0; y < 2 * scale; ++y)
            for (int x = 0; x < 4 * scale; ++x) {
                uint8_t *p = rgba.data() + (y * 4 * scale + x) * 4;
                p[0] = static_cast<uint8_t>(16 + 32 * ((y / scale) * 4 + x / scale));
                p[3] = 255;
            }
        SDL_UpdateTexture(t, nullptr, rgba.data(), 4 * scale * 4);
        SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
        return t;
    }
    void draw(const SdlPresenter &p, SDL_Texture *t) const {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        p.draw(renderer, t);
        SDL_FlushRenderer(renderer);
    }
    // The red there; -1 for the border's black.
    int red(int x, int y) const {
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        uint8_t a = 0;
        SDL_ReadSurfacePixel(surface.get(), x, y, &r, &g, &b, &a);
        return r == 0 ? -1 : (r - 16) / 32;
    }
};

void testDrawing() {
    Target t;
    CHECK(t.renderer != nullptr);
    SdlPresenter p;
    p.setPicture(4, 2);
    // 25 times, letterboxed into 100 by 50 halfway down.
    SDL_Texture *plain = t.picture(1);
    t.draw(p, plain);
    CHECK(t.red(10, 30) == 0 && t.red(90, 70) == 7 && t.red(60, 30) == 2 && t.red(50, 10) == -1 && t.red(50, 80) == -1);
    // A frame rendered twice as large lands in the same place.
    SDL_Texture *large = t.picture(2);
    t.draw(p, large);
    CHECK(t.red(10, 30) == 0 && t.red(90, 70) == 7 && t.red(50, 10) == -1);
    // At 4:3: 100 by 75, from 12 down.
    DisplayOptions d;
    d.aspect = DisplayOptions::Aspect::k4x3;
    p.setOptions(d);
    t.draw(p, plain);
    CHECK(t.red(50, 11) == -1 && t.red(10, 13) == 0 && t.red(90, 86) == 7 && t.red(50, 88) == -1);
    // No picture (the launcher): the whole target.
    p.setPicture(0, 0);
    t.draw(p, plain);
    CHECK(t.red(0, 0) == 0 && t.red(99, 99) == 7);
    SDL_DestroyTexture(plain);
    SDL_DestroyTexture(large);
}

void testMouse() {
    Target t;
    SdlPresenter p;
    p.setPicture(4, 2);
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.x = 50;
    e.motion.y = 50;
    e.motion.xrel = 25;
    e.motion.yrel = -50;
    p.mapEvent(t.renderer, e);
    CHECK(e.motion.x == 2 && e.motion.y == 1 && e.motion.xrel == 1 && e.motion.yrel == -2);
    e = {};
    e.type = SDL_EVENT_MOUSE_BUTTON_DOWN;
    e.button.x = 0;
    e.button.y = 25;
    p.mapEvent(t.renderer, e);
    CHECK(e.button.x == 0 && e.button.y == 0);
    e = {};
    e.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.mouse_x = 100;
    e.wheel.mouse_y = 75;
    p.mapEvent(t.renderer, e);
    CHECK(e.wheel.mouse_x == 4 && e.wheel.mouse_y == 2);
    // Without a picture, left as the renderer's.
    p.setPicture(0, 0);
    e = {};
    e.type = SDL_EVENT_MOUSE_MOTION;
    e.motion.x = 50;
    p.mapEvent(t.renderer, e);
    CHECK(e.motion.x == 50);
}

void testToast() {
    Target t;
    SdlPresenter p; // no picture: the texture fills the target
    SDL_Texture *plain = t.picture(1);
    auto rawRed = [&](int x, int y) {
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        uint8_t a = 0;
        SDL_ReadSurfacePixel(t.surface.get(), x, y, &r, &g, &b, &a);
        return r == 255 && g == 255 && b == 255 ? 256 : int(r);
    };
    t.draw(p, plain);
    const int under = rawRed(5, 5);
    SdlPresenter::drawToast(t.renderer, "Pixels: Sharp");
    SDL_FlushRenderer(t.renderer);
    // White text on a box that darkens the picture, at the top left; the rest untouched.
    int white = 0;
    for (int y = 0; y < 20; ++y)
        for (int x = 0; x < 100; ++x)
            white += rawRed(x, y) == 256;
    CHECK(white > 20 && rawRed(5, 5) < under && t.red(50, 50) == 6 && t.red(10, 90) == 4);
    // Nothing for no text.
    t.draw(p, plain);
    SdlPresenter::drawToast(t.renderer, "");
    SDL_FlushRenderer(t.renderer);
    CHECK(rawRed(5, 5) == under);
    SDL_DestroyTexture(plain);
}

// What the post stage is told; its pixels are the render check's, which has a GPU.
void testPost() {
    DisplayOptions o;
    CHECK(!SdlPost::wanted(o));
    for (auto set : {+[](DisplayOptions &d) { d.shaderScaling = true; }, +[](DisplayOptions &d) { d.scanlines = 1; },
                     +[](DisplayOptions &d) { d.brightness = 120; }, +[](DisplayOptions &d) { d.contrast = 90; }}) {
        DisplayOptions d;
        set(d);
        CHECK(SdlPost::wanted(d));
    }
    o.scanlines = 50;
    o.brightness = 150;
    o.contrast = 80;
    SdlPost::Uniforms u = SdlPost::uniforms(o, 3, 2.5f);
    CHECK(u.scale[0] == 3 && u.scale[1] == 2.5f && u.look[0] == 1 && u.look[1] == 0.5f);
    CHECK(u.look[2] == 1.5f && u.look[3] == 0.8f);
    CHECK(SdlPost::sampling(o) == SDL_SCALEMODE_LINEAR);
    // Smoothed in linear light only when asked; Nearest by the nearest sampler.
    o.pixels = DisplayOptions::Pixels::kSmooth;
    CHECK(SdlPost::uniforms(o, 1, 1).look[0] == 0);
    o.shaderScaling = true;
    CHECK(SdlPost::uniforms(o, 1, 1).look[0] == 2);
    o.pixels = DisplayOptions::Pixels::kNearest;
    CHECK(SdlPost::uniforms(o, 1, 1).look[0] == 0 && SdlPost::sampling(o) == SDL_SCALEMODE_NEAREST);
    // With no stage (this renderer can't take one), the picture as it is.
    Target t;
    SdlPresenter p;
    p.setPicture(4, 2);
    p.setOptions(o);
    SDL_Texture *picture = t.picture(1);
    t.draw(p, picture);
    CHECK(t.red(10, 30) == 0 && t.red(90, 70) == 7);
    SDL_DestroyTexture(picture);
}

void testWindowSize() {
    SdlPresenter p;
    p.setPicture(320, 200);
    int w = 0;
    int h = 0;
    p.windowSize(2, w, h);
    CHECK(w == 640 && h == 400);
    DisplayOptions d;
    d.aspect = DisplayOptions::Aspect::kAuto;
    p.setOptions(d);
    p.windowSize(2, w, h);
    CHECK(w == 640 && h == 480);
    // What the game says, with auto.
    p.setPicture(640, 480);
    p.setGameAspect(16 / 9.0f);
    p.windowSize(1, w, h);
    CHECK(w == 853 && h == 480);
}

} // namespace

static const test::Suite kSuite("common.unit.sdl_presenter",
                                {{"drawing", [](const std::filesystem::path &) { testDrawing(); }},
                                 {"mouse", [](const std::filesystem::path &) { testMouse(); }},
                                 {"toast", [](const std::filesystem::path &) { testToast(); }},
                                 {"post", [](const std::filesystem::path &) { testPost(); }},
                                 {"window size", [](const std::filesystem::path &) { testWindowSize(); }}});
