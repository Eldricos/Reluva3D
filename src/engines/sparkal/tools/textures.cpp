// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Sparkal command for Maxis's texture files
// (docs/engines/sparkal/games/streets/formats/textures.md).

#include "common/stream.h"
#include "devtools/tool.h"
#include "engines/sparkal/formats/max.h"
#include "engines/sparkal/formats/textures.h"
#include "image/image.h"

#include <cstdio>
#include <filesystem>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::tool;
using reluva::sparkal::MaxFile;
using reluva::sparkal::Texture;
using reluva::sparkal::TextureFile;

// Each picture's size; given a model file for its palette and a folder,
// each picture written there as a PNG, the palette's colour 0 left clear.
int cmdTextures(int argc, char **argv) {
    if (argc != 3 && argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool sparkal textures <file.BMP> [<model file.MAX> <folder>]\n");
        return 2;
    }
    TextureFile file;
    if (Error e = file.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    MaxFile models;
    if (argc == 5) {
        if (Error e = models.open(argv[3])) {
            std::fprintf(stderr, "%s: %s\n", argv[3], e.message.c_str());
            return 1;
        }
        std::filesystem::create_directories(argv[4]);
    }
    std::printf("pictures: %zu\n", file.textures().size());
    for (size_t i = 0; i < file.textures().size(); i++) {
        const Texture &t = file.textures()[i];
        std::printf("  %3zu: %4d x %4d\n", i, t.width, t.height);
        if (argc != 5)
            continue;
        image::Image img;
        img.w = t.width;
        img.h = t.height;
        img.rgba.resize(size_t(t.width) * size_t(t.height) * 4);
        for (size_t p = 0; p < t.pixels.size(); p++) {
            const Color c = models.palette()[t.pixels[p]];
            img.rgba[p * 4] = c.r;
            img.rgba[p * 4 + 1] = c.g;
            img.rgba[p * 4 + 2] = c.b;
            img.rgba[p * 4 + 3] = t.pixels[p] == 0 ? 0 : 255;
        }
        char name[32];
        std::snprintf(name, sizeof name, "%03zu.png", i);
        if (!writeFile(std::filesystem::path(argv[4]) / name, image::encodePng(img))) {
            std::fprintf(stderr, "can't write %s\n", name);
            return 1;
        }
    }
    return 0;
}

const Commands kCommands("sparkal",
                         {
                             {"textures", "<file.BMP> [<model file.MAX> <folder>]",
                              "a texture file's pictures; with a model file's palette, each written as a PNG",
                              cmdTextures},
                         });

} // namespace
