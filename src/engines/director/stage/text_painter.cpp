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

} // namespace

ttf::Font &TextPainter::font(const TextStyle &style) {
    if (!_regular.loaded()) {
        // They are built in, so they load.
        (void)ttf::loadStandardFont(ttf::StandardFont::kArial, _regular);
        (void)ttf::loadStandardFont(ttf::StandardFont::kArialBold, _bold);
    }
    return style.bold ? _bold : _regular;
}

int TextPainter::height(const Field &field, int width) {
    const TextStyle &style = firstStyle(field);
    ttf::Font &font = this->font(style);
    const std::vector<std::string> lines =
        font.wrap(text::windows1252ToUtf8(field.text), font.sizeForPoints(points(style)), std::max(width, 1));
    return std::max(int(lines.size()), 1) * std::max(style.lineHeight, 1);
}

std::string TextPainter::draw(const Field &field, const LoopArea &at, Surface &out) {
    const TextStyle &style = firstStyle(field);
    ttf::Font &font = this->font(style);
    const float pixels = font.sizeForPoints(points(style));
    // The file has the text's lines broken by carriage returns.
    std::string text = text::windows1252ToUtf8(field.text);
    std::replace(text.begin(), text.end(), '\r', '\n');
    int y = at.top + style.ascent - font.ascent(pixels);
    for (const std::string &line : font.wrap(text, pixels, std::max(at.width, 1))) {
        font.draw(out, at.left, y, line, pixels, style.color);
        y += std::max(style.lineHeight, 1);
    }
    const auto name = _names.find(style.font);
    if (name != _names.end() && !text::equalsIgnoreCase(name->second, "Arial"))
        return "has the font " + name->second + ", which is drawn as Arial";
    if (field.styles.size() > 1 || style.italic || style.underlined)
        return "has a style that isn't drawn yet";
    return {};
}

} // namespace reluva::director
