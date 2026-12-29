// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// TrueType text in GDI among the XP-era calls (Win32Process::provideXpCalls).
// A font whose face is a TrueType family the process has is drawn in it, by
// the TrueType rasterizer (graphics/truetype.h): fonts the program adds with
// AddFontResource, or that an engine adds, then Liberation's stand-ins for
// Arial and Times New Roman. Any other is drawn in the bitmap font, as
// without the XP calls. How Windows sizes and measures a font is from
// Microsoft's LOGFONT and TEXTMETRIC pages.

#include "emulation/x86/wide_text.h"
#include "emulation/x86/win32.h"

#include "common/text.h"
#include "graphics/standard_fonts.h"
#include "graphics/truetype.h"

#include <cmath>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace reluva::x86 {

struct Win32Process::TrueTypeFonts {
    struct Face {
        std::string family; // lower case
        bool bold = false;
        std::string path; // the file AddFontResource took it from; empty for an engine's
        std::shared_ptr<ttf::Font> font;
    };
    std::vector<Face> added;
    // The stand-ins, loaded the first time they're asked for.
    std::shared_ptr<ttf::Font> sans;
    std::shared_ptr<ttf::Font> sansBold;
    std::shared_ptr<ttf::Font> serif;

    std::shared_ptr<ttf::Font> standard(ttf::StandardFont which, std::shared_ptr<ttf::Font> &slot) {
        if (!slot) {
            slot = std::make_shared<ttf::Font>();
            // One that won't load leaves the bitmap font.
            if (ttf::loadStandardFont(which, *slot))
                return nullptr;
        }
        return slot->loaded() ? slot : nullptr;
    }
    // The family's font nearest the weight: bold from 600, as Windows
    // calls FW_SEMIBOLD and up bold.
    ttf::Font *find(const std::string &face, int weight) {
        const std::string family = text::toLower(face);
        const bool bold = weight >= 600;
        ttf::Font *any = nullptr;
        for (const Face &f : added)
            if (f.family == family) {
                if (f.bold == bold)
                    return f.font.get();
                any = any ? any : f.font.get();
            }
        if (any)
            return any;
        // What Windows itself gives for Helvetica and Times is Arial and
        // Times New Roman, whose letters Liberation's match in width.
        if (family == "arial" || family == "helvetica")
            return (bold ? standard(ttf::StandardFont::kArialBold, sansBold)
                         : standard(ttf::StandardFont::kArial, sans))
                .get();
        if (family == "times new roman" || family == "times")
            return standard(ttf::StandardFont::kTimesNewRoman, serif).get();
        return nullptr;
    }
};

Error Win32Process::addFont(std::vector<uint8_t> file) {
    auto font = std::make_shared<ttf::Font>();
    if (Error e = font->load(std::move(file)))
        return e;
    if (!_trueType)
        _trueType = std::make_shared<TrueTypeFonts>();
    const std::string style = text::toLower(font->name(2));
    _trueType->added.push_back({text::toLower(font->name(1)), style.find("bold") != std::string::npos, {}, font});
    return Error::success();
}

ttf::Font *Win32Process::trueTypeFace(const DeviceContext &dc, float &pixels) {
    if (!_trueType)
        return nullptr;
    const auto it = _fonts.find(dc.font);
    if (it == _fonts.end())
        return nullptr;
    const GdiFont &f = it->second;
    ttf::Font *font = _trueType->find(f.face, f.weight);
    if (!font)
        return nullptr;
    // A negative height is the em's: ttf::Font's sizes run from the
    // ascent to the descent, as a positive one does. 0 is 12 points.
    const float em = f.requested < 0 ? float(-f.requested) : 16.0f;
    pixels = f.requested > 0 ? float(f.requested) : font->sizeForPoints(em * 72.0f / 96.0f);
    return font;
}

bool Win32Process::trueTypeMetrics(Cpu &c, const DeviceContext &dc, uint32_t out) {
    float pixels = 0;
    ttf::Font *font = trueTypeFace(dc, pixels);
    if (!font)
        return false;
    const GdiFont &f = _fonts.at(dc.font);
    const int height = int(std::lround(pixels));
    const int ascent = font->ascent(pixels);
    const int em = int(std::lround(pixels / font->sizeForPoints(0.75f))); // 0.75 points: an em of a pixel
    const uint32_t numbers[] = {uint32_t(height),
                                uint32_t(ascent),
                                uint32_t(height - ascent),
                                uint32_t(std::max(0, height - em)), // leading inside the cell
                                uint32_t(std::max(0, font->lineHeight(pixels) - height)),
                                uint32_t(font->width("x", pixels)), // widths: average, greatest
                                uint32_t(font->width("W", pixels)),
                                uint32_t(f.weight),
                                0, // overhang
                                96,
                                96};
    for (uint32_t i = 0; i < std::size(numbers); ++i)
        c.write32(out + i * 4, numbers[i]);
    // First and last characters, the default and the break; not italic,
    // underlined or struck out. The pitch's low bits: variable (1), a
    // vector (2) and TrueType (4) font, as TMPF_ has them, with the family.
    const bool serif = text::toLower(f.face).find("times") != std::string::npos;
    const uint8_t bytes[] = {32, 255, 31, 32, 0, 0, 0, uint8_t(0x07 | (serif ? 0x10 : 0x20)), 0};
    for (uint32_t i = 0; i < std::size(bytes); ++i)
        c.write8(out + 44 + i, bytes[i]);
    return true;
}

void Win32Process::addXpFontCalls() {
    if (!_trueType)
        _trueType = std::make_shared<TrueTypeFonts>();
    const char *g = "GDI32.dll";
    // AddFontResource(path) and AddFontResourceEx(path, flags, 0): how many
    // fonts the file added. A collection gives its first.
    const auto add = [this](Cpu &, const std::string &path) {
        const std::filesystem::path host = hostPath(path, false);
        std::ifstream in(host, std::ios::binary);
        if (path.empty() || !in)
            return 0u;
        std::vector<uint8_t> bytes{std::istreambuf_iterator<char>(in), {}};
        if (addFont(std::move(bytes)))
            return 0u;
        _trueType->added.back().path = text::toLower(path);
        return 1u;
    };
    // RemoveFontResource(path): the fonts that file added go.
    const auto remove = [this](Cpu &, const std::string &path) {
        auto &added = _trueType->added;
        const size_t before = added.size();
        std::erase_if(added,
                      [&](const TrueTypeFonts::Face &f) { return !f.path.empty() && f.path == text::toLower(path); });
        return added.size() < before ? 1u : 0u;
    };
    addWhenImported(g, "AddFontResourceA", 1, [add](Cpu &c) { return add(c, c.string(c.arg(0))); });
    addWhenImported(g, "AddFontResourceW", 1, [add](Cpu &c) { return add(c, wideString(c, c.arg(0), 260)); });
    addWhenImported(g, "AddFontResourceExA", 3, [add](Cpu &c) { return add(c, c.string(c.arg(0))); });
    addWhenImported(g, "AddFontResourceExW", 3, [add](Cpu &c) { return add(c, wideString(c, c.arg(0), 260)); });
    addWhenImported(g, "RemoveFontResourceA", 1, [remove](Cpu &c) { return remove(c, c.string(c.arg(0))); });
    addWhenImported(g, "RemoveFontResourceW", 1, [remove](Cpu &c) { return remove(c, wideString(c, c.arg(0), 260)); });
    addWhenImported(g, "RemoveFontResourceExA", 3, [remove](Cpu &c) { return remove(c, c.string(c.arg(0))); });
    addWhenImported(g, "RemoveFontResourceExW", 3,
                    [remove](Cpu &c) { return remove(c, wideString(c, c.arg(0), 260)); });
}

} // namespace reluva::x86
