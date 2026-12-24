// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of pictures: the front end's, flight's, and the fonts.

#include "common/events.h"
#include "common/fs.h"
#include "common/stream.h"
#include "engines/xwing/formats/pictures.h"
#include "engines/xwing/pages/pages.h"
#include "graphics/font.h"
#include "graphics/palette.h"
#include "image/bmp.h"
#include "image/image.h"
#include "video/flic.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>

namespace reluva::xwing {

namespace {

constexpr Color kText = {230, 230, 230};
constexpr Color kDim = {150, 200, 255};

image::Image toImage(const Surface &pixels, const Palette &palette) {
    const std::array<Color, 256> colours = palette.colors();
    image::Image img;
    img.w = pixels.w;
    img.h = pixels.h;
    img.rgba.resize(size_t(img.w) * size_t(img.h) * 4);
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x) {
            const Color c = colours[pixels.row(y)[x]];
            uint8_t *p = img.pixel(x, y);
            p[0] = c.r;
            p[1] = c.g;
            p[2] = c.b;
            p[3] = 255;
        }
    return img;
}

/** The front end's pictures and its few animations, where they go on its screen; Up and Down step through frames. */
class PicturePage : public FilePage {
public:
    explicit PicturePage(const ViewerData &data) : FilePage(data, {".cbm", ".bmp", ".flc"}) {}
    const char *name() const override { return "Pictures"; }
    const char *keys() const override { return "Up/Down: frame"; }

protected:
    Error load(const GameFile &file) override {
        _frames.clear();
        _frame = 0;
        std::vector<uint8_t> data;
        if (!readFile(file.path, data))
            return Error::fail("can't be read");
        if (fs::toLower(file.name).ends_with(".cbm"))
            return parseCbm(data, _frames);
        if (fs::toLower(file.name).ends_with(".bmp")) {
            image::Bitmap bitmap;
            if (Error err = image::decodeBmp(data, bitmap))
                return err;
            if (!bitmap.indexed())
                return Error::fail("not a bitmap with a palette");
            _frames.push_back({toImage(bitmap.surface, bitmap.palette), 0, 0});
            return Error::success();
        }
        flic::Decoder flic;
        if (!flic.load(std::make_unique<MemoryReadStream>(data)))
            return Error::fail("not an animation");
        while (!flic.endOfVideo() && flic.decodeNextFrame()) {
            Palette palette;
            for (int i = 0; i < 256; ++i) {
                const uint8_t *c = flic.palette() + i * 3;
                palette.setColor(i, c[0], c[1], c[2]);
            }
            _frames.push_back({toImage(flic.surface(), palette), 0, 0});
        }
        return Error::success();
    }

    bool handleOther(uint32_t pressed) override {
        const size_t n = _frames.size();
        if (n < 2 || (pressed != key::kUp && pressed != key::kDown))
            return false;
        _frame = (_frame + (pressed == key::kDown ? 1 : n - 1)) % n;
        return true;
    }

    std::string drawFile(Surface &screen) override {
        if (_frames.empty())
            return "no frames";
        const CbmFrame &f = _frames[_frame];
        const int x = (kViewerW - kScreenW) / 2;
        const int y = (kViewerH - 16 - kScreenH) / 2;
        fillChecks(screen, x, y, kScreenW, kScreenH);
        image::blit(screen, f.picture, x + f.left, y + f.top);
        return "frame " + std::to_string(_frame + 1) + "/" + std::to_string(_frames.size()) + ", " +
               std::to_string(f.picture.w) + "x" + std::to_string(f.picture.h) + " at " + std::to_string(f.left) +
               ", " + std::to_string(f.top);
    }

private:
    std::vector<CbmFrame> _frames;
    size_t _frame = 0;
};

/** Flight's pictures, a group at a time side by side; Up and Down step through groups. */
class ResourcePage : public FilePage {
public:
    explicit ResourcePage(const ViewerData &data) : FilePage(data, {".dat"}) {}
    const char *name() const override { return "Resources"; }
    const char *keys() const override { return "Up/Down: group"; }

protected:
    Error load(const GameFile &file) override {
        _starts.clear();
        _group = 0;
        std::vector<uint8_t> data;
        if (!readFile(file.path, data))
            return Error::fail("can't be read");
        if (Error err = parseDat(data, _pictures))
            return err;
        for (size_t i = 0; i < _pictures.size(); ++i)
            if (i == 0 || _pictures[i].group != _pictures[i - 1].group)
                _starts.push_back(i);
        return Error::success();
    }

    bool handleOther(uint32_t pressed) override {
        const size_t n = _starts.size();
        if (n < 2 || (pressed != key::kUp && pressed != key::kDown))
            return false;
        _group = (_group + (pressed == key::kDown ? 1 : n - 1)) % n;
        return true;
    }

    std::string drawFile(Surface &screen) override {
        constexpr int kGap = 6;
        constexpr int kLabel = 10;
        if (_starts.empty())
            return "no pictures";
        const size_t from = _starts[_group];
        const size_t to = _group + 1 < _starts.size() ? _starts[_group + 1] : _pictures.size();
        int x = kGap;
        int y = kGap;
        int tallest = 0;
        size_t shown = 0;
        for (size_t i = from; i < to; ++i) {
            const ResourcePicture &p = _pictures[i];
            if (x > kGap && x + p.picture.w > kViewerW) {
                x = kGap;
                y += tallest + kLabel + kGap;
                tallest = 0;
            }
            if (y > kGap && y + p.picture.h + kLabel > kViewerH - 16)
                break;
            fillChecks(screen, x, y, p.picture.w, p.picture.h);
            image::blit(screen, p.picture, x, y);
            font::drawText(screen, x, y + p.picture.h + 1, std::to_string(p.number), kDim);
            x += std::max(p.picture.w, 24) + kGap;
            tallest = std::max(tallest, p.picture.h);
            ++shown;
        }
        const ResourcePicture &first = _pictures[from];
        std::string line = "group " + std::to_string(first.group) + " (" + std::to_string(_group + 1) + "/" +
                           std::to_string(_starts.size()) + "), " + std::to_string(to - from) + " pictures";
        if (shown < to - from)
            line += ", the first " + std::to_string(shown) + " shown";
        return line + ", the first " + std::to_string(first.picture.w) + "x" + std::to_string(first.picture.h) +
               ", type " + std::to_string(first.type);
    }

private:
    std::vector<ResourcePicture> _pictures;
    std::vector<size_t> _starts; // each group's first
    size_t _group = 0;
};

/** The fonts: every glyph, and a line of text. */
class FontPage : public FilePage {
public:
    explicit FontPage(const ViewerData &data) : FilePage(data, {".abp", ".fnt"}) {}
    const char *name() const override { return "Fonts"; }
    const char *keys() const override { return "a file at a time"; }

protected:
    Error load(const GameFile &file) override {
        std::vector<uint8_t> data;
        if (!readFile(file.path, data))
            return Error::fail("can't be read");
        return fs::toLower(file.name).ends_with(".abp") ? parseAbp(data, _font) : parseFnt(data, _font);
    }

    bool handleOther(uint32_t) override { return false; }

    std::string drawFile(Surface &screen) override {
        constexpr int kColumns = 32;
        constexpr int kCell = 24;
        constexpr int kLeft = (kViewerW - kColumns * kCell) / 2;
        const int cellH = std::max(kCell, _font.height + 4);
        int glyphs = 0;
        for (int c = 0; c < 256; ++c) {
            const Font::Glyph &g = _font.glyphs[size_t(c)];
            if (g.w == 0)
                continue;
            ++glyphs;
            const int x = kLeft + c % kColumns * kCell;
            const int y = 8 + c / kColumns * cellH;
            fillRect(screen, x, y, g.w, g.h, {60, 60, 72});
            drawGameText(screen, _font, x, y, std::string(1, char(c)), kText);
        }
        int y = 8 + 8 * cellH + 16;
        for (const char *line : {"The Azzameen family's ship, the Otana: 0123456789",
                                 "ABCDEFGHIJKLMNOPQRSTUVWXYZ abcdefghijklmnopqrstuvwxyz"}) {
            drawGameText(screen, _font, kLeft, y, line, {255, 220, 90});
            y += _font.height + 8;
        }
        return std::to_string(glyphs) + " glyphs, " + std::to_string(_font.height) + " high";
    }

private:
    Font _font;
};

} // namespace

std::unique_ptr<Page> makePicturePage(const ViewerData &data) {
    return std::make_unique<PicturePage>(data);
}

std::unique_ptr<Page> makeResourcePage(const ViewerData &data) {
    return std::make_unique<ResourcePage>(data);
}

std::unique_ptr<Page> makeFontPage(const ViewerData &data) {
    return std::make_unique<FontPage>(data);
}

} // namespace reluva::xwing
