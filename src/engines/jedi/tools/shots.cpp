// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/jedi/tools/shots.h"

#include "common/stream.h"

#include <algorithm>
#include <cstdio>

namespace reluva::jedi {

void ShotSystem::setPalette(const Color *colors, int start, int count) {
    std::copy_n(colors, count, _palette.begin() + start);
}

void ShotSystem::updateScreen(const Surface &screen) {
    HeadlessSystem::updateScreen(screen);
    _screen = screen;
}

image::Image ShotSystem::picture(int x, int y) const {
    image::Image image;
    image.w = _screen.w;
    image.h = _screen.h;
    for (const uint8_t pixel : _screen.pixels) {
        const Color &c = _palette[pixel];
        image.rgba.insert(image.rgba.end(), {c.r, c.g, c.b, 255});
    }
    const Cursor &pointer = cursor();
    for (int row = 0; row < pointer.h && cursorVisible(); ++row)
        for (int column = 0; column < pointer.w; ++column)
            if (const uint8_t *from = pointer.pixel(column, row); from[3] && x + column < image.w && y + row < image.h)
                std::copy_n(from, 4, &image.rgba[(size_t(y + row) * size_t(image.w) + size_t(x + column)) * 4]);
    return image;
}

void ShotSystem::write(const std::filesystem::path &file, const image::Image &picture) {
    if (picture.w && !writeFile(file, image::encodePng(picture)))
        std::fprintf(stderr, "can't write %s\n", file.string().c_str());
}

} // namespace reluva::jedi
