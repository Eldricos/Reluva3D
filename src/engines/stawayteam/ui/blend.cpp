// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stawayteam/ui/blend.h"

#include <algorithm>

namespace reluva::stawayteam {

void blend16(uint8_t *pixel, const uint8_t *toward, int alpha) {
    // A quarter of the alpha is 64ths of the way green goes, half that 32nds
    // of red and blue, each rounded down (0x4b6e3f, 0x564d45).
    const int green = std::clamp(alpha, 0, 255) >> 2;
    const int redBlue = green >> 1;
    const auto step = [](int from, int to, int bits, int share, int of) {
        const int a = from >> (8 - bits);
        const int b = to >> (8 - bits);
        const int d = (b - a) * share;
        const int v = a + (d >= 0 ? d / of : -((-d + of - 1) / of));
        return uint8_t((v << (8 - bits)) | (v >> (2 * bits - 8)));
    };
    pixel[0] = step(pixel[0], toward[0], 5, redBlue, 32);
    pixel[1] = step(pixel[1], toward[1], 6, green, 64);
    pixel[2] = step(pixel[2], toward[2], 5, redBlue, 32);
}

void blit16(Surface &dst, const image::Image &img, int x, int y, int opacity) {
    // A picture's blended pixels go through the program's run drawers,
    // each a 16-bit blend by the pixel's alpha (0x44ff94, 0x45e140); its
    // drawing made see-through as a whole isn't traced.
    if (opacity != 255 || dst.format != PixelFormat::kRGBA32) {
        image::blit(dst, img, x, y, opacity);
        return;
    }
    for (int sy = std::max(0, -y); sy < img.h && y + sy < dst.h; ++sy) {
        uint8_t *row = dst.row(y + sy);
        for (int sx = std::max(0, -x); sx < img.w && x + sx < dst.w; ++sx) {
            const uint8_t *s = img.pixel(sx, sy);
            if (s[3] == 0)
                continue;
            uint8_t *d = row + (x + sx) * 4;
            if (s[3] == 255)
                std::copy(s, s + 3, d);
            else
                blend16(d, s, s[3]);
            d[3] = 255;
        }
    }
}

} // namespace reluva::stawayteam
