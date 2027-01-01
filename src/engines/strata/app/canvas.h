// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/strata/content/palette.h"
#include "engines/strata/content/textures.h"
#include "engines/strata/render/renderer.h"
#include "graphics/truetype.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace reluva::strata {

/** A colour with how opaque it is (0 none, 255 all). */
struct Rgba {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;
};

/** The brightest of Canvas::picture's brightnesses. */
constexpr int kMaxBrightness = 4;

/**
 * Drawing on the RGBA32 screen: the game's 8-bit picture scaled up through
 * the palette, and over it blended boxes, lines, text in Liberation Sans,
 * and sprites. Everything is clipped to the screen.
 */
class Canvas {
public:
    /** Loads the fonts; fails if the built-in ones can't be. */
    Error init();
    /** The screen being drawn on, until the next target(). */
    void target(Surface &surface) { _s = &surface; }
    Surface &surface() { return *_s; }
    int width() const { return _s->w; }
    int height() const { return _s->h; }

    void fill(int x, int y, int w, int h, Rgba c);
    void frame(int x, int y, int w, int h, Rgba c, int thickness = 1);
    void line(float x0, float y0, float x1, float y1, Rgba c);
    /** A filled circle, or its outline. */
    void disc(float cx, float cy, float r, Rgba c, bool outline = false);
    /** Text with its line's top at (x, y), in `size` pixels; returns the x after it. */
    int text(int x, int y, std::string_view s, float size, Rgba c, bool bold = false);
    /** Text centred on x. */
    void centred(int x, int y, std::string_view s, float size, Rgba c, bool bold = false);
    /** Text with a dark shadow, to read over the view. */
    int shadowed(int x, int y, std::string_view s, float size, Rgba c, bool bold = false);
    int textWidth(std::string_view s, float size, bool bold = false);
    int lineHeight(float size) const;
    /** Text broken into lines no wider than `w`. */
    std::vector<std::string> wrap(std::string_view s, float size, int w, bool bold = false);

    /**
     * The 8-bit `frame` through `palette`, its every pixel `scale` screen
     * pixels square, at (x, y); mixed `tint.a`/255 towards the tint's colour.
     * @param brightness 0 to kMaxBrightness: the palette's colours raised by
     *     a gamma curve, the darker the more, black and white left as they are
     */
    void picture(const Frame &frame, const Palette &palette, int x, int y, int scale, Rgba tint = {0, 0, 0, 0},
                 int brightness = 0);
    /** A sprite frame, at `scale` screen pixels a texel, its origin at (x, y), lit to `level` (0-31). */
    void sprite(const SpriteFrame &f, const Palette &palette, int x, int y, float scale, int level = kLightLevels - 1);
    /**
     * A picture with its top-left corner at (x, y), each of its pixels
     * `scale` screen pixels square, over what's there `opacity` (0-255)
     * and by its own alpha; only within the box clipX, clipY, clipW, clipH.
     */
    void image(const image::Image &img, float x, float y, float scale, int opacity, int clipX, int clipY, int clipW,
               int clipH);
    /** A texture's first frame (at `tick`, for an animated one) fitted into a box, its sides kept in proportion. */
    void texture(const Texture &t, const Palette &palette, int x, int y, int w, int h, uint32_t tick = 0);

private:
    Surface *_s = nullptr;
    ttf::Font _regular;
    ttf::Font _bold;
};

} // namespace reluva::strata
