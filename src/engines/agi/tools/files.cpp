// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's AGI commands for a game's files.

#include "devtools/tool.h"
#include "engines/agi/formats/resources.h"

#include <cstdio>

namespace {

using namespace reluva;
using namespace reluva::agi;

int cmdResources(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool agi resources <game folder>\n");
        return 2;
    }
    Resources resources;
    if (const Error err = resources.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], err.message.c_str());
        return 1;
    }
    int damaged = 0;
    for (const ResourceType type : kResourceTypes) {
        size_t whole = 0;
        size_t bytes = 0;
        for (const ResourcePlace &place : resources.places(type)) {
            std::span<const uint8_t> data;
            if (const Error err = resources.find(type, place.number, data)) {
                std::printf("%s\n", err.message.c_str());
                ++damaged;
                continue;
            }
            std::printf("%-7s %3d  %s at %6u, %5zu bytes\n", resourceTypeName(type), place.number,
                        volumeName(place.volume).c_str(), unsigned(place.offset), data.size());
            ++whole;
            bytes += data.size();
        }
        std::printf("%s: %zu whole, %zu bytes\n", directoryName(type), whole, bytes);
    }
    std::printf("%d damaged\n", damaged);
    return damaged ? 1 : 0;
}

const tool::Commands kCommands("agi",
                               {
                                   {"resources", "<game folder>",
                                    "list every logic, picture, view and sound, checking each is whole", cmdResources},
                               });

} // namespace
