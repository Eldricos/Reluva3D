// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Sparkal command for SCURK's tile set
// (docs/engines/sparkal/games/streets/formats/tiles.md).

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/sparkal/formats/tiles.h"
#include "image/image.h"

#include <array>
#include <cstdio>
#include <filesystem>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;
using reluva::sparkal::Tile;
using reluva::sparkal::TileSet;

// Each tile's number and sizes; given WinSCURK.EXE for its palette and a
// folder, each tile written there as a PNG, by its number and place.
int cmdTiles(int argc, char **argv) {
    if (argc != 3 && argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool sparkal tiles <TILES.DB> [<WINSCURK.EXE> <folder>]\n");
        return 2;
    }
    TileSet set;
    if (Error e = set.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    std::array<Color, 256> palette{};
    if (argc == 5) {
        std::vector<uint8_t> exe;
        if (!readFile(argv[3], exe)) {
            std::fprintf(stderr, "can't read %s\n", argv[3]);
            return 1;
        }
        if (Error e = sparkal::readScurkPalette(exe, palette)) {
            std::fprintf(stderr, "%s: %s\n", argv[3], e.message.c_str());
            return 1;
        }
        std::filesystem::create_directories(argv[4]);
    }
    std::printf("tiles: %zu\n", set.tiles().size());
    std::printf("  place number  its size  rows   unknown\n");
    for (size_t i = 0; i < set.tiles().size(); i++) {
        const Tile &t = set.tiles()[i];
        std::printf("  %5zu %6u %4d x %3d  %4d  %08x\n", i, t.id, t.width, t.height, t.picture.height, t.unknown);
        if (argc != 5 || t.picture.pixels.empty())
            continue;
        image::Image img;
        img.w = t.picture.width;
        img.h = t.picture.height;
        img.rgba.resize(t.picture.pixels.size() * 4);
        for (size_t p = 0; p < t.picture.pixels.size(); p++) {
            const Color c = palette[t.picture.pixels[p]];
            img.rgba[p * 4] = c.r;
            img.rgba[p * 4 + 1] = c.g;
            img.rgba[p * 4 + 2] = c.b;
            img.rgba[p * 4 + 3] = t.picture.pixels[p] == 0 ? 0 : 255;
        }
        // Two tiles share some numbers, so the place keeps the names apart.
        char name[32];
        std::snprintf(name, sizeof name, "%04u-%04zu.png", t.id, i);
        if (!writeFile(std::filesystem::path(argv[4]) / name, image::encodePng(img))) {
            std::fprintf(stderr, "can't write %s\n", name);
            return 1;
        }
    }
    return 0;
}

const Commands kCommands("sparkal", {
                                        {"tiles", "<TILES.DB> [<WINSCURK.EXE> <folder>]",
                                         "SCURK's tiles; with WinSCURK's palette, each written as a PNG", cmdTiles},
                                    });

} // namespace
