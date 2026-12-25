// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero scripts: reads every compiled script of the game.

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/script/host.h"
#include "engines/zero/swbf/files.h"

#include <cstdio>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

int cmdScripts(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool zero scripts <game folder>\n");
        return 2;
    }
    const auto dir = fs::findDirectory(argv[2], swbf::kDataFolder);
    Catalog catalog;
    if (Error err = dir ? catalog.open(*dir) : Error::fail(std::string("No ") + swbf::kDataFolder)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    int read = 0;
    int bad = 0;
    for (const CatalogEntry &entry : catalog.entries()) {
        if (entry.tag != tag("scr_"))
            continue;
        LoadedChunk chunk;
        Error err = catalog.load(entry, chunk);
        if (!err)
            err = ScriptHost::check(chunk.chunk());
        ++(err ? bad : read);
        std::printf("%s%s%s\n", entry.name.c_str(), err ? ": " : "", err.message.c_str());
    }
    std::printf("%d scripts read, %d couldn't be\n", read, bad);
    return bad == 0 ? 0 : 1;
}

const Commands kCommands("zero", {{"scripts", "<game folder>", "read every compiled script", cmdScripts}});

} // namespace
