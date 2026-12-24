// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool stacademy keys: the game's keys as the launcher sees them
// (docs/engines/stacademy/systems/controls.md).

#include "devtools/tool.h"
#include "engines/stacademy/formats/dat.h"
#include "engines/stacademy/game/controls.h"

#include "common/fs.h"
#include "common/stream.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::stacademy;

std::string joined(const std::vector<std::string> &tokens) {
    std::string all;
    for (const std::string &token : tokens)
        all += (all.empty() ? "" : " ") + token;
    return all.empty() ? "none" : all;
}

int cmdKeys(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool stacademy keys <game folder> [custom.kbf]\n");
        return 2;
    }
    std::vector<uint8_t> bytes;
    if (argc > 3) {
        if (!readFile(argv[3], bytes)) {
            std::fprintf(stderr, "can't read %s\n", argv[3]);
            return 1;
        }
    } else {
        DatArchive data;
        const auto file = fs::findFile(argv[2], "data.dat");
        if (!file || data.open(*file) || data.read("default.kbf", bytes)) {
            std::fprintf(stderr, "no default.kbf in %s\n", argv[2]);
            return 1;
        }
    }
    KeyFile keys;
    if (!keys.parse(bytes)) {
        std::fprintf(stderr, "not a key file\n");
        return 1;
    }
    int changed = 0;
    for (const Command &command : commands()) {
        std::vector<std::string> tokens;
        const bool whole = keys.keysOf(command.number, tokens);
        const bool same = whole && tokens == command.keys;
        changed += !same;
        std::printf("%3d %-28s %s%s%s\n", command.number, command.label, joined(tokens).c_str(),
                    whole ? "" : " and one the launcher can't name", same ? "" : " (not the launcher's default)");
    }
    std::printf("%d not the launcher's defaults; written back, the file is %s\n", changed,
                keys.write() == bytes ? "the same" : "different");
    return 0;
}

const reluva::tool::Commands
    kCommands("stacademy",
              {
                  {"keys", "<game folder> [custom.kbf]",
                   "list the game's commands and their keys, from its default.kbf or the file given", cmdKeys},
              });

} // namespace
