// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/formats/text.h"

#include "engines/gamepp/formats/fields.h"

#include <algorithm>
#include <charconv>
#include <string_view>

namespace reluva::gamepp {

namespace {

constexpr uint32_t kFontVersion = 3;
constexpr uint32_t kLargestCharacter = 1024; // the game's are 37 high
constexpr uint32_t kTextName = 16;           // a text's name, NUL-ended, what's after it left over
constexpr uint32_t kTextRecord = kTextName + 12;

std::string upToNul(std::span<const uint8_t> bytes) {
    return {bytes.begin(), std::find(bytes.begin(), bytes.end(), uint8_t(0))};
}

// The file's lines, which end in CR LF.
std::vector<std::string_view> linesOf(std::span<const uint8_t> data) {
    std::vector<std::string_view> out;
    std::string_view rest(reinterpret_cast<const char *>(data.data()), data.size());
    while (!rest.empty()) {
        const size_t end = std::min(rest.find('\n'), rest.size());
        std::string_view line = rest.substr(0, end);
        rest.remove_prefix(std::min(end + 1, rest.size()));
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        out.push_back(line);
    }
    return out;
}

template<typename Number>
bool parse(std::string_view s, Number &out) {
    const auto [end, error] = std::from_chars(s.data(), s.data() + s.size(), out);
    return error == std::errc() && end == s.data() + s.size();
}

// The lines read from `at` on, up to where one isn't a property.
bool readPropertiesFrom(const std::vector<std::string_view> &lines, size_t &at, Properties &out) {
    while (at < lines.size()) {
        // Its name, a number (its type, by the look of it) and how many lines its values take.
        const std::string_view line = lines[at];
        const size_t type = line.find(' ');
        const size_t count = type == std::string_view::npos ? type : line.find(' ', type + 1);
        size_t n = 0;
        if (count == std::string_view::npos || !parse(line.substr(count + 1), n) || n >= lines.size() - at)
            return false;
        std::vector<std::string> &values = out.values[std::string(line.substr(0, type))];
        for (size_t i = 0; i < n; ++i)
            values.emplace_back(lines[at + 1 + i]);
        at += 1 + n;
    }
    return true;
}

} // namespace

int32_t Properties::number(const std::string &name, int32_t otherwise) const {
    const auto it = values.find(name);
    int32_t n = 0;
    return it != values.end() && !it->second.empty() && parse(it->second.front(), n) ? n : otherwise;
}

Error readFont(std::span<const uint8_t> data, GameFont &out) {
    out = GameFont();
    Fields f(data);
    const uint32_t version = f.u32();
    const uint32_t first = f.u32();
    const uint32_t count = f.u32();
    if (version != kFontVersion || first != GameFont::kFirst || count != GameFont::kCount)
        return Error::fail("isn't a font of the kind that's known");
    out.height = f.u32();
    f.u32(); // 32 in both of the game's fonts; not worked out
    for (GameFont::Character &c : out.characters)
        c.picture = f.i32();
    for (GameFont::Character &c : out.characters)
        c.width = f.u32();
    for (GameFont::Character &c : out.characters)
        c.x = f.u32();
    for (GameFont::Character &c : out.characters)
        c.y = f.u32();
    if (!f.whole())
        return Error::fail("its size isn't what it says");
    if (out.height > kLargestCharacter ||
        std::any_of(out.characters.begin(), out.characters.end(),
                    [](const GameFont::Character &c) { return c.width > kLargestCharacter; }))
        return Error::fail("has characters too large to be right");
    return Error::success();
}

Error readText(std::span<const uint8_t> data, GameText &out) {
    out = GameText();
    Fields f(data);
    const uint32_t count = f.u32();
    const uint32_t size = f.u32();
    if (f.failed() || f.left() != uint64_t(count) * kTextRecord + size)
        return Error::fail("its size isn't what it says");
    const std::span<const uint8_t> texts = data.last(size);
    out.entries.resize(count);
    for (GameText::Entry &e : out.entries) {
        e.name = upToNul(f.bytes(kTextName));
        const uint32_t start = f.u32();
        // One more than the text takes with its NUL.
        const uint32_t length = f.u32();
        e.id = f.u32();
        if (length == 0 || start > size || length - 1 > size - start)
            return Error::fail("a text is past its end");
        e.text = upToNul(texts.subspan(start, length - 1));
    }
    return Error::success();
}

Error readProperties(std::span<const uint8_t> data, Properties &out) {
    out = Properties();
    const std::vector<std::string_view> lines = linesOf(data);
    size_t at = 0;
    return readPropertiesFrom(lines, at, out) ? Error::success() : Error::fail("isn't a list of properties");
}

Error readEnumeration(std::span<const uint8_t> data, std::map<int32_t, std::string> &out) {
    out.clear();
    const std::vector<std::string_view> lines = linesOf(data);
    for (size_t i = 0; i < lines.size(); i += 2) {
        int32_t number = 0;
        if (i + 1 >= lines.size() || !parse(lines[i + 1], number))
            return Error::fail("isn't a list of names and numbers");
        out[number] = lines[i];
    }
    return Error::success();
}

} // namespace reluva::gamepp
