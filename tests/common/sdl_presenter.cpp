// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game picture's presenter (backends/platform/sdl3/sdl_presenter.h,
// docs/common/graphics/presentation.md), on SDL's software renderer: where
// a picture, and one rendered larger, is drawn, the mouse mapped back into
// it, and nothing changed without a picture.
//
//   reluva-tests common.unit.sdl_presenter

#include "backends/platform/sdl3/sdl_indexed_picture.h"
#include "backends/platform/sdl3/sdl_look_preview.h"
#include "backends/platform/sdl3/sdl_presenter.h"
#include "common/settings.h"
#include "tests/support/test.h"

#include <SDL3/SDL.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <vector>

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
                     +[](DisplayOptions &d) { d.mask = 1; }, +[](DisplayOptions &d) { d.vignette = 1; },
                     +[](DisplayOptions &d) { d.convergence = 1; }, +[](DisplayOptions &d) { d.bloom = 1; },
                     +[](DisplayOptions &d) { d.halation = 1; }, +[](DisplayOptions &d) { d.brightness = 120; },
                     +[](DisplayOptions &d) { d.contrast = 90; }}) {
        DisplayOptions d;
        set(d);
        CHECK(SdlPost::wanted(d));
    }
    o.scanlines = 50;
    o.brightness = 150;
    o.contrast = 80;
    o.mask = 40;
    o.maskType = DisplayOptions::Mask::kShadow;
    o.vignette = 20;
    o.convergence = 50;
    // A 3D frame at twice the picture's size, double-scanned.
    SdlPost::Uniforms u = SdlPost::uniforms(o, {0, 0, 640, 400}, {10, 20, 1920, 1000}, {2, 2});
    CHECK(u.scale[0] == 3 && u.scale[1] == 2.5f && u.look[0] == 1 && u.look[1] == 0.5f);
    CHECK(u.look[2] == 1.5f && u.look[3] == 0.8f && u.scale[2] == 1 && u.scale[3] == 1);
    CHECK(u.crt[0] == 0.4f && u.crt[1] == 2 && u.crt[2] == 0.2f && u.dest[0] == 10 && u.dest[3] == 1000);
    const auto plain = [](const DisplayOptions &d) { return SdlPost::uniforms(d, {0, 0, 1, 1}, {0, 0, 1, 1}, {}); };
    // The glow: its strengths, and half the picture's pixels each way,
    // whatever the texture's render scale.
    o.bloom = 30;
    o.halation = 60;
    u = plain(o);
    CHECK(u.shine[0] == 0.3f && u.shine[1] == 0.6f && SdlPost::glows(o));
    int gw = 0;
    int gh = 0;
    SdlPost::glowSize({0, 0, 640, 400}, 2, gw, gh);
    CHECK(gw == 160 && gh == 100);
    SdlPost::glowSize({0, 0, 321, 1}, 1, gw, gh);
    CHECK(gw == 161 && gh == 1);
    CHECK(settings::display({{settings::kBloom, "40"}, {settings::kHalation, "300"}}).halation == 100);
    o.bloom = 0;
    o.halation = 0;
    CHECK(!SdlPost::glows(o));
    // The source pass: a 3D frame at twice the picture's size, from the
    // middle of its texture.
    o.composite = 50;
    o.persistence = 100;
    o.interlace = true;
    CHECK(SdlPost::sources(o) && SdlPost::wanted(o));
    const SdlPost::SourceUniforms su = SdlPost::sourceUniforms(o, 1, {64, 0, 640, 400}, 1024, 512, 2);
    CHECK(su.frame[0] == 0.5f && su.frame[1] == 0.9f && su.frame[2] == 1 && su.frame[3] == 1);
    CHECK(su.from[0] == 0.0625f && su.from[2] == 0.625f && su.from[3] == 400.0f / 512);
    CHECK(su.pixel[0] == 2.0f / 1024 && su.pixel[2] == 200);
    const DisplayOptions read =
        settings::display({{settings::kComposite, "30"}, {settings::kPersistence, "120"}, {settings::kInterlace, "1"}});
    CHECK(read.composite == 30 && read.persistence == 100 && read.interlace);
    CHECK(su.pixel[3] == 0);
    o.composite = 0;
    o.persistence = 0;
    o.interlace = false;
    CHECK(!SdlPost::sources(o));
    // The Voodoo look in the same pass, but not on a frame already looked.
    o.voodooLook = true;
    CHECK(SdlPost::sources(o) && SdlPost::wanted(o));
    CHECK(SdlPost::sourceUniforms(o, 0, {0, 0, 640, 480}, 640, 480, 1).pixel[3] == 1);
    CHECK(SdlPost::sourceUniforms(o, 0, {0, 0, 640, 480}, 640, 480, 1, true).pixel[3] == 0);
    o.voodooLook = false;
    CHECK(settings::display({{settings::kRendererLook, "voodoo"}}).voodooLook);
    for (const char *other : {"off", "", "Voodoo", "voodoo2"})
        CHECK(!settings::display({{settings::kRendererLook, other}}).voodooLook);
    // A frame already looked is the game's to say, until it says not.
    SdlPresenter presenter;
    CHECK(!presenter.frameLooked());
    presenter.setFrameLooked(true);
    CHECK(presenter.frameLooked());
    CHECK(SdlPost::sampling(o) == SDL_SCALEMODE_LINEAR);
    // Smoothed in linear light only when asked; Nearest by the nearest sampler.
    o.pixels = DisplayOptions::Pixels::kSmooth;
    CHECK(plain(o).look[0] == 0);
    o.shaderScaling = true;
    CHECK(plain(o).look[0] == 2);
    o.pixels = DisplayOptions::Pixels::kNearest;
    CHECK(plain(o).look[0] == 0 && SdlPost::sampling(o) == SDL_SCALEMODE_NEAREST);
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

// The basic tier (sdl_basic_look.h), as any renderer draws it.
void testBasicLook() {
    Target t;
    SdlBasicLook basic(t.renderer);
    auto rgb = [&](int x, int y) {
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        uint8_t a = 0;
        SDL_ReadSurfacePixel(t.surface.get(), x, y, &r, &g, &b, &a);
        return std::array<int, 3>{r, g, b};
    };
    auto solid = [&](std::initializer_list<uint8_t> greys, int w, int h) {
        SDL_Texture *tex = SDL_CreateTexture(t.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
        std::vector<uint8_t> rgba;
        for (uint8_t g : greys)
            rgba.insert(rgba.end(), {g, g, g, 255});
        SDL_UpdateTexture(tex, nullptr, rgba.data(), w * 4);
        SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_NEAREST);
        return tex;
    };
    auto clear = [&] {
        SDL_SetRenderDrawColor(t.renderer, 0, 0, 0, 255);
        SDL_RenderClear(t.renderer);
    };
    int across = 0;
    int down = 0;
    SdlBasicLook::multiples({0, 0, 2, 1}, {0, 0, 5, 7.5f}, across, down);
    CHECK(across == 2 && down == 7);
    SdlBasicLook::multiples({0, 0, 320, 200}, {0, 0, 200, 100}, across, down);
    CHECK(across == 1 && down == 1);
    // Prescaled at 2.5: the nearest to 4 across, so only the middle pixel
    // is blended; smoothing all the way blurs its neighbours too.
    SDL_Texture *edge = solid({0, 255}, 2, 1);
    clear();
    basic.drawPrescaled(edge, {0, 0, 2, 1}, {0, 0, 5, 4});
    SDL_FlushRenderer(t.renderer);
    CHECK(rgb(0, 2)[0] < 8 && rgb(1, 2)[0] < 8 && std::abs(rgb(2, 2)[0] - 128) <= 16 && rgb(3, 2)[0] > 247);
    CHECK(rgb(4, 2)[0] > 247);
    clear();
    SDL_SetTextureScaleMode(edge, SDL_SCALEMODE_LINEAR);
    const SDL_FRect five{0, 0, 5, 4};
    SDL_RenderTexture(t.renderer, edge, nullptr, &five);
    SDL_FlushRenderer(t.renderer);
    CHECK(rgb(1, 2)[0] >= 8);
    SDL_DestroyTexture(edge);
    // Through the presenter: blended scanlines, each line's lower half at
    // 1 - scanlines, on a picture of 4x2 lines 25 window pixels high.
    SDL_Texture *white = solid({255, 255, 255, 255, 255, 255, 255, 255}, 4, 2);
    SdlPresenter p;
    p.setPicture(4, 2);
    p.setBasicLook(&basic);
    DisplayOptions o;
    o.scanlines = 50;
    p.setOptions(o);
    t.draw(p, white);
    CHECK(rgb(50, 30)[0] == 255 && std::abs(rgb(50, 45)[0] - 128) <= 1 && rgb(50, 55)[0] == 255);
    CHECK(std::abs(rgb(50, 70)[0] - 128) <= 1 && rgb(50, 10)[0] == 0);
    // Under two window pixels a line, none.
    clear();
    const SDL_FRect small{0, 0, 4, 3};
    SDL_RenderTexture(t.renderer, white, nullptr, &small);
    basic.drawOver({0, 0, 4, 3}, 0, 2, o);
    SDL_FlushRenderer(t.renderer);
    CHECK(rgb(1, 1)[0] == 255 && rgb(1, 2)[0] == 255);
    // The mask's stripes, a window pixel each, from the picture's left.
    o.scanlines = 0;
    o.mask = 100;
    p.setOptions(o);
    t.draw(p, white);
    CHECK((rgb(0, 50) == std::array<int, 3>{255, 0, 0}) && (rgb(1, 50) == std::array<int, 3>{0, 255, 0}));
    CHECK((rgb(2, 50) == std::array<int, 3>{0, 0, 255}) && (rgb(3, 50) == std::array<int, 3>{255, 0, 0}));
    // The vignette: the middle as it is, the corners darkest.
    o.mask = 0;
    o.vignette = 100;
    p.setOptions(o);
    t.draw(p, white);
    CHECK(rgb(50, 50)[0] == 255 && rgb(1, 26)[0] < 100 && rgb(98, 73)[0] < 100 && rgb(50, 26)[0] > rgb(1, 26)[0]);
    // None asked: the picture as it is.
    p.setOptions(DisplayOptions{});
    t.draw(p, white);
    CHECK(rgb(1, 26)[0] == 255 && rgb(50, 45)[0] == 255);
    SDL_DestroyTexture(white);
}

// screenshot_source=game's: the picture as drawn, at its own size, whatever
// the window, filters and all; a second texture blended over it, at its size.
void testReadPicture() {
    Target t;
    SdlPresenter p;
    p.setPicture(4, 2);
    DisplayOptions o;
    o.aspect = DisplayOptions::Aspect::k4x3;
    o.pixels = DisplayOptions::Pixels::kSmooth;
    p.setOptions(o);
    SDL_Texture *picture = t.picture(1);
    SDL_Texture *half = SDL_CreateTexture(t.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 2, 1);
    const std::array<uint8_t, 8> white{255, 255, 255, 128, 255, 255, 255, 0};
    SDL_UpdateTexture(half, nullptr, white.data(), 8);
    SDL_SetTextureBlendMode(half, SDL_BLENDMODE_BLEND);
    t.draw(p, picture);
    p.draw(t.renderer, half);
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> got(p.readPicture(t.renderer), SDL_DestroySurface);
    CHECK(got && got->w == 4 && got->h == 2);
    auto at = [&](int x, int y) {
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        uint8_t a = 0;
        SDL_ReadSurfacePixel(got.get(), x, y, &r, &g, &b, &a);
        return std::array<int, 2>{r, g};
    };
    // Left half: white at half over the picture's own reds; right: as drawn.
    if (got) {
        CHECK(std::abs(at(0, 0)[0] - (16 + 255) / 2) <= 2 && std::abs(at(0, 0)[1] - 128) <= 2);
        CHECK(at(2, 0)[0] == 16 + 64 && at(2, 0)[1] == 0 && at(3, 1)[0] == 16 + 32 * 7);
    }
    // The renderer's own target is left alone, and a new frame starts afresh.
    CHECK(SDL_GetRenderTarget(t.renderer) == nullptr);
    p.endFrame();
    CHECK(p.readPicture(t.renderer) == nullptr);
    SDL_DestroyTexture(half);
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

// The launcher's look preview: the testbed's pattern, filling its texture
// as a window would, with the basic tier's scanlines where they're asked.
void testLookPreview() {
    Target t;
    SdlBasicLook basic(t.renderer);
    SdlLookPreview preview(t.renderer, nullptr, &basic);
    const auto rows = [&](SDL_Texture *tex) {
        SDL_SetRenderTarget(t.renderer, tex);
        SDL_Surface *s = SDL_RenderReadPixels(t.renderer, nullptr);
        SDL_SetRenderTarget(t.renderer, nullptr);
        std::vector<int> sums;
        for (int y = 0; s && y < s->h; ++y) {
            int sum = 0;
            for (int x = 0; x < s->w; ++x) {
                uint8_t r = 0;
                uint8_t g = 0;
                uint8_t b = 0;
                uint8_t a = 0;
                SDL_ReadSurfacePixel(s, x, y, &r, &g, &b, &a);
                sum += r + g + b;
            }
            sums.push_back(sum);
        }
        SDL_DestroySurface(s);
        return sums;
    };
    DisplayOptions o;
    SDL_Texture *plain = preview.draw(o, 0, 64, 40);
    CHECK(plain && plain->w == 64 && plain->h == 40);
    const std::vector<int> flat = rows(plain);
    o.scanlines = 100;
    SDL_Texture *lined = preview.draw(o, 0, 64, 40);
    CHECK(lined == plain);
    const std::vector<int> lines = rows(lined);
    // 200 lines in 40 rows: too close for a line's gap, so none drawn;
    // square at 640 x 400, two rows a line, the second darker.
    CHECK(flat.size() == 40 && lines == flat);
    o.aspect = DisplayOptions::Aspect::kSquare;
    SDL_Texture *big = preview.draw(o, 0, 640, 400);
    CHECK(big && big->w == 640);
    const std::vector<int> two = rows(big);
    o.scanlines = 0;
    const std::vector<int> none = rows(preview.draw(o, 0, 640, 400));
    CHECK(two.size() == 400 && none.size() == 400 && two[101] < none[101] && two[100] == none[100]);
    CHECK(!preview.draw(o, 0, 0, 10));
}

// A palette's colours: each of red, green and blue a different sum of the index.
Color shade(int i) {
    return {static_cast<uint8_t>(i), static_cast<uint8_t>(255 - i), static_cast<uint8_t>((i * 7) & 255)};
}

void testIndexedPicture() {
    Target t;
    // SDL's software renderer draws 8-bit textures itself, by its blitter
    // on the processor; the system uses this on the GPU renderer alone,
    // but here the colours can be read back without a GPU.
    CHECK(SdlIndexedPicture::native(t.renderer));
    SdlIndexedPicture indexed(t.renderer, 16, 16);
    CHECK(indexed.ok());
    Surface frame;
    frame.create(16, 16, PixelFormat::kCLUT8);
    for (int i = 0; i < 256; ++i)
        frame.pixels[static_cast<size_t>(i)] = static_cast<uint8_t>(i);
    SDL_Texture *picture = SDL_CreateTexture(t.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 16, 16);
    SDL_Texture *other = SDL_CreateTexture(t.renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 4, 4);
    const auto colours = [&] {
        SDL_SetRenderTarget(t.renderer, picture);
        SDL_Surface *s = SDL_RenderReadPixels(t.renderer, nullptr);
        SDL_SetRenderTarget(t.renderer, nullptr);
        std::vector<Color> c;
        for (int i = 0; s && i < 256; ++i) {
            uint8_t a = 0;
            Color p;
            SDL_ReadSurfacePixel(s, i % 16, i / 16, &p.r, &p.g, &p.b, &a);
            c.push_back(p);
        }
        SDL_DestroySurface(s);
        return c;
    };
    const auto same = [](const Color &a, const Color &b) { return a.r == b.r && a.g == b.g && a.b == b.b; };

    // Before a palette, black, as the processor's expansion leaves it.
    CHECK(indexed.draw(frame, picture));
    std::vector<Color> c = colours();
    CHECK(c.size() == 256 && same(c[200], Color{}));

    std::vector<Color> palette;
    for (int i = 0; i < 256; ++i)
        palette.push_back(shade(i));
    indexed.setColors(palette.data(), 0, 256);
    // The target the renderer had is put back.
    SDL_SetRenderTarget(t.renderer, other);
    CHECK(indexed.draw(frame, picture));
    CHECK(SDL_GetRenderTarget(t.renderer) == other);
    SDL_SetRenderTarget(t.renderer, nullptr);
    c = colours();
    bool all = c.size() == 256;
    for (int i = 0; all && i < 256; ++i)
        all = same(c[static_cast<size_t>(i)], shade(i));
    CHECK(all);

    // A change to part of the palette is seen at the next draw; entries past 255 are ignored.
    const Color white[3] = {{255, 255, 255}, {255, 255, 255}, {255, 255, 255}};
    indexed.setColors(white, 5, 1);
    indexed.setColors(white, 254, 3);
    CHECK(indexed.draw(frame, picture));
    c = colours();
    CHECK(c.size() == 256 && same(c[5], white[0]) && same(c[4], shade(4)) && same(c[6], shade(6)) &&
          same(c[255], white[0]));

    // A frame of another size or format isn't drawn.
    Surface wide;
    wide.create(32, 16, PixelFormat::kCLUT8);
    CHECK(!indexed.draw(wide, picture));
    Surface rgba;
    rgba.create(16, 16, PixelFormat::kRGBA32);
    CHECK(!indexed.draw(rgba, picture));
    CHECK(!indexed.draw(frame, nullptr));
    SDL_DestroyTexture(other);
    SDL_DestroyTexture(picture);

    // The setting, off unless asked for.
    CHECK(!settings::display({}).paletteOnGpu);
    CHECK(settings::display({{settings::kPaletteOnGpu, "1"}}).paletteOnGpu);
}

void testPresentBlack() {
    Target t;
    SdlPresenter p;
    p.setPicture(4, 2);
    SDL_Texture *picture = t.picture(1);
    t.draw(p, picture);
    // None: the picture stays; one or more: each a cleared, presented frame, black.
    SdlPresenter::presentBlack(t.renderer, 0);
    SDL_FlushRenderer(t.renderer);
    CHECK(t.red(50, 50) >= 0);
    SdlPresenter::presentBlack(t.renderer, 2);
    SDL_FlushRenderer(t.renderer);
    CHECK(t.red(50, 50) == -1 && t.red(0, 0) == -1);
    SDL_DestroyTexture(picture);
}

static const test::Suite kSuite("common.unit.sdl_presenter",
                                {{"drawing", [](const std::filesystem::path &) { testDrawing(); }},
                                 {"mouse", [](const std::filesystem::path &) { testMouse(); }},
                                 {"toast", [](const std::filesystem::path &) { testToast(); }},
                                 {"post", [](const std::filesystem::path &) { testPost(); }},
                                 {"basic look", [](const std::filesystem::path &) { testBasicLook(); }},
                                 {"read picture", [](const std::filesystem::path &) { testReadPicture(); }},
                                 {"look preview", [](const std::filesystem::path &) { testLookPreview(); }},
                                 {"indexed picture", [](const std::filesystem::path &) { testIndexedPicture(); }},
                                 {"present black", [](const std::filesystem::path &) { testPresentBlack(); }},
                                 {"window size", [](const std::filesystem::path &) { testWindowSize(); }}});
