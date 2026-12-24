// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The Pictures page: every picture, the fonts' characters, and the palettes.

#include "engines/stacademy/formats/fonts.h"
#include "engines/stacademy/formats/palettes.h"
#include "engines/stacademy/pages/pages.h"
#include "image/pcx.h"

#include <algorithm>

namespace reluva::stacademy {

namespace {

class PicturePage : public Page {
public:
    PicturePage(Surface &screen, const GameFiles &files)
        : Page(screen, files, files.namesOf({".pcx", ".aaf", ".fon", ".pal"})) {}

    const char *name() const override { return "Pictures"; }

protected:
    Error load(const std::vector<uint8_t> &data, uint64_t nowMs) override {
        (void)nowMs;
        _picture = {};
        const std::string name = normalizeArchiveName(file());
        const std::string extension = name.substr(name.size() - 4);
        if (extension == ".pcx") {
            const Error e = image::decodePcx(data.data(), data.size(), _picture);
            _about = std::to_string(_picture.w) + "x" + std::to_string(_picture.h);
            return e;
        }
        if (extension == ".pal") {
            std::array<Color, 256> colors;
            if (Error e = readPalette(data.data(), data.size(), colors))
                return e;
            blank(16, 16);
            for (int i = 0; i < 256; ++i) {
                uint8_t *p = _picture.pixel(i % 16, i / 16);
                p[0] = colors[size_t(i)].r;
                p[1] = colors[size_t(i)].g;
                p[2] = colors[size_t(i)].b;
            }
            _about = "256 colours, from the top left";
            return Error::success();
        }
        Font font;
        if (Error e =
                extension == ".aaf" ? readAaf(data.data(), data.size(), font) : readFon(data.data(), data.size(), font))
            return e;
        drawFont(font);
        _about = std::to_string(font.glyphs.size()) + " characters, " + std::to_string(font.height) +
                 " high, gaps of " + std::to_string(font.gap) + " and " + std::to_string(font.lineGap) +
                 ", a space of " + std::to_string(font.spaceWidth);
        return Error::success();
    }

    void drawView() override { drawPicture(screen(), _picture); }
    std::vector<std::string> info() const override { return {_about}; }

private:
    void blank(int w, int h) {
        _picture.w = w;
        _picture.h = h;
        _picture.rgba.assign(size_t(w) * size_t(h) * 4, 0);
    }

    // The characters in rows of 32, each on its line's bottom.
    void drawFont(const Font &font) {
        int cellW = 1;
        for (const Glyph &g : font.glyphs)
            cellW = std::max(cellW, g.w + 1);
        const int across = std::clamp(kViewW / cellW, 1, 32);
        const int cellH = font.height + 2;
        blank(across * cellW, (int(font.glyphs.size()) + across - 1) / across * cellH);
        for (size_t i = 0; i < font.glyphs.size(); ++i) {
            const Glyph &g = font.glyphs[i];
            const int left = int(i) % across * cellW;
            const int top = int(i) / across * cellH + std::max(0, font.height - g.h);
            for (int y = 0; y < g.h && top + y < _picture.h; ++y)
                for (int x = 0; x < g.w; ++x)
                    std::fill_n(_picture.pixel(left + x, top + y), 3, g.coverage[size_t(y * g.w + x)]);
        }
    }

    image::Image _picture;
    std::string _about;
};

} // namespace

std::unique_ptr<Page> makePicturePage(Surface &screen, const GameFiles &files) {
    return std::make_unique<PicturePage>(screen, files);
}

} // namespace reluva::stacademy
