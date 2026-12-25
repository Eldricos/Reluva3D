// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/keen/pages/items.h"

#include "engines/keen/dos_screen.h"
#include "graphics/font.h"

#include <algorithm>
#include <cstddef>
#include <utility>

namespace reluva::keen {

namespace {

constexpr int kFirstGalaxy = 4;

} // namespace

Error listItems(const std::filesystem::path &dir, int episode, std::vector<ItemList> &out) {
    out.clear();
    return episode < kFirstGalaxy ? listVorticons(dir, episode, out) : listGalaxy(dir, episode, out);
}

Item look(std::string name, std::string detail, std::function<Shown()> show) {
    Item item;
    item.name = std::move(name);
    item.detail = std::move(detail);
    item.show = std::move(show);
    return item;
}

Shown contactSheet(const std::vector<Picture> &pictures, int columns, bool numbered) {
    int width = 0;
    int height = 0;
    for (const Picture &picture : pictures) {
        width = std::max(width, picture.width);
        height = std::max(height, picture.height);
    }
    const int rows = (int(pictures.size()) + columns - 1) / columns;
    Shown shown;
    shown.picture = {width * columns, height * rows,
                     std::vector<uint8_t>(size_t(width * columns * height * rows), kClear)};
    for (size_t i = 0; i < pictures.size(); ++i) {
        const Picture &from = pictures[i];
        const int left = int(i) % columns * width;
        const int top = int(i) / columns * height;
        for (int y = 0; y < from.height; ++y)
            std::copy_n(from.pixels.begin() + ptrdiff_t(y) * from.width, from.width,
                        shown.picture.pixels.begin() + ptrdiff_t(top + y) * shown.picture.width + left);
        if (numbered)
            shown.labels.push_back({left, top, std::to_string(i)});
    }
    return shown;
}

Shown showDosScreen(std::span<const uint8_t> screen) {
    if (screen.empty())
        return {};
    constexpr int kWidth = kDosColumns * font::kAdvance;
    constexpr int kHeight = kDosRows * font::kLineHeight;
    Surface letters;
    letters.create(kWidth, kHeight, PixelFormat::kRGBA32);
    for (int row = 0; row < kDosRows; ++row) {
        std::string text = dosRow(screen, row);
        // The viewer's font hasn't the lines and corners of their boxes.
        for (char &c : text)
            if (c < ' ' || c > '~')
                c = c == 0 || uint8_t(c) == 0xff ? ' ' : '#';
        font::drawText(letters, 0, row * font::kLineHeight, text, {255, 255, 255});
    }
    Shown shown;
    shown.picture = {kWidth, kHeight, {}};
    for (int y = 0; y < kHeight; ++y)
        for (int x = 0; x < kWidth; ++x) {
            const int cell = y / font::kLineHeight * kDosColumns + x / font::kAdvance;
            const uint8_t colors = screen[size_t(cell) * 2 + 1];
            const bool ink = letters.row(y)[ptrdiff_t(x) * 4] != 0;
            shown.picture.pixels.push_back(uint8_t(ink ? colors & 15 : colors >> 4 & 7)); // the top bit blinks
        }
    return shown;
}

} // namespace reluva::keen
