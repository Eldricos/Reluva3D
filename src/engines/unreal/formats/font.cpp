// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/unreal/formats/font.h"

#include "engines/unreal/formats/properties.h"
#include "engines/unreal/formats/texture.h"

#include <algorithm>
#include <map>

namespace reluva::unreal {

// After its properties: the pages (a compact count; each its texture's
// object reference, then a compact count of characters, each its start U,
// start V, width and height as 32-bit ints), then how many characters a
// page holds (an int). Checked on The Fallen's: every one of Engine.u's
// fonts is one page of 256 characters and reads to its end.
Error readFont(const PackageSet &packages, const Package &package, int index, Font &out) {
    out = {};
    std::vector<uint8_t> data;
    if (Error err = package.readExport(index, data))
        return err;
    Reader r(data, size_t(package.exports()[size_t(index)].serialOffset));
    PropertyList props;
    if (Error err = beginObject(package, index, r, props))
        return err;
    const int32_t pages = r.index();
    if (!r.ok() || pages < 0 || pages > 256)
        return Error::fail("font: " + std::to_string(pages) + " pages");
    for (int32_t p = 0; p < pages && r.ok(); ++p) {
        FontPage page;
        page.texture = packages.resolve(package, r.index());
        const int32_t count = r.index();
        if (!r.ok() || count < 0 || size_t(count) * 16 > r.remaining())
            return Error::fail("font: a page's characters don't fit");
        page.characters.resize(size_t(count));
        for (FontCharacter &c : page.characters) {
            c.u = r.i32();
            c.v = r.i32();
            c.width = r.i32();
            c.height = r.i32();
        }
        out.pages.push_back(std::move(page));
    }
    if (r.remaining() >= 4)
        out.charactersPerPage = std::max(1, r.i32());
    return r.ok() ? Error::success() : Error::fail("font: runs past the end");
}

const FontCharacter *Font::character(uint32_t c, const FontPage **page) const {
    const size_t p = c / uint32_t(charactersPerPage);
    const size_t i = c % uint32_t(charactersPerPage);
    if (p >= pages.size() || i >= pages[p].characters.size())
        return nullptr;
    if (page)
        *page = &pages[p];
    return &pages[p].characters[i];
}

FontLetters fontLetters(const PackageSet &packages, const Font &font) {
    FontLetters out;
    out.colours.push_back({0, 0, 0, 0});
    std::map<std::array<uint8_t, 4>, uint8_t> index;
    int tallest = 0;
    for (const FontPage &page : font.pages)
        for (const FontCharacter &c : page.characters)
            tallest = std::max(tallest, c.height);
    out.raised = std::max(3, (tallest + 1) / 2);
    auto glyphs = std::make_shared<std::map<uint32_t, BitmapGlyph>>();
    std::map<const FontPage *, image::Image> textures;
    for (size_t pageNumber = 0; pageNumber < font.pages.size(); ++pageNumber)
        for (size_t slot = 0; slot < font.pages[pageNumber].characters.size(); ++slot) {
            const uint32_t code = uint32_t(pageNumber * size_t(font.charactersPerPage) + slot);
            const FontPage *page = &font.pages[pageNumber];
            const FontCharacter *c = &page->characters[slot];
            if (c->width <= 0 || c->height <= 0 || !page->texture)
                continue;
            auto decoded = textures.find(page);
            if (decoded == textures.end()) {
                image::Image img;
                if (decodeTexture(packages, *page->texture.package, page->texture.exportIndex, img, nullptr, true))
                    return {};
                decoded = textures.emplace(page, std::move(img)).first;
            }
            const image::Image &texture = decoded->second;
            BitmapGlyph glyph;
            glyph.width = c->width;
            glyph.height = tallest + out.raised;
            glyph.pixels.assign(size_t(c->width) * size_t(glyph.height), 0);
            for (int y = 0; y < c->height; ++y)
                for (int x = 0; x < c->width; ++x) {
                    if (c->u + x < 0 || c->v + y < 0 || c->u + x >= texture.w || c->v + y >= texture.h)
                        continue;
                    const uint8_t *p = texture.pixel(c->u + x, c->v + y);
                    if (!p[3])
                        continue;
                    const std::array<uint8_t, 4> colour{p[0], p[1], p[2], p[3]};
                    auto it = index.find(colour);
                    if (it == index.end()) {
                        if (out.colours.size() > 255)
                            return {};
                        it = index.emplace(colour, uint8_t(out.colours.size())).first;
                        out.colours.push_back(colour);
                    }
                    glyph.pixels[size_t(y + out.raised) * size_t(c->width) + size_t(x)] = it->second;
                }
            glyphs->emplace(code, std::move(glyph));
        }
    out.letters = std::make_shared<BitmapLetters>([glyphs](uint32_t letter) -> const BitmapGlyph * {
        const auto it = glyphs->find(letter);
        return it == glyphs->end() ? nullptr : &it->second;
    });
    return out;
}

image::Image glyphImage(const FontLetters &letters, const BitmapGlyph &glyph) {
    image::Image out;
    out.w = glyph.width;
    out.h = glyph.height;
    out.rgba.assign(size_t(out.w) * size_t(out.h) * 4, 0);
    for (size_t i = 0; i < glyph.pixels.size(); ++i)
        if (glyph.pixels[i] && glyph.pixels[i] < letters.colours.size())
            std::copy_n(letters.colours[glyph.pixels[i]].data(), 4, out.rgba.data() + i * 4);
    return out;
}

} // namespace reluva::unreal
