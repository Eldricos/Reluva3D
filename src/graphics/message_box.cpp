// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "graphics/message_box.h"

#include "graphics/font.h"

#include <algorithm>
#include <cstdint>

namespace reluva {

namespace {

// In the font's pixels.
constexpr int kPadding = 6;
constexpr int kMostTextWidth = 220;

constexpr Color kTitleColor{255, 208, 96};
constexpr Color kTextColor{240, 240, 240};

int widest(const std::vector<std::string> &lines) {
    int width = 0;
    for (const std::string &line : lines)
        width = std::max(width, font::measureProportionalText(line));
    return width;
}

} // namespace

std::vector<std::string> wrapMessage(std::string_view text, int width) {
    std::vector<std::string> lines;
    while (!text.empty()) {
        const size_t end = std::min(text.find('\n'), text.size());
        std::string_view rest = text.substr(0, end);
        text.remove_prefix(std::min(end + 1, text.size()));
        std::string line;
        while (!rest.empty()) {
            const size_t space = std::min(rest.find(' '), rest.size());
            const std::string word(rest.substr(0, space));
            rest.remove_prefix(std::min(space + 1, rest.size()));
            if (word.empty())
                continue;
            if (!line.empty() && font::measureProportionalText(line + " " + word) > width) {
                lines.push_back(line);
                line.clear();
            }
            line += (line.empty() ? "" : " ") + word;
        }
        lines.push_back(line);
    }
    return lines;
}

Surface drawMessageBox(std::string_view title, std::string_view text, int pictureW, int pictureH) {
    const int scale = std::max(1, pictureH / 360);
    const int most = std::clamp(pictureW / scale - 2 * kPadding, 1, kMostTextWidth);
    const auto titleLines = wrapMessage(title, most);
    const auto textLines = wrapMessage(text, most);
    const int textW = std::min(most, std::max(widest(titleLines), widest(textLines)));
    const int lines = int(titleLines.size() + textLines.size());

    Surface box;
    box.create((textW + 2 * kPadding) * scale, (lines * font::kLineHeight + 2 * kPadding) * scale,
               PixelFormat::kRGBA32);
    for (int y = 0; y < box.h; ++y)
        for (int x = 0; x < box.w; ++x) {
            const bool edge = x < scale || y < scale || x >= box.w - scale || y >= box.h - scale;
            uint8_t *p = box.row(y) + size_t(x) * 4;
            p[0] = edge ? kTitleColor.r : 16;
            p[1] = edge ? kTitleColor.g : 16;
            p[2] = edge ? kTitleColor.b : 24;
            p[3] = edge ? 255 : 224;
        }
    int y = kPadding * scale;
    const auto draw = [&](const std::vector<std::string> &from, Color color) {
        for (const std::string &line : from) {
            font::drawText(box, kPadding * scale, y, line, color, scale, font::Spacing::kProportional);
            y += font::kLineHeight * scale;
        }
    };
    draw(titleLines, kTitleColor);
    draw(textLines, kTextColor);
    return box;
}

} // namespace reluva
