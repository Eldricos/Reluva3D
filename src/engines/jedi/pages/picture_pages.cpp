// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of pictures: textures, sprites, the cut scenes' and
// menus' pictures, palettes and fonts.

#include "common/events.h"
#include "engines/jedi/formats/bitmap.h"
#include "engines/jedi/formats/delta.h"
#include "engines/jedi/formats/font.h"
#include "engines/jedi/formats/palettes.h"
#include "engines/jedi/formats/sprite.h"
#include "engines/jedi/pages/describe.h"
#include "engines/jedi/pages/pages.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

namespace reluva::jedi {

namespace {

constexpr int kGap = 8;
constexpr int kAreaH = kViewerH - 14; // above the status line
constexpr Color kSeeThroughA = {56, 56, 66};
constexpr Color kSeeThroughB = {48, 48, 56};

/** The largest whole number of times a picture fits in an area. */
int scaleToFit(int w, int h, int areaW, int areaH) {
    return std::clamp(std::min(areaW / std::max(w, 1), areaH / std::max(h, 1)), 1, 8);
}

// Draws a picture with its top left corner at (x, y), each pixel `scale`
// times; colour 0 as squares, where it's see-through.
void drawPicture(Surface &s, const Picture &picture, const Palette &palette, bool seeThrough, bool flipped, int x,
                 int y, int scale) {
    for (int py = 0; py < picture.h; ++py)
        for (int px = 0; px < picture.w; ++px) {
            const uint8_t c = picture.at(flipped ? picture.w - 1 - px : px, py);
            const bool clear = seeThrough && c == 0;
            fillRect(s, x + px * scale, y + py * scale, scale, scale,
                     !clear                         ? colorOf(palette, c)
                     : ((px / 4 + py / 4) & 1) != 0 ? kSeeThroughA
                                                    : kSeeThroughB);
        }
}

/** The .bm files, in the palette of their own name or the first level's; P steps through the others. */
class TexturePage : public FilePage {
public:
    explicit TexturePage(const ViewerData &data) : FilePage(data, data.filesOf({"bm"})) {}

    const char *name() const override { return "Textures"; }
    const char *keys() const override { return "Left/Right, P: palette"; }

protected:
    Error load(const std::vector<uint8_t> &bytes) override {
        if (!_picked)
            _palette = data().paletteFor(file().name);
        return parseBitmap(bytes, _bitmap);
    }

    bool handleOther(uint32_t pressed) override {
        if (pressed != 'p')
            return false;
        step(_palette, data().palettes.size(), true);
        _picked = true;
        return true;
    }

    // The parts beside one another, on as many rows as they take.
    void drawFile(Surface &screen) override {
        int widest = 0;
        int tallest = 0;
        for (const Bitmap::Part &part : _bitmap.parts) {
            widest = std::max(widest, part.picture.w);
            tallest = std::max(tallest, part.picture.h);
        }
        int columns = 1;
        int scale = 1;
        const int count = int(_bitmap.parts.size());
        for (int c = 1; c <= count; ++c) {
            const int rows = (count + c - 1) / c;
            const int fits = scaleToFit(widest, tallest, (kViewerW - kGap) / c - kGap, (kAreaH - kGap) / rows - kGap);
            if (fits > scale) {
                scale = fits;
                columns = c;
            }
        }
        for (int i = 0; i < count; ++i) {
            const Bitmap::Part &part = _bitmap.parts[size_t(i)];
            drawPicture(screen, part.picture, data().palettes[_palette].second, part.seeThrough(), false,
                        kGap + i % columns * (widest * scale + kGap), kGap + i / columns * (tallest * scale + kGap),
                        scale);
        }
    }

    std::string more() const override { return ", in " + data().palettes[_palette].first; }

private:
    Bitmap _bitmap;
    size_t _palette = 0;
    bool _picked = false;
};

/** The .wax and .fme files: an action's frames seen from one side, about the foot of what they show. */
class SpritePage : public FilePage {
public:
    explicit SpritePage(const ViewerData &data) : FilePage(data, data.filesOf({"wax", "fme"})) {}

    const char *name() const override { return "Sprites"; }
    const char *keys() const override { return "Left/Right, A: action, Up/Down: side, P: palette"; }

protected:
    Error load(const std::vector<uint8_t> &bytes) override {
        if (!_picked)
            _palette = data().paletteFor(file().name);
        _action = 0;
        _side = 0;
        if (kindOf(file().name) == "wax")
            return parseSprite(bytes, _sprite);
        // As a sprite with nothing but the one frame.
        StillSprite still;
        if (Error err = parseStillSprite(bytes, still))
            return err;
        _sprite = {{{}}, {{0}}, {still.frame}, {std::move(still.cell)}};
        return Error::success();
    }

    bool handleOther(uint32_t pressed) override {
        if (pressed == 'a')
            step(_action, _sprite.actions.size(), true);
        else if (pressed == key::kUp || pressed == key::kDown)
            step(_side, Sprite::kViews, pressed == key::kUp);
        else if (pressed == 'p') {
            step(_palette, data().palettes.size(), true);
            _picked = true;
        } else
            return false;
        return true;
    }

    void drawFile(Surface &screen) override {
        const std::vector<int> &frames = _sprite.sequences[size_t(_sprite.actions[_action].views[_side])];
        // The room every frame takes about the foot, so they stand still.
        int left = 0;
        int top = 0;
        int right = 1;
        int bottom = 1;
        for (const int f : frames) {
            const SpriteFrame &frame = _sprite.frames[size_t(f)];
            const Picture &cell = _sprite.cells[size_t(frame.cell)];
            left = std::min(left, frame.x);
            top = std::min(top, frame.y);
            right = std::max(right, frame.x + cell.w);
            bottom = std::max(bottom, frame.y + cell.h);
        }
        const int w = right - left;
        const int h = bottom - top;
        const int count = int(frames.size());
        // As many as fit in a row, when they don't all fit on the page.
        int columns = std::clamp((kViewerW - kGap) / (w + kGap), 1, count);
        int scale = 1;
        for (int c = 1; c <= count; ++c) {
            const int fits =
                scaleToFit(w, h, (kViewerW - kGap) / c - kGap, (kAreaH - kGap) / ((count + c - 1) / c) - kGap);
            if (fits > scale) {
                scale = fits;
                columns = c;
            }
        }
        for (int i = 0; i < count; ++i) {
            const SpriteFrame &frame = _sprite.frames[size_t(frames[size_t(i)])];
            const int x = kGap + i % columns * (w * scale + kGap) - left * scale;
            const int y = kGap + i / columns * (h * scale + kGap) - top * scale;
            drawPicture(screen, _sprite.cells[size_t(frame.cell)], data().palettes[_palette].second, true,
                        frame.flipped, x + frame.x * scale, y + frame.y * scale, scale);
            // The foot, which the frame's place counts from.
            fillRect(screen, x - 3, y, 7, 1, {255, 80, 80});
            fillRect(screen, x, y - 3, 1, 7, {255, 80, 80});
        }
    }

    std::string more() const override {
        const std::string in = ", in " + data().palettes[_palette].first;
        if (kindOf(file().name) == "fme")
            return in;
        return ", action " + std::to_string(_action + 1) + ", side " + std::to_string(_side + 1) + " of 32, " +
               std::to_string(_sprite.actions[_action].rate) + " a second" + in;
    }

private:
    Sprite _sprite;
    size_t _action = 0;
    size_t _side = 0;
    size_t _palette = 0;
    bool _picked = false;
};

/** The cut scenes', briefings' and menus' pictures (DELT, ANIM), on the game's screen, in their archive's colours. */
class ScreenPage : public FilePage {
public:
    explicit ScreenPage(const ViewerData &data) : FilePage(data, data.filesOf({"delt", "anim"})) {}

    const char *name() const override { return "Screens"; }
    const char *keys() const override { return "Left/Right, Up/Down: picture, P: palette"; }

protected:
    Error load(const std::vector<uint8_t> &bytes) override {
        _pictures.assign(1, {});
        _picture = 0;
        if (Error err =
                kindOf(file().name) == "anim" ? parseAnimation(bytes, _pictures) : parseDelta(bytes, _pictures[0]))
            return err;
        if (_pictures.empty())
            return Error::fail("no pictures");
        // Its archive's palettes, the one with its name first.
        _palettes.clear();
        for (const auto &entry : file().archive->entries())
            if (kindOf(entry.name) == "pltt")
                _palettes.push_back(entry.name);
        const std::string own = file().name.substr(0, file().name.rfind('.')) + ".PLTT";
        std::stable_partition(_palettes.begin(), _palettes.end(), [&](const std::string &p) { return p == own; });
        _palette = 0;
        return Error::success();
    }

    bool handleOther(uint32_t pressed) override {
        if (pressed == key::kUp || pressed == key::kDown)
            step(_picture, _pictures.size(), pressed == key::kDown);
        else if (pressed == 'p')
            step(_palette, _palettes.size(), true);
        else
            return false;
        return true;
    }

    void drawFile(Surface &screen) override {
        const Delta &delta = _pictures[_picture];
        // The game's screen, or larger for a picture that goes past it.
        int w = 320;
        int h = 200;
        for (const Delta::Run &run : delta.runs) {
            w = std::max(w, run.x + int(run.count));
            h = std::max(h, run.y + 1);
        }
        std::vector<uint8_t> pixels(size_t(w) * size_t(h), 0);
        delta.draw(pixels, w, h);
        const Palette palette = colors();
        const int scale = scaleToFit(w, h, kViewerW, kAreaH);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
                fillRect(screen, x * scale, y * scale, scale, scale,
                         colorOf(palette, pixels[size_t(y) * size_t(w) + size_t(x)]));
    }

    std::string more() const override {
        return ", picture " + std::to_string(_picture + 1) + ", in " +
               (_palettes.empty() ? data().palettes[data().paletteFor("")].first : _palettes[_palette]);
    }

private:
    // An archive without a palette has pictures for the game's own.
    Palette colors() const {
        Palette palette = data().palettes[data().paletteFor("")].second;
        std::vector<uint8_t> bytes;
        PartialPalette part;
        if (!_palettes.empty() && !file().archive->read(_palettes[_palette], bytes) &&
            !parsePartialPalette(bytes, part))
            for (size_t i = 0; i < part.colors.size(); ++i)
                palette.setColor(part.first + int(i), part.colors[i].r, part.colors[i].g, part.colors[i].b);
        return palette;
    }

    std::vector<Delta> _pictures;
    size_t _picture = 0;
    std::vector<std::string> _palettes; // the archive's
    size_t _palette = 0;
};

/** The .pal, PLTT and .cmp files: the colours, or each at every strength of light. */
class PalettePage : public FilePage {
public:
    explicit PalettePage(const ViewerData &data) : FilePage(data, data.filesOf({"pal", "cmp", "pltt"})) {}

    const char *name() const override { return "Palettes"; }
    const char *keys() const override { return "Left/Right"; }

protected:
    Error load(const std::vector<uint8_t> &bytes) override {
        _isMap = kindOf(file().name) == "cmp";
        if (_isMap) {
            _palette = data().palettes[data().paletteFor(file().name)].second;
            return parseColormap(bytes, _map);
        }
        if (kindOf(file().name) == "pal")
            return parsePalette(bytes, _palette);
        PartialPalette part;
        if (Error err = parsePartialPalette(bytes, part))
            return err;
        _palette = {};
        for (size_t i = 0; i < part.colors.size(); ++i)
            _palette.setColor(part.first + int(i), part.colors[i].r, part.colors[i].g, part.colors[i].b);
        return Error::success();
    }

    void drawFile(Surface &screen) override {
        if (!_isMap) {
            constexpr int kSquare = 34;
            for (int i = 0; i < 256; ++i)
                fillRect(screen, kGap + i % 16 * (kSquare + 2), kGap + i / 16 * (kSquare + 2), kSquare, kSquare,
                         colorOf(_palette, i));
            return;
        }
        // A row for each strength of light, the brightest at the top, then
        // how much the player's own light adds by distance.
        constexpr int kColumn = 3;
        constexpr int kRow = 14;
        for (int level = 0; level < Colormap::kLevels; ++level)
            for (int c = 0; c < 256; ++c)
                fillRect(screen, kGap + c * kColumn, kGap + (Colormap::kLevels - 1 - level) * kRow, kColumn, kRow,
                         colorOf(_palette, _map.shades[size_t(level) * 256 + size_t(c)]));
        const int base = kAreaH - kGap;
        for (int i = 0; i < Colormap::kFalloff; ++i) {
            const int light = (Colormap::kLevels - 1 - std::min<int>(_map.falloff[size_t(i)], 31)) * 3;
            fillRect(screen, kGap + i * 6, base - light, 5, light + 1, {240, 220, 140});
        }
    }

private:
    bool _isMap = false;
    Palette _palette;
    Colormap _map;
};

/** The .fnt and FONT files: every character, sixteen to a row. */
class FontPage : public FilePage {
public:
    explicit FontPage(const ViewerData &data) : FilePage(data, data.filesOf({"fnt", "font"})) {}

    const char *name() const override { return "Fonts"; }
    const char *keys() const override { return "Left/Right"; }

protected:
    Error load(const std::vector<uint8_t> &bytes) override {
        _isMenus = kindOf(file().name) == "font";
        return _isMenus ? parseMenuFont(bytes, _font) : parseFont(bytes, _font);
    }

    void drawFile(Surface &screen) override {
        constexpr int kColumns = 16;
        int widest = 1;
        for (const Font::Glyph &glyph : _font.glyphs)
            widest = std::max(widest, glyph.w);
        const int rows = (int(_font.glyphs.size()) + kColumns - 1) / kColumns;
        const int scale = scaleToFit(widest, _font.height, kViewerW / kColumns - kGap, (kAreaH - kGap) / rows - kGap);
        const Palette &palette = data().palettes[data().paletteFor("")].second;
        for (int i = 0; i < int(_font.glyphs.size()); ++i) {
            const Font::Glyph &glyph = _font.glyphs[size_t(i)];
            const int left = kGap + i % kColumns * (widest * scale + kGap);
            const int top = kGap + i / kColumns * (_font.height * scale + kGap);
            fillRect(screen, left, top, glyph.w * scale, _font.height * scale, kSeeThroughB);
            for (int y = 0; y < _font.height; ++y)
                for (int x = 0; x < glyph.w; ++x)
                    if (const uint8_t c = glyph.pixels[size_t(y) * size_t(glyph.w) + size_t(x)])
                        fillRect(screen, left + x * scale, top + y * scale, scale, scale,
                                 _isMenus ? Color{230, 230, 230} : colorOf(palette, c));
        }
    }

private:
    Font _font;
    bool _isMenus = false;
};

} // namespace

std::unique_ptr<Page> makeTexturePage(const ViewerData &data) {
    return std::make_unique<TexturePage>(data);
}
std::unique_ptr<Page> makeSpritePage(const ViewerData &data) {
    return std::make_unique<SpritePage>(data);
}
std::unique_ptr<Page> makeScreenPage(const ViewerData &data) {
    return std::make_unique<ScreenPage>(data);
}
std::unique_ptr<Page> makePalettePage(const ViewerData &data) {
    return std::make_unique<PalettePage>(data);
}
std::unique_ptr<Page> makeFontPage(const ViewerData &data) {
    return std::make_unique<FontPage>(data);
}

} // namespace reluva::jedi
