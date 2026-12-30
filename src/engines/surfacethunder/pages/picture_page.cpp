// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of pictures: the .mgp backgrounds, the .mgs sprites
// frame by frame, and the .mgFont fonts with text set in them.

#include "common/events.h"
#include "engines/surfacethunder/formats/picture.h"
#include "engines/surfacethunder/formats/sprite.h"
#include "engines/surfacethunder/pages/pages.h"
#include "graphics/font.h"

#include <algorithm>
#include <string>

namespace reluva::surfacethunder {

namespace {

constexpr int kGap = 8;
constexpr int kStatusH = 14;

// A checkerboard, so what's see-through shows as such.
void drawChecks(Surface &s, int x, int y, int w, int h) {
    for (int py = 0; py < h; py += 8)
        for (int px = 0; px < w; px += 8) {
            const uint8_t v = ((px ^ py) & 8) ? 90 : 60;
            fillRect(s, x + px, y + py, std::min(8, w - px), std::min(8, h - py), {v, v, v});
        }
}

// The image `scale` times as big, each pixel a square.
image::Image scaled(const image::Image &src, int scale) {
    if (scale == 1)
        return src;
    image::Image out;
    out.w = src.w * scale;
    out.h = src.h * scale;
    out.rgba.resize(size_t(out.w) * out.h * 4);
    for (int y = 0; y < out.h; ++y)
        for (int x = 0; x < out.w; ++x)
            std::copy_n(src.pixel(x / scale, y / scale), 4, out.pixel(x, y));
    return out;
}

// The largest whole scale, up to `most`, at which w x h fits in the page.
int fitScale(int w, int h, int most) {
    int scale = most;
    while (scale > 1 && (w * scale > kViewerW - 2 * kGap || h * scale > kViewerH - kStatusH - 2 * kGap))
        --scale;
    return scale;
}

void drawCentred(Surface &screen, const image::Image &img) {
    const int x = (kViewerW - img.w) / 2;
    const int y = (kViewerH - kStatusH - img.h) / 2;
    drawChecks(screen, x, y, img.w, img.h);
    image::blit(screen, img, x, y);
}

/** The .mgp pictures, each at the largest whole size that fits. */
class PicturePage : public Page {
public:
    explicit PicturePage(const ViewerData &data) : _files(data.filesEnding({".mgp"})) {}

    const char *name() const override { return "Pictures"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right"; }
    bool handleKey(uint32_t pressed) override { return stepIndex(pressed, _files.size(), _index); }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, {24, 32, 48});
        const FileRef &file = _files[_index];
        std::string line = itemLine(_index, _files.size(), file);
        std::vector<uint8_t> bytes;
        Picture pic;
        if (Error err = file.read(bytes); err || (err = parsePicture(bytes, pic))) {
            drawStatus(screen, line + "  " + err.message);
            return;
        }
        drawCentred(screen, scaled(pictureToImage(pic), fitScale(pic.w, pic.h, 4)));
        line +=
            "  " + std::to_string(pic.w) + " x " + std::to_string(pic.h) + (pic.alpha.empty() ? "" : ", with alpha");
        drawStatus(screen, line);
    }

private:
    std::vector<FileRef> _files;
    size_t _index = 0;
};

/** The .mgs sprites: Left/Right the sprite, Up/Down its frames. */
class SpritePage : public Page {
public:
    explicit SpritePage(const ViewerData &data) : _files(data.filesEnding({".mgs"})) {}

    const char *name() const override { return "Sprites"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right: sprite, Up/Down: frame"; }

    bool handleKey(uint32_t pressed) override {
        if (stepIndex(pressed, _files.size(), _index)) {
            _frame = 0;
            return true;
        }
        if (pressed == key::kDown)
            ++_frame;
        else if (pressed == key::kUp)
            _frame = _frame > 0 ? _frame - 1 : 0;
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, {24, 32, 48});
        const FileRef &file = _files[_index];
        std::string line = itemLine(_index, _files.size(), file);
        std::vector<uint8_t> bytes;
        Sprite sprite;
        if (Error err = file.read(bytes); err || (err = parseSprite(bytes, sprite))) {
            drawStatus(screen, line + "  " + err.message);
            return;
        }
        if (sprite.frames.empty()) {
            drawStatus(screen, line + "  no frames");
            return;
        }
        _frame = std::min(_frame, sprite.frames.size() - 1);
        drawCentred(screen, scaled(spriteFrameToImage(sprite, _frame), fitScale(sprite.w, sprite.h, 4)));
        line += "  " + std::to_string(sprite.w) + " x " + std::to_string(sprite.h) + ", frame " +
                std::to_string(_frame + 1) + " of " + std::to_string(sprite.frames.size()) +
                ((sprite.flags & 0x8) ? ", with alpha" : "");
        drawStatus(screen, line);
    }

private:
    std::vector<FileRef> _files;
    size_t _index = 0;
    size_t _frame = 0;
};

// Sets `text` in `font` at (x, y), as the game spaces it (0x441314): each
// glyph drawn at the pen and its offset, the pen moved on by its advance.
void drawFontText(Surface &s, const Font &font, const std::vector<image::Image> &glyphs, int x, int y,
                  std::string_view text, int scale) {
    for (char ch : text) {
        const unsigned c = uint8_t(ch);
        if (c < font.first || c > font.last)
            continue;
        const size_t i = c - font.first;
        image::blit(s, glyphs[i], x + font.glyphs[i].offset * scale, y);
        x += font.glyphs[i].advance * scale;
    }
}

/** The .mgFont fonts: every glyph, and sample text set in it. */
class FontPage : public Page {
public:
    explicit FontPage(const ViewerData &data) : _files(data.filesEnding({".mgfont"})) {}

    const char *name() const override { return "Fonts"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right, +/-: size"; }

    bool handleKey(uint32_t pressed) override {
        if (stepIndex(pressed, _files.size(), _index))
            return true;
        if (pressed == '+' || pressed == '=')
            _scale = std::min(3, _scale + 1);
        else if (pressed == '-')
            _scale = std::max(1, _scale - 1);
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, {24, 32, 48});
        const FileRef &file = _files[_index];
        std::string line = itemLine(_index, _files.size(), file);
        std::vector<uint8_t> bytes;
        Font font;
        if (Error err = file.read(bytes); err || (err = parseFont(bytes, font))) {
            drawStatus(screen, line + "  " + err.message);
            return;
        }
        std::vector<image::Image> glyphs;
        for (size_t i = 0; i < font.sprite.frames.size(); ++i)
            glyphs.push_back(scaled(spriteFrameToImage(font.sprite, i), _scale));

        // Every glyph in a grid, then sample lines.
        const int cellW = (font.sprite.w + 4) * _scale;
        const int cellH = (font.sprite.h + 4) * _scale;
        const int perRow = std::max(1, (kViewerW - 2 * kGap) / cellW);
        int y = kGap;
        for (size_t i = 0; i < glyphs.size(); ++i) {
            const int col = int(i % size_t(perRow));
            y = kGap + int(i / size_t(perRow)) * cellH;
            if (y + cellH > kViewerH / 2)
                break;
            image::blit(screen, glyphs[i], kGap + col * cellW, y);
        }
        y = kViewerH / 2 + kGap;
        for (const char *sample : {"THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG",
                                   "The quick brown fox jumps over the lazy dog.", "0123456789 !?.,:;()-+%"}) {
            if (y + font.sprite.h * _scale > kViewerH - kStatusH)
                break;
            drawFontText(screen, font, glyphs, kGap, y, sample, _scale);
            y += (font.sprite.h + 4) * _scale;
        }
        line += "  characters " + std::to_string(font.first) + "-" + std::to_string(font.last) + ", " +
                std::to_string(font.height) + " high, glyphs " + std::to_string(font.sprite.w) + " x " +
                std::to_string(font.sprite.h);
        drawStatus(screen, line);
    }

private:
    std::vector<FileRef> _files;
    size_t _index = 0;
    int _scale = 1;
};

} // namespace

std::unique_ptr<Page> makePicturePage(const ViewerData &data) {
    return std::make_unique<PicturePage>(data);
}
std::unique_ptr<Page> makeSpritePage(const ViewerData &data) {
    return std::make_unique<SpritePage>(data);
}
std::unique_ptr<Page> makeFontPage(const ViewerData &data) {
    return std::make_unique<FontPage>(data);
}

} // namespace reluva::surfacethunder
