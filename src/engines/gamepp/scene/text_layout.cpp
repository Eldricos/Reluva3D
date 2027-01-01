// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/gamepp/scene/text_layout.h"

#include <algorithm>

namespace reluva::gamepp {

namespace {

// Between characters, as a share of their height (0x7d366c).
constexpr float kGap = 2.0f / 37.0f;
constexpr const char *kBreaks = " \t\n";

// A character the font hasn't is a space (0x692d10).
const GameFont::Character &characterOf(const GameFont &font, char c) {
    const uint32_t i = uint8_t(c) - GameFont::kFirst;
    return font.characters[uint8_t(c) >= GameFont::kFirst && i < GameFont::kCount ? i : 0];
}

int32_t widthOf(const GameFont &font, char c, float scale) {
    return int32_t(float(characterOf(font, c).width) * scale);
}

// A line's width as the breaking of lines measures it: in whole numbers (0x693240).
int32_t measured(const GameFont &font, const std::string &text, size_t from, size_t to, float scale) {
    int32_t width = 0;
    for (size_t i = from; i < to; ++i)
        width = int32_t(float(width + widthOf(font, text[i], scale)) + 2 * scale);
    return width;
}

struct Line {
    size_t from = 0;
    size_t to = 0;
};

// Broken at the last space that fits, or inside a word too long by itself,
// whose next letter is then lost as a space would be (0x4db590).
std::vector<Line> linesOf(const GameFont &font, const std::string &text, int32_t width, float scale) {
    std::vector<Line> out;
    size_t start = 0;
    size_t space = 0;
    size_t at = 0;
    while (start < text.size()) {
        at = std::min(text.size(), text.find_first_of(kBreaks, at + 1));
        if (space > start && measured(font, text, start, at, scale) > width) {
            out.push_back({start, space});
            start = space + 1;
        }
        const bool fits = measured(font, text, start, at, scale) <= width;
        if (fits && at < text.size() && text[at] != '\n') {
            space = at;
            continue;
        }
        while (at > start && measured(font, text, start, at, scale) > width)
            --at;
        out.push_back({start, at});
        start = at + 1;
    }
    return out;
}

std::vector<Line> linesOf(const GameFont &font, const std::string &text, const TextLayout &how) {
    return how.wrapWidth ? linesOf(font, text, *how.wrapWidth, how.scaleX) : std::vector<Line>{{0, text.size()}};
}

// From one line to the next.
int32_t stepOf(const GameFont &font, const TextLayout &how) {
    return int32_t(float(int32_t(float(font.height) * how.scaleY)) + 2 * how.scaleY);
}

} // namespace

int32_t heightOfText(const GameFont &font, const std::string &text, const TextLayout &how) {
    return int32_t(linesOf(font, text, how).size()) * stepOf(font, how);
}

std::vector<TextQuad> layText(const GameFont &font, const std::string &text, float x, float y, const TextLayout &how) {
    std::vector<TextQuad> out;
    if (how.scaleX == 0 || how.scaleY == 0)
        return out;
    const std::vector<Line> lines = linesOf(font, text, how);
    const float height = float(font.height);
    const float gap = height * how.scaleX * kGap;
    const auto step = float(stepOf(font, how));
    for (const Line &line : lines) {
        float left = x;
        for (size_t i = line.from; i < line.to; ++i) {
            const GameFont::Character &c = characterOf(font, text[i]);
            TextQuad q;
            q.picture = c.picture;
            q.on = {left, y, left + float(c.width) * how.scaleX, y + height * how.scaleY};
            left += float(widthOf(font, text[i], how.scaleX)) + gap;
            if (c.picture < 0)
                continue;
            const std::array<float, 4> whole = q.on;
            if (how.clip) {
                const TextRect &r = *how.clip;
                q.on = {std::max(q.on[0], float(r[0])), std::max(q.on[1], float(r[1])), std::min(q.on[2], float(r[2])),
                        std::min(q.on[3], float(r[3]))};
                if (q.on[0] >= q.on[2] || q.on[1] >= q.on[3])
                    continue;
            }
            q.from = {float(c.x) + (q.on[0] - whole[0]) / how.scaleX, float(c.y) + (q.on[1] - whole[1]) / how.scaleY,
                      float(c.x) + (q.on[2] - whole[0]) / how.scaleX, float(c.y) + (q.on[3] - whole[1]) / how.scaleY};
            out.push_back(q);
        }
        y += step;
    }
    return out;
}

std::array<int32_t, 2> sizeOfText(const GameFont &font, const std::string &text, float scaleX, float scaleY) {
    const float gap = float(font.height) * scaleX * kGap;
    float width = 0;
    for (size_t i = 0; i < text.size(); ++i)
        width += float(widthOf(font, text[i], scaleX)) + (i + 1 < text.size() ? gap : 0);
    return {int32_t(width), int32_t(float(font.height) * scaleY)};
}

} // namespace reluva::gamepp
