// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/carmen/render/lettering.h"

#include <algorithm>

namespace reluva::carmen {

namespace {

int advance(const Font &font, char letter) {
    const Font::Character *character = font.find(uint8_t(letter));
    return character && character->width ? character->width + font.spacing : 0;
}

// How much of the text goes on the next line (0857:55c5).
size_t lineLength(const Font &font, std::string_view text, int width, Along across) {
    size_t breakAt = 0; // the last place it can, 0 for none
    int taken = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        taken += advance(font, text[i]);
        if (taken > width)
            return breakAt ? breakAt : i;
        const bool space = text[i] == ' ';
        const bool spaceNext = i + 1 < text.size() && text[i + 1] == ' ';
        if (text[i] == '\r')
            return i + 1;
        // Set to the right, lines end before their spaces, so that the words line up.
        if (text[i] == '-' || (across == Along::kEnd ? spaceNext && !space : spaceNext || space))
            breakAt = i + 1;
    }
    return text.size();
}

} // namespace

std::vector<std::string_view> breakLines(const Font &font, std::string_view text, int width, Along across) {
    std::vector<std::string_view> lines;
    for (size_t at = 0; at < text.size();) {
        const size_t length = lineLength(font, text.substr(at), width, across);
        if (!length)
            break; // a letter wider than the area: the game, too, stops there
        std::string_view line = text.substr(at, length);
        // By 0857:56ea.
        if (across == Along::kStart && at && line[0] == ' ' && text[at - 1] != '\r') {
            line.remove_prefix(1);
            if (!line.empty() && line[0] == ' ' && text[at - 1] == '.')
                line.remove_prefix(1);
        }
        lines.push_back(line);
        at += length;
    }
    return lines;
}

int lineWidth(const Font &font, std::string_view line) {
    int width = 0;
    for (const char letter : line)
        width += advance(font, letter);
    return width;
}

// Halves are rounded as the game has them (0857:56bf and 0857:572b).
void write(Canvas &canvas, const Font &font, std::string_view text, const Rect &area, Along across, Along down,
           uint8_t color) {
    const std::vector<std::string_view> lines = breakLines(font, text, area.width(), across);
    const int height = int(lines.size()) * lineStep(font) - font.lineGap;
    int y = area.top;
    if (down == Along::kCenter)
        y += (area.height() + 1) / 2 - (height + 1) / 2;
    else if (down == Along::kEnd)
        y += area.height() - height;
    canvas.setClip(area);
    for (const std::string_view line : lines) {
        int x = area.left;
        if (across == Along::kCenter)
            x += area.width() / 2 - lineWidth(font, line) / 2;
        else if (across == Along::kEnd)
            x = area.right - lineWidth(font, line);
        for (const char letter : line) {
            if (const Font::Character *character = font.find(uint8_t(letter)))
                canvas.letter(x, y, *character, color);
            x += advance(font, letter);
        }
        y += lineStep(font);
    }
    canvas.clearClip();
}

} // namespace reluva::carmen
