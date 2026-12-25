// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's shared commands for DOS programs (common/lzexe.h).

#include "common/lzexe.h"
#include "common/stream.h"
#include "devtools/tool.h"

#include <cstdio>

namespace {

using namespace reluva::tool;

int cmdUnlzexe(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool unlzexe <program> [output]\n");
        return 2;
    }
    Bytes file;
    if (!readFile(argv[2], file))
        return 1;
    reluva::DosProgram program;
    if (const reluva::Error e = reluva::unpackLzexe(file, program)) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    const Bytes out = reluva::writeDosProgram(program);
    std::printf("%s: %zu bytes, from %zu; %zu once loaded, %zu relocations, starting at %04x:%04x\n", argv[2],
                out.size(), file.size(), program.image.size(), program.relocations.size(), program.entry.segment,
                program.entry.offset);
    if (argc > 3 && !reluva::writeFile(argv[3], out)) {
        std::fprintf(stderr, "can't write %s\n", argv[3]);
        return 1;
    }
    return 0;
}

const Commands kCommands("", {
                                 {"unlzexe", "<program> [output]",
                                  "unpack a DOS program packed by LZEXE, for a disassembler to read", cmdUnlzexe},
                             });

} // namespace
