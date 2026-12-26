// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The viewer's pages of pictures: the textures, the sprite tables' sprites,
// and the fonts made of them.

#include "common/events.h"
#include "common/text.h"
#include "engines/stlegacy/pages/pages.h"
#include "image/dds.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>

namespace reluva::stlegacy {

namespace {

constexpr Color kBackground = {32, 34, 44};
constexpr Color kText = {220, 220, 220};
constexpr Color kOutline = {255, 220, 60};
constexpr int kGap = 8;

namespace dds = image::dds;

// A DDS file's pixel format, as its header gives it.
std::string formatName(const dds::PixelFormat &f) {
    if (f.flags & dds::PixelFormat::kFourCC) {
        std::string s;
        for (int i = 0; i < 4; ++i)
            s += char((f.fourCC >> (8 * i)) & 0xff);
        return s;
    }
    std::string s = f.flags & dds::PixelFormat::kLuminance ? "L" : f.flags & dds::PixelFormat::kRgb ? "RGB" : "A";
    if ((f.flags & dds::PixelFormat::kAlphaPixels) && !(f.flags & dds::PixelFormat::kAlpha))
        s += "A";
    return s + " " + std::to_string(f.bits) + "-bit";
}

const char *kindName(dds::Kind k) {
    return k == dds::Kind::kCube ? "cube" : k == dds::Kind::kVolume ? "volume" : "2D";
}

// A rectangle of a picture, scaled, blended by its alpha.
void drawRegion(Surface &s, const image::Image &img, int sx, int sy, int sw, int sh, int x, int y, float scale) {
    sx = std::clamp(sx, 0, img.w);
    sy = std::clamp(sy, 0, img.h);
    sw = std::min(sw, img.w - sx);
    sh = std::min(sh, img.h - sy);
    if (sw <= 0 || sh <= 0)
        return;
    image::Image part;
    part.w = sw;
    part.h = sh;
    part.rgba.resize(size_t(sw) * size_t(sh) * 4);
    for (int row = 0; row < sh; ++row)
        std::copy_n(img.pixel(sx, sy + row), size_t(sw) * 4, part.pixel(0, row));
    drawScaled(s, part, x, y, scale, true);
}

/**
 * Every picture file: DDS (2D, cube and volume, each face and level), TGA
 * and BMP. M steps through the levels, F through a cube's faces or a
 * volume's slices, A between the alpha blended over a checkerboard, the
 * colours alone, and the alpha alone.
 */
class TexturePage : public ListPage {
public:
    explicit TexturePage(const ViewerData &data) : _data(data) {
        for (const std::string &f : data.files.files())
            for (const char *ext : {".dds", ".tga", ".bmp", ".jpg", ".png"})
                if (text::hasSuffixIgnoreCase(f, ext))
                    _files.push_back(f);
    }

    const char *name() const override { return "Textures"; }
    size_t count() const override { return _files.size(); }
    const char *keys() const override { return "Left/Right, M: level, F: face or slice, A: alpha"; }

    bool handleKey(uint32_t pressed) override {
        if (stepKey(pressed))
            return true;
        load();
        if (pressed == 'm')
            _level = _tex.levels ? (_level + 1) % _tex.levels : 0;
        else if (pressed == 'f') {
            const uint32_t n = _tex.kind == dds::Kind::kVolume ? _tex.depth : _tex.faces();
            _face = n ? (_face + 1) % n : 0;
        } else if (pressed == 'a')
            _alpha = (_alpha + 1) % 3;
        else
            return false;
        _decoded = false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        const std::string &path = _files[_index];
        std::string line = place(path);
        load();
        if (!_error.empty())
            return finish(screen, line + "  " + _error, false);
        const int boxW = kViewerW - 2 * kGap;
        const int boxH = kViewerH - kStatusH - 2 * kGap;
        const float scale = fitScale(_img.w, _img.h, boxW, boxH, 4);
        const int w = std::max(1, int(float(_img.w) * scale));
        const int h = std::max(1, int(float(_img.h) * scale));
        const int x = kGap + (boxW - w) / 2;
        const int y = kGap + (boxH - h) / 2;
        image::Image shownImg = _img;
        if (_alpha > 0)
            for (size_t i = 0; i < shownImg.rgba.size(); i += 4) {
                if (_alpha == 2)
                    shownImg.rgba[i] = shownImg.rgba[i + 1] = shownImg.rgba[i + 2] = shownImg.rgba[i + 3];
                shownImg.rgba[i + 3] = 255;
            }
        drawChecker(screen, x, y, w, h);
        drawScaled(screen, shownImg, x, y, scale, _alpha == 0);
        if (_isDds) {
            line += text::format("  DDS %s %s %ux%u", kindName(_tex.kind), formatName(_tex.format).c_str(), _tex.width,
                                 _tex.height);
            if (_tex.kind == dds::Kind::kVolume)
                line += text::format("x%u, slice %u", _tex.depth, _face + 1);
            else if (_tex.kind == dds::Kind::kCube)
                line += text::format(", %u faces, face %u", _tex.faces(), _face + 1);
            line += text::format(", %u levels, level %u (%dx%d)", _tex.levels, _level, _img.w, _img.h);
        } else {
            line += text::format("  %dx%d", _img.w, _img.h);
        }
        line += _alpha == 0 ? ", alpha blended" : _alpha == 1 ? ", colours" : ", alpha";
        finish(screen, line, true);
    }

private:
    void changed() override {
        _loaded = false;
        _level = 0;
        _face = 0;
    }

    void load() {
        if (!_loaded) {
            _loaded = true;
            _decoded = false;
            _bytes.clear();
            _tex = dds::Texture{};
            Error err = _data.files.read(_files[_index], _bytes);
            _isDds = !err && dds::isDds(_bytes);
            if (!err && _isDds)
                err = dds::read(_bytes, _tex);
            else if (!err)
                err = image::decode(_bytes, _img);
            _error = err ? err.message : "";
            if (!_isDds)
                _decoded = true;
        }
        if (_decoded || !_error.empty())
            return;
        _decoded = true;
        const bool volume = _tex.kind == dds::Kind::kVolume;
        std::vector<uint8_t> rgba;
        if (Error err = dds::decode(_bytes, _tex, volume ? 0 : _face, _level, rgba)) {
            _error = err.message;
            return;
        }
        const dds::Level &l = _tex.at(volume ? 0 : _face, _level);
        _img.w = int(l.width);
        _img.h = int(l.height);
        const size_t slice = size_t(_img.w) * size_t(_img.h) * 4;
        const size_t from = volume ? std::min<size_t>(_face, l.depth - 1) * slice : 0;
        _img.rgba.assign(rgba.begin() + std::ptrdiff_t(from), rgba.begin() + std::ptrdiff_t(from + slice));
    }

    const ViewerData &_data;
    std::vector<std::string> _files;
    bool _loaded = false;
    bool _decoded = false;
    bool _isDds = false;
    std::vector<uint8_t> _bytes;
    dds::Texture _tex;
    image::Image _img;
    std::string _error;
    uint32_t _level = 0;
    uint32_t _face = 0;
    int _alpha = 0;
};

// A sprite's rectangle in its texture's pixels: its numbers are in the
// reference size in force, the texture's own size when none was set
// (docs/engines/stlegacy/formats/spr.md).
void spriteRect(const Sprite &s, const image::Image &tex, float &x, float &y, float &w, float &h) {
    const float sx = s.referenceWidth > 0 ? float(tex.w) / float(s.referenceWidth) : 1;
    const float sy = s.referenceHeight > 0 ? float(tex.h) / float(s.referenceHeight) : 1;
    x = float(s.u) * sx;
    y = float(s.v) * sy;
    w = float(s.width) * sx;
    h = float(s.height) * sy;
}

/**
 * Every sprite of every sprite table: its texture, the sprite's rectangle
 * outlined on it, and the rectangle alone, larger.
 */
class SpritePage : public ListPage {
public:
    explicit SpritePage(const ViewerData &data) : _data(data), _textures(data.files, 0) {
        for (size_t t = 0; t < data.tables.size(); ++t)
            for (size_t s = 0; s < data.tables[t].table.sprites.size(); ++s)
                _items.emplace_back(t, s);
    }

    const char *name() const override { return "Sprites"; }
    size_t count() const override { return _items.size(); }
    const char *keys() const override { return "Left/Right, T: next table"; }

    bool handleKey(uint32_t pressed) override {
        if (stepKey(pressed))
            return true;
        if (pressed != 't')
            return false;
        const size_t table = _items[_index].first;
        size_t i = _index;
        while (i < _items.size() && _items[i].first == table)
            ++i;
        select(i < _items.size() ? i : 0);
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        const auto [t, si] = _items[_index];
        const ViewerTable &table = _data.tables[t];
        const Sprite &s = table.table.sprites[si];
        std::string line = place(table.path + ": " + s.name) +
                           text::format("  %s (%d,%d %dx%d", s.texture.c_str(), s.u, s.v, s.width, s.height);
        if (s.referenceWidth || s.referenceHeight)
            line += text::format(" of %dx%d", s.referenceWidth, s.referenceHeight);
        line += "), " + s.material;
        if (!s.animations.empty())
            line += text::format(", %zu animations", s.animations.size());
        if (!s.effect.empty())
            line += ", effect " + s.effect;
        const image::Image *tex = _textures.find(s.texture);
        if (!tex)
            return finish(screen, line + "  texture not found or not read: the program drops the sprite", false);
        // The texture on the left, the sprite on the right.
        const int leftW = kViewerW * 3 / 5;
        const int boxH = kViewerH - kStatusH - 2 * kGap;
        const float scale = fitScale(tex->w, tex->h, leftW - 2 * kGap, boxH, 4);
        const int tw = std::max(1, int(float(tex->w) * scale));
        const int th = std::max(1, int(float(tex->h) * scale));
        drawChecker(screen, kGap, kGap, tw, th);
        drawScaled(screen, *tex, kGap, kGap, scale, true);
        float x = 0;
        float y = 0;
        float w = 0;
        float h = 0;
        spriteRect(s, *tex, x, y, w, h);
        frameRect(screen, kGap + int(x * scale) - 1, kGap + int(y * scale) - 1, std::max(1, int(w * scale)) + 2,
                  std::max(1, int(h * scale)) + 2, kOutline);
        const int rightX = leftW + kGap;
        const int rightW = kViewerW - rightX - kGap;
        if (w >= 1 && h >= 1) {
            const float big = fitScale(int(w), int(h), rightW, boxH / 2, 8);
            drawChecker(screen, rightX, kGap, int(w * big), int(h * big));
            drawRegion(screen, *tex, int(x), int(y), int(w), int(h), rightX, kGap, big);
        }
        int ty = kGap + boxH / 2 + kGap;
        for (const std::string &a : s.animations) {
            drawLabel(screen, rightX, ty, "@anim " + a, kText);
            ty += 12;
        }
        drawLabel(screen, rightX, ty,
                  text::format("its table: %zu sprites, %zu animations,", table.table.sprites.size(),
                               table.table.animations.size()),
                  kText);
        drawLabel(screen, rightX, ty + 12,
                  text::format("%zu sprite nodes, %zu emitters, %zu decals", table.table.nodes.size(),
                               table.table.emitters.size(), table.table.decals.size()),
                  kText);
        line += text::format("  texture %dx%d", tex->w, tex->h);
        finish(screen, line, true);
    }

private:
    const ViewerData &_data;
    std::vector<std::pair<size_t, size_t>> _items; // table, sprite
    TextureCache _textures;
};

/** A font of the sprite tables: its page sprite and the glyphs its two animations place. */
struct GameFont {
    size_t table = 0;
    const Sprite *page = nullptr;
    /** Each glyph's place and width, in the reference's pixels, character 32 on. */
    std::vector<std::array<float, 3>> glyphs;
};

// The font in a table: its sprite whose animations are an offset's and a
// width's, each key a character from 32 on, as the fonts' comments name
// them (docs/engines/stlegacy/formats/spr.md).
bool readFont(const SpriteTable &table, GameFont &out) {
    for (const Sprite &s : table.sprites) {
        const SpriteAnimation *place = nullptr;
        const SpriteAnimation *width = nullptr;
        for (const std::string &name : s.animations)
            for (const SpriteAnimation &a : table.animations)
                if (text::equalsIgnoreCase(a.name, name)) {
                    if (a.channel == SpriteChannel::kOffset)
                        place = &a;
                    else if (a.channel == SpriteChannel::kWidth)
                        width = &a;
                }
        if (!place || !width)
            continue;
        out.page = &s;
        out.glyphs.clear();
        for (size_t k = 0; k < place->keys.size() && k < width->keys.size(); ++k) {
            const std::vector<float> &p = place->keys[k].value;
            const std::vector<float> &w = width->keys[k].value;
            out.glyphs.push_back({p.size() > 0 ? p[0] : 0.0f, p.size() > 1 ? p[1] : 0.0f, w.empty() ? 0.0f : w[0]});
        }
        return true;
    }
    return false;
}

/**
 * The fonts (Font<name><size>.spr): the page they're cut from, every
 * character, and a line of text set in it, each glyph after the last by
 * its width.
 */
class FontPage : public ListPage {
public:
    explicit FontPage(const ViewerData &data) : _data(data), _textures(data.files, 0) {
        for (size_t t = 0; t < data.tables.size(); ++t) {
            GameFont f;
            f.table = t;
            if (text::equalsIgnoreCase(leafName(data.tables[t].path).substr(0, 4), "font") &&
                readFont(data.tables[t].table, f))
                _fonts.push_back(std::move(f));
        }
    }

    const char *name() const override { return "Fonts"; }
    size_t count() const override { return _fonts.size(); }
    const char *keys() const override { return "Left/Right, +/-: size"; }

    bool handleKey(uint32_t pressed) override {
        if (stepKey(pressed))
            return true;
        if (pressed == '+' || pressed == '=')
            _scale = std::min(4, _scale + 1);
        else if (pressed == '-')
            _scale = std::max(1, _scale - 1);
        else
            return false;
        return true;
    }

    void draw(Surface &screen) override {
        fillRect(screen, 0, 0, screen.w, screen.h, kBackground);
        const GameFont &f = _fonts[_index];
        const Sprite &page = *f.page;
        std::string line =
            place(_data.tables[f.table].path) +
            text::format("  page %s, %zu characters, %d high", page.texture.c_str(), f.glyphs.size(), page.height);
        const image::Image *tex = _textures.find(page.texture);
        if (!tex)
            return finish(screen, line + "  its page isn't found or read", false);
        const float sx = page.referenceWidth > 0 ? float(tex->w) / float(page.referenceWidth) : 1;
        const float sy = page.referenceHeight > 0 ? float(tex->h) / float(page.referenceHeight) : 1;
        drawChecker(screen, kGap, kGap, tex->w, tex->h);
        drawScaled(screen, *tex, kGap, kGap, 1, true);
        int y = kGap + tex->h + kGap;
        const auto setLine = [&](std::string_view chars, int scale) {
            int x = kGap;
            for (const char c : chars) {
                const int k = int(uint8_t(c)) - 32;
                if (k < 0 || k >= int(f.glyphs.size()))
                    continue;
                const auto &[u, v, w] = f.glyphs[size_t(k)];
                drawRegion(screen, *tex, int(u * sx), int(v * sy), int(w * sx), int(float(page.height) * sy), x, y,
                           float(scale));
                x += int(w * sx) * scale;
            }
            y += int(float(page.height) * sy) * scale + 4;
        };
        // Every character, 32 a row, then a made-up line.
        std::string all;
        for (int c = 32; c < 32 + int(f.glyphs.size()); ++c) {
            all += char(c);
            if (all.size() == 32) {
                setLine(all, _scale);
                all.clear();
            }
        }
        if (!all.empty())
            setLine(all, _scale);
        setLine("Sphinx of black quartz, judge my vow: 0123456789.", _scale);
        finish(screen, line + text::format("  texture %dx%d, shown at %dx", tex->w, tex->h, _scale), true);
    }

private:
    const ViewerData &_data;
    std::vector<GameFont> _fonts;
    TextureCache _textures;
    int _scale = 1;
};

} // namespace

std::unique_ptr<Page> makeTexturePage(const ViewerData &data) {
    return std::make_unique<TexturePage>(data);
}

std::unique_ptr<Page> makeSpritePage(const ViewerData &data) {
    return std::make_unique<SpritePage>(data);
}

std::unique_ptr<Page> makeFontPage(const ViewerData &data) {
    return std::make_unique<FontPage>(data);
}

} // namespace reluva::stlegacy
