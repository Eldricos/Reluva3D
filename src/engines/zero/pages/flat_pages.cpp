// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The data viewer's pages in 2D: Textures, Fonts and Text.

#include "engines/zero/pages/viewers.h"

#include "common/text.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdio>

namespace reluva::zero {

namespace {

constexpr Color kHeading{150, 200, 255};
constexpr Color kPlain{230, 230, 230};
constexpr Color kWrong{255, 120, 120};
constexpr int kTop = 4 + 3 * font::kLineHeight; // below two lines of text

void clear(Surface &screen) {
    for (size_t i = 0; i < screen.pixels.size(); i += 4) {
        constexpr std::array<uint8_t, 4> kBackground{16, 18, 24, 255};
        std::copy(kBackground.begin(), kBackground.end(), screen.pixels.begin() + std::ptrdiff_t(i));
    }
}

} // namespace

TexturePage::TexturePage(ViewerContext &ctx) : Page(ctx), _entries(entriesOf(tag("tex_"))) {
}

void TexturePage::activate() {
    use2D();
    show();
}

void TexturePage::show() {
    const CatalogEntry &entry = *_entries[_index];
    setTitle(entry.name);
    _image = 0;
    _level = 0;
    _part = 0;
    Error err = _ctx.catalog.load(entry, _loaded);
    if (!err)
        err = readTexture(_loaded.chunk(), _texture);
    _error = err.message;
    if (const TextureImage *best = err ? nullptr : bestImage(_texture))
        _image = size_t(best - _texture.images.data());
    draw();
}

void TexturePage::handleEvent(const Event &ev) {
    if (ev.type != EventType::kKeyDown)
        return;
    if (ev.key == 'a')
        _alpha = !_alpha;
    if (_error.empty()) {
        const TextureImage &image = _texture.images[_image];
        const size_t parts = image.kind == TextureKind::kVolume ? size_t(image.depth) : image.faces.size();
        if (ev.key == 'f') {
            _image = (_image + 1) % _texture.images.size();
            _level = 0;
            _part = 0;
        } else if (ev.key == 'n') {
            _part = (_part + 1) % parts;
        } else if (ev.key == 'd' && _level + 1 < image.faces[0].size()) {
            ++_level;
        } else if (ev.key == 'u' && _level > 0) {
            --_level;
        }
    }
    draw();
    Page::handleEvent(ev);
}

void TexturePage::draw() {
    clear(_ctx.screen);
    font::drawText(_ctx.screen, 4, 4, heading(*_entries[_index]), kHeading);
    std::string error = _error;
    if (error.empty()) {
        const TextureImage &image = _texture.images[_image];
        const bool volume = image.kind == TextureKind::kVolume;
        Surface pixels;
        const int slices = std::max(1, image.depth >> _level);
        const size_t face = volume ? 0 : _part;
        error = decodeTexture(image, face, _level, volume ? int(_part) % slices : 0, pixels).message;
        char text[160];
        std::snprintf(text, sizeof text, "%d x %d %s (%zu of %zu formats), mip level %zu of %zu%s%s", image.width,
                      image.height, formatName(image.format).c_str(), _image + 1, _texture.images.size(), _level + 1,
                      image.faces[0].size(),
                      volume                   ? ", slice "
                      : image.faces.size() > 1 ? ", face "
                                               : "",
                      volume || image.faces.size() > 1 ? std::to_string(_part + 1).c_str() : "");
        font::drawText(_ctx.screen, 4, 4 + font::kLineHeight, text, kPlain);
        if (error.empty())
            picture(pixels, kTop, _alpha);
    }
    font::drawText(_ctx.screen, 4, 4 + 2 * font::kLineHeight, error, kWrong);
}

FontPage::FontPage(ViewerContext &ctx) : Page(ctx), _entries(entriesOf(tag("font"))) {
}

void FontPage::activate() {
    use2D();
    show();
}

void FontPage::handleEvent(const Event &ev) {
    if (ev.type == EventType::kKeyDown && ev.key == 'p') {
        _showPictures = !_showPictures;
        show();
    }
    Page::handleEvent(ev);
}

void FontPage::show() {
    const CatalogEntry &entry = *_entries[_index];
    Surface &screen = _ctx.screen;
    setTitle(entry.name);
    clear(screen);
    font::drawText(screen, 4, 4, heading(entry), kHeading);
    LoadedChunk loaded;
    Font read;
    std::vector<Surface> pages;
    Error err = _ctx.catalog.load(entry, loaded);
    if (!err)
        err = readFont(loaded.chunk(), read);
    for (const Texture &page : read.pages)
        if (const TextureImage *image = bestImage(page); image && !err)
            err = decodeTexture(*image, 0, 0, 0, pages.emplace_back());
    if (err || pages.size() != read.pages.size()) {
        font::drawText(screen, 4, 4 + font::kLineHeight, err ? err.message : "a picture that can't be read", kWrong);
        return;
    }
    font::drawText(screen, 4, 4 + font::kLineHeight,
                   std::to_string(read.glyphs.size()) + " characters, " + std::to_string(read.lineHeight) +
                       " pixels a line, " + std::to_string(pages.size()) + " pictures (P)",
                   kPlain);
    int x = 4;
    int y = kTop;
    if (_showPictures) {
        for (const Surface &page : pages) {
            for (int row = 0; row < page.h && y + row < screen.h; ++row)
                for (int col = 0; col < page.w && x + col < screen.w; ++col) {
                    const uint8_t *from = page.row(row) + size_t(col) * 4;
                    for (size_t c = 0; c < 3; ++c)
                        screen.row(y + row)[size_t(x + col) * 4 + c] = uint8_t(from[c] * from[3] / 255);
                }
            x += page.w + 4;
        }
        return;
    }
    // Every character in the font's order, wrapped at the edge.
    for (const Glyph &glyph : read.glyphs) {
        if (x + glyph.advance > screen.w - 4) {
            x = 4;
            y += read.lineHeight;
        }
        const Surface &page = pages[glyph.page];
        const int left = int(glyph.u0 * float(page.w) + 0.5f);
        const int top = int(glyph.v0 * float(page.h) + 0.5f);
        for (int row = 0; row < glyph.bottom - glyph.top; ++row)
            for (int col = 0; col < glyph.right - glyph.left; ++col) {
                const int toX = x + glyph.left + col;
                const int toY = y + glyph.top + row;
                if (toX >= screen.w || toY >= screen.h || left + col >= page.w || top + row >= page.h)
                    continue;
                const uint8_t *from = page.row(top + row) + size_t(left + col) * 4;
                uint8_t *to = screen.row(toY) + size_t(toX) * 4;
                for (size_t c = 0; c < 3; ++c)
                    to[c] = uint8_t((from[c] * from[3] + to[c] * (255 - from[3])) / 255);
            }
        x += glyph.advance;
    }
}

TextPage::TextPage(ViewerContext &ctx) : Page(ctx), _entries(entriesOf(tag("Locl"))) {
}

void TextPage::activate() {
    use2D();
    show();
}

void TextPage::show() {
    const CatalogEntry &entry = *_entries[_index];
    setTitle(entry.name);
    _lines.clear();
    _top = 0;
    LoadedChunk loaded;
    Localization read;
    Error err = _ctx.catalog.load(entry, loaded);
    if (!err)
        err = readLocalization(loaded.chunk(), read);
    if (err)
        _lines.push_back(err.message);
    for (const auto &[key, text] : read.texts) {
        char hash[16];
        std::snprintf(hash, sizeof hash, "%08x  ", unsigned(key));
        std::string line = hash + text;
        std::replace(line.begin(), line.end(), '\n', ' ');
        _lines.push_back(std::move(line));
    }
    draw();
}

void TextPage::handleEvent(const Event &ev) {
    const int rows = (_ctx.screen.h - kTop) / font::kLineHeight;
    int by = 0;
    if (ev.type == EventType::kMouseWheel)
        by = -3 * ev.wheelY;
    else if (ev.type == EventType::kKeyDown && (ev.key == key::kUp || ev.key == key::kDown))
        by = ev.key == key::kUp ? -1 : 1;
    else if (ev.type == EventType::kKeyDown && (ev.key == key::kPageUp || ev.key == key::kPageDown))
        by = ev.key == key::kPageUp ? -rows : rows;
    if (by == 0) {
        Page::handleEvent(ev);
        return;
    }
    _top = std::clamp(_top + by, 0, std::max(0, int(_lines.size()) - rows));
    draw();
}

void TextPage::draw() {
    clear(_ctx.screen);
    font::drawText(_ctx.screen, 4, 4, heading(*_entries[_index]), kHeading);
    font::drawText(_ctx.screen, 4, 4 + font::kLineHeight, std::to_string(_lines.size()) + " texts", kPlain);
    for (int y = kTop, i = _top; y < _ctx.screen.h && i < int(_lines.size()); y += font::kLineHeight, ++i)
        font::drawText(_ctx.screen, 4, y, _lines[size_t(i)], kPlain);
}

} // namespace reluva::zero
