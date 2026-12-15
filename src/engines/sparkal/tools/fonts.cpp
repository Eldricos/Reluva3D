// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Sparkal command for the bitmap fonts
// (docs/engines/sparkal/games/streets/formats/fonts.md).

#include "devtools/tool.h"
#include "engines/sparkal/formats/font.h"

#include <algorithm>
#include <cstdio>

namespace {

using namespace reluva;
using namespace reluva::tool;
using reluva::sparkal::BitmapFont;
using reluva::sparkal::FontGlyph;

// A font's header, its characters' sizes in brief, and each rectangle.
int cmdFont(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool sparkal font <file.DEF>\n");
        return 2;
    }
    BitmapFont font;
    if (Error e = font.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    int narrow = 1 << 30;
    int wide = 0;
    int tall = 0;
    for (const FontGlyph &g : font.glyphs()) {
        narrow = std::min(narrow, g.width());
        wide = std::max(wide, g.width());
        tall = std::max(tall, g.height());
    }
    std::printf("name: %s\npitch: %d\nheight: %d\ncharacters: %zu from %d\nbitmap: %s, %d x %d\n", font.name().c_str(),
                font.pitch(), font.height(), font.glyphs().size(), font.first(), font.bitmapName().c_str(),
                font.bitmap().surface.w, font.bitmap().surface.h);
    std::printf("widths %d to %d, the tallest %d\n", narrow, wide, tall);
    for (size_t i = 0; i < font.glyphs().size(); i++) {
        const FontGlyph &g = font.glyphs()[i];
        std::printf("  %3zu: %3d,%3d to %3d,%3d\n", font.first() + i, g.left, g.top, g.right, g.bottom);
    }
    return 0;
}

const Commands kCommands("sparkal",
                         {
                             {"font", "<file.DEF>", "a bitmap font's header and its characters' rectangles", cmdFont},
                         });

} // namespace
