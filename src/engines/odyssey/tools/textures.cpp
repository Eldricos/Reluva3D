// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command for a texture: its header, layers and TXI,
// and a level written as a PNG to look at.

#include "devtools/tool.h"
#include "engines/odyssey/formats/tpc.h"
#include "image/image.h"

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::tool;
using odyssey::TPC;
using odyssey::TXI;

int cmdTexture(int argc, char **argv) {
    if (argc != 3 && argc != 4 && argc != 6) {
        std::fprintf(stderr, "usage: reluva-tool odyssey texture <file.tpc> [<out.png> [<layer> <level>]]\n");
        return 2;
    }
    Bytes data;
    if (!readFile(argv[2], data)) {
        std::fprintf(stderr, "%s can't be read\n", argv[2]);
        return 1;
    }
    TPC tpc;
    if (Error err = tpc.load(data)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    std::printf("%s, %d x %d, %zu layer%s%s of %zu levels, alpha mean %g\n", TPC::name(tpc.format()), tpc.width(),
                tpc.height(), tpc.layers().size(), tpc.layers().size() == 1 ? "" : "s", tpc.cube() ? " (cube)" : "",
                tpc.layers()[0].size(), double(tpc.alphaMean()));
    for (const TXI::Line &line : tpc.txi().lines()) {
        std::string text = line.keyword;
        for (const std::string &v : line.values)
            text += " " + v;
        if (!line.numbers.empty())
            text += " (" + std::to_string(line.numbers.size()) + " lines of numbers)";
        std::printf("  %s\n", text.c_str());
    }
    if (argc == 3)
        return 0;
    const size_t layer = argc == 6 ? size_t(std::strtoul(argv[4], nullptr, 10)) : 0;
    const size_t level = argc == 6 ? size_t(std::strtoul(argv[5], nullptr, 10)) : 0;
    image::Image picture;
    if (Error err = tpc.decode(layer, level, picture)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    const std::vector<uint8_t> png = image::encodePng(picture);
    std::ofstream out(argv[3], std::ios::binary);
    out.write(reinterpret_cast<const char *>(png.data()), std::streamsize(png.size()));
    if (!out) {
        std::fprintf(stderr, "%s can't be written\n", argv[3]);
        return 1;
    }
    return 0;
}

const Commands kCommands("odyssey",
                         {
                             {"texture", "<file.tpc> [<out.png> [<layer> <level>]]",
                              "a texture's format, size, layers and TXI; with a file, a level written as a PNG, "
                              "its top row first (layer and level 0 unless given)",
                              cmdTexture},
                         });

} // namespace
