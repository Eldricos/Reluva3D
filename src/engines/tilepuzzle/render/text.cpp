// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/tilepuzzle/render/text.h"

#include "engines/tilepuzzle/render/art.h"
#include "graphics/font.h"

#include <algorithm>

namespace reluva::tilepuzzle::text {

namespace {

// How far into the text the first `columns` characters go, in bytes.
size_t bytesOf(std::string_view utf8, size_t columns) {
    size_t at = 0;
    for (; columns > 0 && at < utf8.size(); --columns) {
        ++at;
        while (at < utf8.size() && (uint8_t(utf8[at]) & 0xc0) == 0x80)
            ++at;
    }
    return at;
}

} // namespace

int width(std::string_view utf8, int scale) {
    return int(font::length(utf8)) * font::kAdvance * scale;
}

void draw(Surface &out, int x, int y, std::string_view utf8, uint8_t color, int scale) {
    const int w = width(utf8, scale);
    if (w == 0)
        return;
    // The font draws true colour only: what it covers is copied over.
    Surface mask;
    mask.create(w, font::kLineHeight * scale, PixelFormat::kRGBA32);
    font::drawText(mask, 0, 0, utf8, {255, 255, 255}, scale);
    for (int v = std::max(0, -y); v < std::min(mask.h, out.h - y); ++v)
        for (int u = std::max(0, -x); u < std::min(w, out.w - x); ++u)
            if (mask.row(v)[u * 4] != 0)
                out.row(y + v)[x + u] = color;
}

void drawCentred(Surface &out, int x, int y, std::string_view utf8, uint8_t color, int scale) {
    const int left = x - width(utf8, scale) / 2;
    draw(out, left + scale, y + scale, utf8, 0, scale);
    draw(out, left, y, utf8, color, scale);
}

std::string fitted(std::string_view utf8, int room) {
    if (width(utf8) <= room)
        return std::string(utf8);
    const int columns = std::max(0, room / font::kAdvance - 2);
    return std::string(utf8.substr(0, bytesOf(utf8, size_t(columns)))) + "..";
}

std::vector<std::pair<size_t, size_t>> wrappedAt(std::string_view utf8, int columns) {
    std::vector<std::pair<size_t, size_t>> lines;
    size_t at = 0;
    for (;;) {
        const std::string_view rest = utf8.substr(at);
        const size_t most = bytesOf(rest, size_t(columns));
        if (most == rest.size())
            break;
        const size_t space = rest.rfind(' ', most);
        const bool atSpace = space != std::string_view::npos && space > 0;
        lines.emplace_back(at, at + (atSpace ? space : most));
        at += atSpace ? space + 1 : most;
    }
    lines.emplace_back(at, utf8.size());
    return lines;
}

std::vector<std::string> wrapped(std::string_view utf8, int columns) {
    std::vector<std::string> lines;
    for (const auto &[begin, end] : wrappedAt(utf8, columns))
        lines.emplace_back(utf8.substr(begin, end - begin));
    return lines;
}

void message(Surface &out, const Rect &area, bool low, const std::vector<std::string> &lines, uint8_t fill,
             uint8_t edge) {
    const int height = int(lines.size()) * kLineHeight + 14;
    const int top = low ? area.bottom - 6 - height : area.top + 6;
    const Rect r(area.left + 12, top, area.right - 12, top + height);
    panel(out, r, fill, edge);
    for (size_t i = 0; i < lines.size(); ++i)
        draw(out, r.left + 10, r.top + 8 + int(i) * kLineHeight, lines[i], ega::kWhite);
}

void panel(Surface &out, const Rect &r, uint8_t fill, uint8_t edge) {
    draw::fillRect(out, r.left, r.top, r.width(), r.height(), fill);
    draw::frameRect(out, r.left + 1, r.top + 1, r.width() - 2, r.height() - 2, edge);
    draw::frameRect(out, r.left + 3, r.top + 3, r.width() - 6, r.height() - 6, edge);
}

} // namespace reluva::tilepuzzle::text
