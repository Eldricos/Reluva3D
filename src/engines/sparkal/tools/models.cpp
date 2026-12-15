// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Sparkal command for the models, Maxis's .MAX files
// (docs/engines/sparkal/games/streets/formats/max.md).

#include "devtools/tool.h"
#include "engines/sparkal/formats/max.h"

#include <cstdio>
#include <map>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::tool;
using reluva::sparkal::MaxFace;
using reluva::sparkal::MaxFile;
using reluva::sparkal::MaxObject;

// Each model in a line: its id, names, points and faces; then how many
// faces of each type the file has.
int cmdModels(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool sparkal models <file.MAX>\n");
        return 2;
    }
    MaxFile file;
    if (Error e = file.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    std::printf("%s: %zu models\n", file.name().c_str(), file.objects().size());
    std::map<int, size_t> types;
    for (const MaxObject &o : file.objects()) {
        std::printf("  %4u %-16s %-24s %5zu points %5zu faces  radius %.1f\n", o.id, o.name.c_str(), o.label.c_str(),
                    o.points.size(), o.faces.size(), o.radius / 65536.0);
        for (const MaxFace &f : o.faces)
            types[f.type]++;
    }
    std::printf("faces by type:");
    for (const auto &[type, n] : types)
        std::printf(" %d: %zu;", type, n);
    std::printf("\n");
    return 0;
}

const Commands kCommands("sparkal",
                         {
                             {"models", "<file.MAX>", "a model file's models, and its faces by type", cmdModels},
                         });

} // namespace
