// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/hasbroclassic/formats/fonts.h"

#include "common/text.h"

#include <algorithm>
#include <cstdio>

namespace reluva::hasbroclassic {

Error readFontMap(std::string_view text, FontMap &out) {
    const std::vector<std::string> lines = text::split(text, '\n');
    FontMap map;
    map.letters.fill(-1);
    map.pictures = text::trim(lines[0]);
    if (map.pictures.empty())
        return Error::fail("the font names no file of letters");
    for (size_t i = 1; i < lines.size(); ++i) {
        const std::string line = text::trim(lines[i]);
        if (line.empty())
            continue;
        if (line[0] == 'd') { // done
            out = std::move(map);
            return Error::success();
        }
        int first = 0;
        int last = 0;
        int picture = 0;
        if (line[0] == 'r') { // a range of characters, from a first picture
            if (std::sscanf(line.c_str() + 1, "%d %d %d", &first, &last, &picture) != 3)
                return Error::fail("the font has a range that doesn't read: " + line);
        } else if (line[0] == 'v') { // one character
            if (std::sscanf(line.c_str() + 1, "%d %d", &first, &picture) != 2)
                return Error::fail("the font has a character that doesn't read: " + line);
            last = first;
        } else {
            return Error::fail("the font has a line that isn't known: " + line);
        }
        if (first < 0 || last > 255 || picture < 0)
            return Error::fail("the font has characters past 255: " + line);
        for (int c = first; c <= last; ++c)
            map.letters[size_t(c)] = picture + c - first;
    }
    return Error::fail("the font has no end");
}

Error Font::open(const FontMap &map, const PictureFile &file, const Palette &palette) {
    _letters.fill(-1);
    _pictures.clear();
    _height = 0;
    for (size_t c = 0; c < map.letters.size(); ++c) {
        // A range may run past the letters there are.
        if (map.letters[c] < 0 || size_t(map.letters[c]) >= file.pictures().size())
            continue;
        image::Image letter;
        if (Error e = file.decode(size_t(map.letters[c]), palette, letter))
            return e;
        _height = std::max(_height, letter.h);
        _letters[c] = int(_pictures.size());
        _pictures.push_back(std::move(letter));
    }
    return _pictures.empty() ? Error::fail("the font has no letters") : Error::success();
}

int Font::measure(std::string_view text) const {
    int w = 0;
    for (const char c : text)
        if (const int letter = _letters[uint8_t(c)]; letter >= 0)
            w += _pictures[size_t(letter)].w;
    return w;
}

void Font::draw(Surface &surface, int x, int y, std::string_view text, std::optional<Color> color) const {
    for (const char c : text) {
        const int letter = _letters[uint8_t(c)];
        if (letter < 0)
            continue;
        const image::Image &img = _pictures[size_t(letter)];
        if (!color) {
            image::blit(surface, img, x, y);
        } else {
            image::Image tinted = img;
            for (size_t i = 0; i + 3 < tinted.rgba.size(); i += 4) {
                tinted.rgba[i] = color->r;
                tinted.rgba[i + 1] = color->g;
                tinted.rgba[i + 2] = color->b;
            }
            image::blit(surface, tinted, x, y);
        }
        x += img.w;
    }
}

} // namespace reluva::hasbroclassic
