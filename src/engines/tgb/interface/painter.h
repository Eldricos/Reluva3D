// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"
#include "engines/tgb/formats/font.h"
#include "graphics/draw.h"
#include "image/image.h"

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

namespace reluva::tgb {

/** A colour, and how much it covers: 255 for all. */
struct Colour {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 255;
    bool operator==(const Colour &) const = default;
};

/** Where a picture is drawn, however it's turned: its first corner, and the ways along its top and down its left side. */
struct Quad {
    float x = 0;
    float y = 0;
    float acrossX = 0;
    float acrossY = 0;
    float downX = 0;
    float downY = 0;
};

/** The colours that a text can change to as it goes, by characters under a space. */
using TextColours = std::array<Colour, 10>;

/**
 * Draws on an RGBA32 surface what the program draws with the graphics card:
 * everything blended by its alpha, and kept inside a clip rectangle.
 */
class Painter {
public:
    explicit Painter(Surface &surface) : _surface(surface), _clip(0, 0, surface.w, surface.h) {}

    const Rect &clip() const { return _clip; }
    void setClip(const Rect &clip);

    void fill(const Rect &area, Colour colour);
    /** An outline a pixel thick, inside the area. */
    void frame(const Rect &area, Colour colour);
    /** A part of a picture, made to fill an area. */
    void picture(const image::Image &picture, const Rect &part, const Rect &area, uint8_t opacity = 255);
    /** A whole picture, made to fill an area. */
    void picture(const image::Image &picture, const Rect &area, uint8_t opacity = 255) {
        this->picture(picture, Rect(0, 0, picture.w, picture.h), area, opacity);
    }
    /** A part of a picture, turned and stretched to be `where` that says, each of its colours by a share of `tint`'s. */
    void quad(const image::Image &picture, const Rect &part, const Quad &where, Colour tint);
    /** A picture over and over at its own size, from the area's top left. */
    void tiles(const image::Image &picture, const Rect &area);
    /**
     * A line of text, its top left at (x, y). `colours`, if given, are for the
     * characters that change the colour. Gives where the next letter would go.
     */
    int text(const Font &font, int x, int y, std::string_view text, Colour colour,
             const TextColours *colours = nullptr);

private:
    void blend(int x, int y, Colour colour);

    Surface &_surface;
    Rect _clip;
};

/** How wide a text is, of any characters that change its colour none. */
int textWidth(const Font &font, std::string_view text);

/** How many characters of a text, from its start, are within a width. */
size_t charactersWithin(const Font &font, std::string_view text, int width);

/** Which of the text's colours a character changes to; -1 if it's none that does, 10 for one back to the first. */
int colourChange(char character);

/**
 * The parts of a picture that holds several, as the program's themes have
 * them: apart by lines of the colour that its top left pixel has.
 */
std::vector<Rect> pictureParts(const image::Image &picture);

} // namespace reluva::tgb
