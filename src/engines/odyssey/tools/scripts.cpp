// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Odyssey command for compiled scripts: one disassembled.

#include "devtools/tool.h"
#include "engines/odyssey/formats/ncs.h"
#include "engines/odyssey/formats/nwscript.h"

#include <cstdio>
#include <string>

namespace {

using namespace reluva::tool;
using reluva::Error;
using reluva::odyssey::NCSScript;
using reluva::odyssey::NWScript;

// A compiled script, an instruction a line; with nwscript.nss, the
// routines named.
int cmdNCS(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool odyssey ncs <file.ncs> [nwscript.nss]\n");
        return 2;
    }
    Bytes data;
    if (!readFile(argv[2], data))
        return 1;
    NCSScript script;
    if (Error e = script.parse(data)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    NWScript routines;
    if (argc > 3) {
        Bytes text;
        if (!readFile(argv[3], text))
            return 1;
        if (Error e = routines.parse(std::string_view(reinterpret_cast<const char *>(text.data()), text.size()))) {
            std::fprintf(stderr, "%s: %s\n", argv[3], e.message.c_str());
            return 1;
        }
    }
    std::fputs(disassemble(script, argc > 3 ? &routines : nullptr).c_str(), stdout);
    return 0;
}

const Commands kCommands("odyssey",
                         {
                             {"ncs", "<file.ncs> [nwscript.nss]",
                              "disassemble a compiled script, an instruction a line; with nwscript.nss, naming "
                              "the routines",
                              cmdNCS},
                         });

} // namespace
