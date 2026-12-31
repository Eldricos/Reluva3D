// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// GDI's fonts and text.

#include "emulation/x86/win16_gdi.h"

#include "common/bytes.h"
#include "common/stream.h"
#include "common/text.h"
#include "emulation/x86/win16_types.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstdlib>
#include <numeric>
#include <utility>

namespace reluva::x86 {

namespace {

constexpr const char *kGdi = "GDI";

// TextOut's place, by SetTextAlign.
constexpr uint16_t kAlignUpdate = 1;
constexpr uint16_t kAlignRight = 2;
constexpr uint16_t kAlignCenter = 6;
constexpr uint16_t kAlignBottom = 8;
constexpr uint16_t kAlignBaseline = 24;

constexpr int kBoldWeight = 700;

// What's looked at of a FontRequest's numbers and bytes, and the pitch that's fixed.
constexpr size_t kHeight = 0;
constexpr size_t kWeight = 4;
constexpr size_t kItalic = 0;
constexpr size_t kUnderline = 1;
constexpr size_t kStrikeOut = 2;
constexpr size_t kPitch = 7;
constexpr uint8_t kFixedPitch = 1;

} // namespace

// The closest font added by AddFontResource with that face, or Reluva's own
// at the height asked for.
Win16Gdi::Font Win16Gdi::makeFont(FontRequest request) const {
    constexpr int kUsualHeight = 16;
    const int height = request.numbers[kHeight];
    Font f;
    // Above 0 it's the whole line's, below 0 without the room for accents.
    const auto off = [&](const WindowsFont &font) {
        const WindowsFont::Metrics &m = font.metrics();
        return std::abs(height < 0 ? m.height - m.internalLeading + height : m.height - height);
    };
    for (const FontFile &file : _fontFiles)
        for (const auto &font : file.fonts)
            if (!font->isVector() && text::equalsIgnoreCase(font->metrics().face, request.face) &&
                (!f.own || off(*font) < off(*f.own)))
                f.own = font;
    if (f.own) {
        f.metrics = f.own->metrics();
    } else {
        // In a line of 16: capitals of 10, 3 above them for accents, 3 below.
        const int line = std::clamp(height == 0 ? kUsualHeight : height < 0 ? -height * 16 / 13 : height, 6, 200);
        const bool fixed = (request.bytes[kPitch] & 3) == kFixedPitch;
        f.metrics.face = request.face.empty() ? "System" : request.face;
        if (!fixed && text::equalsIgnoreCase(f.metrics.face, "System"))
            f.metrics.weight = kBoldWeight; // Windows' own is bold
        f.metrics.height = line;
        f.metrics.ascent = line * 13 / 16;
        f.metrics.internalLeading = line * 3 / 16;
        f.metrics.averageWidth = std::max(4, line * 7 / 16);
        f.metrics.maxWidth = line;
        f.metrics.pitchAndFamily = fixed ? 0 : 1; // set: not fixed
        f.metrics.firstChar = 32;
        f.metrics.lastChar = 255;
        f.metrics.defaultChar = '?';
        f.metrics.breakChar = ' ';
    }
    if (request.numbers[kWeight] >= kBoldWeight)
        f.metrics.weight = std::max(f.metrics.weight, request.numbers[kWeight]);
    f.metrics.italic |= request.bytes[kItalic] != 0;
    f.metrics.underline |= request.bytes[kUnderline] != 0;
    f.metrics.strikeOut |= request.bytes[kStrikeOut] != 0;
    f.request = std::move(request);
    return f;
}

Win16Gdi::Font &Win16Gdi::fontOf(const DeviceContext &dc) {
    Font *font = object<Font>(dc.state.font);
    return font ? *font : *object<Font>(stock(kSystemFont));
}

const Win16Gdi::Glyph &Win16Gdi::glyph(Font &font, uint8_t character) {
    const auto [it, added] = font.glyphs.try_emplace(character);
    Glyph &g = it->second;
    if (!added)
        return g;
    const WindowsFont::Metrics &m = font.metrics;
    const auto put = [&](int x, int y) { g.pixels[size_t(y) * size_t(g.width) + size_t(x)] = 1; };
    if (font.own) {
        const bool bolder = m.weight >= kBoldWeight && font.own->metrics().weight < kBoldWeight;
        const int width = font.own->width(character);
        g.width = width + int(bolder);
        g.pixels.resize(size_t(g.width) * size_t(m.height));
        for (int y = 0; y < m.height; ++y)
            for (int x = 0; x < width; ++x)
                if (font.own->pixel(character, x, y)) {
                    put(x, y);
                    if (bolder)
                        put(x + 1, y);
                }
    } else if (character >= ' ') {
        const std::string utf8 = text::windows1252ToUtf8({reinterpret_cast<const char *>(&character), 1});
        const bool fixed = !(m.pitchAndFamily & 1);
        const bool bold = m.weight >= kBoldWeight;
        // Three strokes side by side are bold by being twice as wide, gaps and all.
        const bool wide = bold && !fixed && std::string_view("MWmw").find(char(character)) != std::string_view::npos;
        const font::RasterFont raster{.advance = std::max(4, m.averageWidth * (wide ? 2 : 1)),
                                      .capHeight = std::max(4, m.ascent - m.internalLeading),
                                      .spacing = fixed ? font::Spacing::kFixed : font::Spacing::kProportional,
                                      .face = font::Face::kDefault,
                                      .weight = font::Weight::kRegular};
        const bool again = bold && !wide; // as GDI makes it: once more, a pixel along
        g.width = (fixed ? m.averageWidth : raster.measure(utf8)) + int(again);
        g.pixels.resize(size_t(g.width) * size_t(m.height));
        Surface s;
        s.create(std::max(1, g.width), m.height, PixelFormat::kRGBA32);
        raster.draw(s, 0, m.internalLeading, utf8, Color{255, 255, 255}, Rect(0, 0, s.w, s.h));
        for (int y = 0; y < m.height; ++y)
            for (int x = 0; x < g.width; ++x)
                if (s.row(y)[x * 4] || (again && x && s.row(y)[(x - 1) * 4]))
                    put(x, y);
    }
    return g;
}

int Win16Gdi::width(Font &font, std::string_view text) {
    int total = 0;
    for (const char c : text)
        total += glyph(font, uint8_t(c)).width;
    return total;
}

Point Win16Gdi::measure(const DeviceContext &dc, std::string_view text) {
    Font &font = fontOf(dc);
    return {width(font, text), font.metrics.height};
}

// At a pixel of what the context draws on. Each character is as wide as the
// font has it, or as `advances` says.
void Win16Gdi::drawText(DeviceContext &dc, Point at, std::string_view text, uint8_t slot,
                        std::span<const int> advances) {
    const Area clip = clipOf(dc);
    Font &font = fontOf(dc);
    const WindowsFont::Metrics &m = font.metrics;
    Surface &target = targetOf(dc);
    const int left = at.x;
    for (size_t i = 0; i < text.size(); ++i) {
        const Glyph &g = glyph(font, uint8_t(text[i]));
        for (Rect r : clip.rects()) {
            r.clip(Rect(at.x, at.y, at.x + g.width, at.y + m.height));
            for (int y = r.top; y < r.bottom; ++y)
                for (int x = r.left; x < r.right; ++x)
                    if (g.pixels[size_t(y - at.y) * size_t(g.width) + size_t(x - at.x)])
                        target.row(y)[x] = slot;
        }
        at.x += i < advances.size() ? advances[i] : g.width;
    }
    const auto line = [&](int y) {
        Area a = clip;
        a.clip(Rect(left, y, at.x, y + 1));
        for (const Rect &r : a.rects())
            std::fill(target.row(y) + r.left, target.row(y) + r.right, slot);
    };
    if (m.underline)
        line(at.y + std::min(m.ascent + 1, m.height - 1));
    if (m.strikeOut)
        line(at.y + m.ascent * 2 / 3);
    drawn(dc);
}

void Win16Gdi::text(DeviceContext &dc, int x, int y, std::string_view text, uint32_t color) {
    drawText(dc, toTarget(dc, Point(x, y)), text, slotOf(dc, color));
}

// TextOut and ExtTextOut: at the place SetTextAlign has made of (x, y). The
// rectangle may be filled first, or be all that's drawn in.
void Win16Gdi::textOut(DeviceContext &dc, Point at, std::string_view text, const TextBox &box,
                       std::span<const int> advances) {
    Point size = measure(dc, text);
    if (!advances.empty())
        size.x = std::accumulate(advances.begin(), advances.end(), 0);
    State &s = dc.state;
    if (s.align & kAlignUpdate)
        at = s.at;
    const uint16_t across = s.align & kAlignCenter;
    if (s.align & kAlignUpdate)
        s.at.x += across == kAlignCenter ? 0 : across == kAlignRight ? -size.x : size.x;
    at.x -= across == kAlignCenter ? size.x / 2 : across == kAlignRight ? size.x : 0;
    const uint16_t down = s.align & kAlignBaseline;
    at.y -= down == kAlignBaseline ? fontOf(dc).metrics.ascent : down == kAlignBottom ? size.y : 0;
    if (box.fills)
        fill(dc, box.rect, s.backColor);
    const std::optional<Area> own = s.clip;
    if (box.clips)
        clip(dc, box.rect);
    if (s.opaque)
        fill(dc, Rect(at.x, at.y, at.x + size.x, at.y + size.y), s.backColor);
    drawText(dc, toTarget(dc, at), text, slotOf(dc, s.textColor), advances);
    s.clip = own;
}

// The number of fonts added.
uint32_t Win16Gdi::addFonts(const std::string &path) {
    const std::string whole = _process.fullPath(path);
    const auto file = _process.mapPath ? _process.mapPath(whole, false) : std::nullopt;
    std::vector<uint8_t> data;
    std::vector<WindowsFont> fonts;
    if (!file || !readFile(*file, data) || readWindowsFonts(data, fonts))
        return 0;
    FontFile added;
    added.path = whole;
    for (WindowsFont &f : fonts)
        added.fonts.push_back(std::make_shared<const WindowsFont>(std::move(f)));
    _fontFiles.push_back(std::move(added));
    return uint32_t(_fontFiles.back().fonts.size());
}

bool Win16Gdi::removeFonts(const std::string &path) {
    const auto found = std::ranges::find(_fontFiles, _process.fullPath(path), &FontFile::path);
    if (found == _fontFiles.end())
        return false;
    _fontFiles.erase(found); // fonts made from it keep theirs
    return true;
}

void Win16Gdi::provideText() {
    using Arguments = Win16Process::Arguments;
    _process.provide(kGdi, 56, "CreateFont", {2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 4},
                     [this](const Arguments &a) -> uint32_t {
                         constexpr size_t kFirstByte = 5;
                         FontRequest request;
                         for (size_t i = 0; i < request.numbers.size(); ++i)
                             request.numbers[i] = signedWord(a.word(i));
                         for (size_t i = 0; i < request.bytes.size(); ++i)
                             request.bytes[i] = uint8_t(a.word(kFirstByte + i));
                         request.face = a.string(13);
                         return addObject(makeFont(std::move(request)));
                     });
    // From a LOGFONT.
    _process.provide(kGdi, 57, "CreateFontIndirect", {4}, [this](const Arguments &a) -> uint32_t {
        constexpr uint32_t kFaceSize = 32;
        const Cpu16 &cpu = _process.cpu();
        FarPointer at = a.dword(0);
        FontRequest request;
        for (int &v : request.numbers) {
            v = signedWord(cpu.read16(at));
            at += 2;
        }
        for (uint8_t &v : request.bytes)
            v = cpu.read8(at++);
        request.face = cpu.string(at, kFaceSize);
        return addObject(makeFont(std::move(request)));
    });
    _process.provide(kGdi, 119, "AddFontResource", {4}, [this](const Arguments &a) { return addFonts(a.string(0)); });
    _process.provide(kGdi, 136, "RemoveFontResource", {4},
                     [this](const Arguments &a) -> uint32_t { return removeFonts(a.string(0)); });
    const auto textAt = [this](FarPointer at, uint16_t length) {
        const uint8_t *bytes = _process.cpu().at(at, length);
        return bytes ? std::string(bytes, bytes + length) : std::string();
    };
    _process.provide(kGdi, 33, "TextOut", {2, 2, 2, 4, 2}, [this, textAt](const Arguments &a) -> uint32_t {
        DeviceContext *dc = context(a.word(0));
        if (dc)
            textOut(*dc, Point(signedWord(a.word(1)), signedWord(a.word(2))), textAt(a.dword(3), a.word(4)), {}, {});
        return dc != nullptr;
    });
    _process.provide(kGdi, 351, "ExtTextOut", {2, 2, 2, 2, 4, 4, 2, 4}, [this, textAt](const Arguments &a) -> uint32_t {
        constexpr uint16_t kOpaque = 2;
        constexpr uint16_t kClipped = 4;
        DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        TextBox box;
        if (a.dword(4))
            box = {readRect16(_process.cpu(), a.dword(4)), (a.word(3) & kOpaque) != 0, (a.word(3) & kClipped) != 0};
        std::vector<int> advances;
        for (uint32_t i = 0; a.dword(7) && i < a.word(6); ++i)
            advances.push_back(signedWord(_process.cpu().read16(a.dword(7) + i * 2)));
        textOut(*dc, Point(signedWord(a.word(1)), signedWord(a.word(2))), textAt(a.dword(5), a.word(6)), box, advances);
        return 1;
    });
    _process.provide(kGdi, 92, "GetTextFace", {2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        const DeviceContext *dc = context(a.word(0));
        return dc ? copyString(_process.cpu(), a.dword(2), a.word(1), fontOf(*dc).metrics.face) : 0;
    });
    _process.provide(kGdi, 350, "GetCharWidth", {2, 2, 2, 4}, [this](const Arguments &a) -> uint32_t {
        const DeviceContext *dc = context(a.word(0));
        if (!dc || a.word(2) > 0xff)
            return 0;
        for (uint32_t c = a.word(1); c <= a.word(2); ++c)
            _process.cpu().write16(a.dword(3) + (c - a.word(1)) * 2, uint16_t(glyph(fontOf(*dc), uint8_t(c)).width));
        return 1;
    });
    _process.provide(kGdi, 91, "GetTextExtent", {2, 4, 2}, [this, textAt](const Arguments &a) -> uint32_t {
        const DeviceContext *dc = context(a.word(0));
        if (!dc)
            return 0;
        const Point size = measure(*dc, textAt(a.dword(1), a.word(2)));
        return wordPair(size.x, size.y);
    });
    // TEXTMETRIC: eight words, nine bytes, three words.
    _process.provide(kGdi, 93, "GetTextMetrics", {2, 4}, [this](const Arguments &a) -> uint32_t {
        constexpr uint32_t kSize = 31;
        const DeviceContext *dc = context(a.word(0));
        uint8_t *out = _process.cpu().at(a.dword(1), kSize);
        if (!dc || !out)
            return 0;
        const WindowsFont::Metrics &m = fontOf(*dc).metrics;
        for (const int v : {m.height, m.ascent, m.height - m.ascent, m.internalLeading, m.externalLeading,
                            m.averageWidth, m.maxWidth, m.weight}) {
            writeLE16(out, uint16_t(v));
            out += 2;
        }
        for (const uint8_t v : {uint8_t(m.italic), uint8_t(m.underline), uint8_t(m.strikeOut), m.firstChar, m.lastChar,
                                m.defaultChar, m.breakChar, m.pitchAndFamily, m.charset})
            *out++ = v;
        for (const uint16_t v : {0, 96, 96}) { // no overhang; dots to an inch
            writeLE16(out, v);
            out += 2;
        }
        return 1;
    });
}

} // namespace reluva::x86
