// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/director/stage/text_painter.h"

#include "common/text.h"
#include "graphics/standard_fonts.h"

#include <algorithm>
#include <vector>

namespace reluva::director {

namespace {

/** A size of a field's, which is in pixels, as the points of a screen of Windows, 96 to the inch. */
float points(const TextStyle &style) {
    return float(std::clamp(style.size, 1, 200)) * 72 / 96;
}

const TextStyle &firstStyle(const Field &field) {
    static const TextStyle kNone = {0, 0, 12, 16, 12, false, false, false, {}};
    return field.styles.empty() ? kNone : field.styles.front();
}

/** A field's text as the font takes it: in UTF-8, its lines ended by line feeds. */
std::string fontText(const Field &field) {
    // The font's lines lose the spaces they begin with, which a field shows; spaces that don't break a line stay.
    constexpr char kHardSpace = '\xa0';
    std::string text = field.text;
    std::replace(text.begin(), text.end(), '\r', '\n');
    bool begins = true;
    for (char &c : text) {
        if (c == ' ' && begins)
            c = kHardSpace;
        else
            begins = c == '\n';
    }
    return text::windows1252ToUtf8(text);
}

/** Copies what both have of each other, `from` lying at a place of `to` (or `to` at one of `from`, by negatives). */
void copyOver(const Surface &from, int left, int top, Surface &to) {
    const int bytes = bytesPerPixel(to.format);
    const int first = std::max(left, 0);
    const int width = std::min(left + from.w, to.w) - first;
    if (width <= 0)
        return;
    for (int y = std::max(top, 0); y < std::min(top + from.h, to.h); ++y)
        std::copy_n(from.row(y - top) + size_t(first - left) * bytes, size_t(width) * bytes,
                    to.row(y) + size_t(first) * bytes);
}

} // namespace

ttf::Font &TextPainter::font(const TextStyle &style) {
    if (!_regular.loaded()) {
        // They are built in, so they load.
        (void)ttf::loadStandardFont(ttf::StandardFont::kArial, _regular);
        (void)ttf::loadStandardFont(ttf::StandardFont::kArialBold, _bold);
    }
    return style.bold ? _bold : _regular;
}

std::vector<std::string> TextPainter::lines(const Field &field, int width) {
    const TextStyle &style = firstStyle(field);
    ttf::Font &font = this->font(style);
    return font.wrap(fontText(field), font.sizeForPoints(points(style)), std::max(width, 1));
}

int TextPainter::height(const Field &field, int width) {
    if (field.height > 0)
        return field.height;
    return std::max(int(lines(field, width).size()), 1) * std::max(firstStyle(field).lineHeight, 1);
}

std::string TextPainter::draw(const Field &field, const LoopArea &at, Surface &out) {
    const TextStyle &style = firstStyle(field);
    ttf::Font &font = this->font(style);
    const float pixels = font.sizeForPoints(points(style));
    Surface box;
    box.create(std::clamp(at.width, 0, out.w), std::clamp(at.height, 0, out.h), out.format);
    copyOver(out, -at.left, -at.top, box);
    int y = style.ascent - font.ascent(pixels);
    for (const std::string &line : lines(field, at.width)) {
        font.draw(box, 0, y, line, pixels, style.color);
        y += std::max(style.lineHeight, 1);
    }
    copyOver(box, at.left, at.top, out);
    const auto name = _names.find(style.font);
    if (name != _names.end() && !text::equalsIgnoreCase(name->second, "Arial"))
        return "has the font " + name->second + ", which is drawn as Arial";
    if (field.styles.size() > 1 || style.italic || style.underlined)
        return "has a style that isn't drawn yet";
    return {};
}

} // namespace reluva::director
