// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The game's bitmap fonts (docs/engines/sparkal/games/streets/formats/fonts.md).

#include "engines/sparkal/formats/font.h"

#include "common/fs.h"
#include "common/stream.h"

#include <cctype>
#include <charconv>
#include <map>
#include <utility>

namespace reluva::sparkal {

namespace {

std::string_view trim(std::string_view s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
        s.remove_prefix(1);
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
        s.remove_suffix(1);
    return s;
}

std::string lower(std::string_view s) {
    std::string out(s);
    for (char &c : out)
        c = char(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

// The keys of each section, by lower-case names, as GetPrivateProfileString
// finds them: the first of a key twice wins.
using Ini = std::map<std::string, std::map<std::string, std::string>>;

Ini parse(std::string_view text) {
    Ini ini;
    std::string section;
    while (!text.empty()) {
        const size_t end = text.find('\n');
        std::string_view line = trim(text.substr(0, end));
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
        if (line.empty() || line.front() == ';')
            continue;
        if (line.front() == '[') {
            section = lower(trim(line.substr(1, line.find(']') - 1)));
            continue;
        }
        const size_t eq = line.find('=');
        if (eq != std::string_view::npos)
            ini[section].emplace(lower(trim(line.substr(0, eq))), std::string(trim(line.substr(eq + 1))));
    }
    return ini;
}

bool number(const std::string &s, int &out) {
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc() && end == s.data() + s.size();
}

} // namespace

Error BitmapFont::open(const std::filesystem::path &def) {
    std::vector<uint8_t> bytes;
    if (!readFile(def, bytes))
        return Error::fail("can't read " + def.string());
    if (Error e = read(std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size())))
        return e;
    const auto path = fs::findFile(def.parent_path(), _bitmapName);
    if (!path)
        return Error::fail("its bitmap " + _bitmapName + " isn't beside it");
    std::vector<uint8_t> image;
    image::Bitmap bitmap;
    if (!readFile(*path, image))
        return Error::fail("can't read " + path->string());
    if (Error e = image::decodeBmp(image, bitmap))
        return Error::fail(_bitmapName + ": " + e.message);
    return setBitmap(std::move(bitmap));
}

Error BitmapFont::read(std::string_view text) {
    *this = BitmapFont();
    const Ini ini = parse(text);
    const auto header = ini.find("header");
    const auto detail = ini.find("detail 1");
    if (header == ini.end() || detail == ini.end())
        return Error::fail("not a font (no [Header] and [Detail 1])");
    auto value = [](const std::map<std::string, std::string> &keys, const char *key) {
        const auto it = keys.find(key);
        return it == keys.end() ? std::string() : it->second;
    };
    _name = value(header->second, "name");
    _bitmapName = value(detail->second, "fontimagefilename");
    int count = 0;
    if (!number(value(header->second, "pitch"), _pitch) || !number(value(detail->second, "height"), _height) ||
        !number(value(detail->second, "startcharacter"), _first) ||
        !number(value(detail->second, "charactercount"), count) || _bitmapName.empty())
        return Error::fail("a key it needs is missing or isn't a number");
    if (_first < 0 || count < 0 || _first + count > 256)
        return Error::fail("its characters run past 255");
    // RectChars: four numbers for each character, commas between them.
    std::vector<int> numbers;
    const std::string rectChars = value(detail->second, "rectchars");
    std::string_view rects = rectChars;
    while (!rects.empty()) {
        const size_t comma = rects.find(',');
        const std::string_view part = trim(rects.substr(0, comma));
        rects.remove_prefix(comma == std::string_view::npos ? rects.size() : comma + 1);
        if (part.empty())
            continue;
        int n = 0;
        if (!number(std::string(part), n))
            return Error::fail("RectChars holds something not a number");
        numbers.push_back(n);
    }
    if (numbers.size() != size_t(count) * 4)
        return Error::fail("RectChars has " + std::to_string(numbers.size()) + " numbers, not 4 for each of " +
                           std::to_string(count) + " characters");
    for (size_t i = 0; i < numbers.size(); i += 4) {
        const FontGlyph g{numbers[i], numbers[i + 1], numbers[i + 2], numbers[i + 3]};
        if (g.left < 0 || g.top < 0 || g.width() <= 0 || g.height() <= 0)
            return Error::fail("character " + std::to_string(_first + int(i / 4)) + "'s rectangle is empty");
        _glyphs.push_back(g);
    }
    return Error::success();
}

Error BitmapFont::setBitmap(image::Bitmap bitmap) {
    for (size_t i = 0; i < _glyphs.size(); i++)
        if (_glyphs[i].right > bitmap.surface.w || _glyphs[i].bottom > bitmap.surface.h)
            return Error::fail("character " + std::to_string(_first + int(i)) + " is outside the bitmap");
    _bitmap = std::move(bitmap);
    return Error::success();
}

const FontGlyph *BitmapFont::glyph(unsigned char c) const {
    if (c < _first || size_t(c - _first) >= _glyphs.size())
        return nullptr;
    return &_glyphs[c - _first];
}

int BitmapFont::width(std::string_view text) const {
    int w = 0;
    for (const char c : text)
        if (const FontGlyph *g = glyph(static_cast<unsigned char>(c)))
            w += g->width();
    return w;
}

} // namespace reluva::sparkal
