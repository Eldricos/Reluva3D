// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/lithtech/formats/font.h"

#include "engines/lithtech/formats/reader.h"

#include <algorithm>
#include <cstddef>

namespace reluva::lithtech {

namespace {

constexpr size_t kFontSize = 1308;
constexpr size_t kNameSize = 256;
constexpr std::string_view kCourseHeading = "[Course Info]";
constexpr std::string_view kBlank = " \t\r";

std::string_view trimmed(std::string_view s) {
    const size_t from = s.find_first_not_of(kBlank);
    return from == std::string_view::npos ? std::string_view() : s.substr(from, s.find_last_not_of(kBlank) - from + 1);
}

} // namespace

int Font::width(std::string_view text) const {
    int total = 0;
    for (const char c : text) {
        const Letter &letter = letters[uint8_t(c)];
        total += int(letter.width ? letter.width : space);
    }
    return total;
}

Error readFont(const std::vector<uint8_t> &data, Font &out) {
    out = Font{};
    if (data.size() != kFontSize)
        return Error::fail("Not a font: its length is wrong");
    Reader in(data);
    const uint8_t *name = in.take(kNameSize);
    out.picture.assign(name, std::find(name, name + kNameSize, uint8_t(0)));
    for (Font::Letter &letter : out.letters)
        letter.width = in.u16();
    for (Font::Letter &letter : out.letters)
        letter.x = in.u16();
    out.clear = in.u32();
    in.take(12); // 1, infinity and 1, as floats, in every font
    out.space = in.u32();
    out.widest = in.u32();
    out.height = in.u32();
    if (out.picture.empty() || out.clear > 255 || out.height == 0)
        return Error::fail("A damaged font");
    return Error::success();
}

Error readCourse(const std::vector<uint8_t> &data, std::vector<CourseValue> &out) {
    out.clear();
    const std::string text(data.begin(), data.end());
    bool heading = false;
    for (size_t at = 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        const std::string_view line = trimmed(std::string_view(text).substr(at, end - at));
        at = end + 1;
        if (line.empty())
            continue;
        if (line == kCourseHeading) {
            heading = true;
            continue;
        }
        const size_t equals = line.find('=');
        if (!heading || equals == std::string_view::npos) {
            out.clear();
            return Error::fail("Not a course: \"" + std::string(line) + "\"");
        }
        std::string_view value = trimmed(line.substr(equals + 1));
        if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
            value = value.substr(1, value.size() - 2);
        out.push_back({std::string(trimmed(line.substr(0, equals))), std::string(value)});
    }
    return heading ? Error::success() : Error::fail("Not a course: no \"[Course Info]\"");
}

} // namespace reluva::lithtech
