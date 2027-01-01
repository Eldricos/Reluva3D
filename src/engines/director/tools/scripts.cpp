// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Director command for scripts: Lingo's bytecode as text.

#include "common/text.h"
#include "devtools/tool.h"
#include "engines/director/formats/cast.h"
#include "engines/director/formats/script.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::director;

void printNames(const char *what, const std::vector<std::string> &names) {
    if (names.empty())
        return;
    std::printf("  %s", what);
    for (size_t i = 0; i < names.size(); ++i)
        std::printf("%s %s", i ? "," : "", text::windows1252ToUtf8(names[i]).c_str());
    std::printf("\n");
}

int cmdScripts(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        std::fprintf(stderr, "usage: reluva-tool director scripts <file.dxr|file.cxt> [handler]\n");
        return 2;
    }
    Cast cast;
    ScriptList list;
    Error err = cast.open(argv[2]);
    if (!err)
        err = list.read(cast.file());
    if (err) {
        std::fprintf(stderr, "%s %s\n", argv[2], err.message.c_str());
        return 1;
    }
    bool found = argc == 3;
    for (const Script &script : list.scripts()) {
        if (argc == 3) {
            std::printf("script %u%s", script.number, script.isMovies ? ", the movie's" : "");
            for (const Member &member : cast.members())
                if (member.script == script.number)
                    std::printf(", of %s %d \"%s\"", kindName(member.kind).c_str(), member.number,
                                text::windows1252ToUtf8(member.name).c_str());
            std::printf("\n");
            printNames("property", script.properties);
            printNames("global", script.globals);
        }
        for (const Handler &handler : script.handlers) {
            if (argc == 4 && !text::equalsIgnoreCase(handler.name, argv[3]))
                continue;
            found = true;
            for (const std::string &line : disassemble(list, script, handler))
                std::printf("  %s\n", text::windows1252ToUtf8(line).c_str());
        }
    }
    if (!found)
        std::fprintf(stderr, "%s has no handler %s\n", argv[2], argv[3]);
    return found ? 0 : 1;
}

const tool::Commands kCommands(
    "director",
    {
        {"scripts", "<file.dxr|file.cxt> [handler]",
         "list the scripts of a file with their handlers' instructions, or the handlers of one name", cmdScripts},
    });

} // namespace
