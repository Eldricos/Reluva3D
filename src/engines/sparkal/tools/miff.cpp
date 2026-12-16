// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Sparkal command for the scenarios and cars, Maxis MIFF
// files (docs/engines/sparkal/games/streets/formats/miff.md).

#include "common/bytes.h"
#include "devtools/tool.h"
#include "engines/sparkal/formats/scenario.h"

#include <cstdio>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::tool;
using reluva::sparkal::CarFile;
using reluva::sparkal::CityTile;
using reluva::sparkal::MiffChunk;
using reluva::sparkal::MiffFile;
using reluva::sparkal::Scenario;
using reluva::sparkal::ScenarioEvent;

// A chunk in a line: a number, a text, or its first bytes.
std::string brief(const MiffChunk &c) {
    if (c.data.size() == 4)
        return std::to_string(int32_t(readLE32(c.data.data())));
    bool text = c.data.size() > 1 && c.data.back() == 0;
    for (size_t i = 0; text && i + 1 < c.data.size(); i++)
        text = c.data[i] >= 32 || c.data[i] == '\n' || c.data[i] == '\r' || c.data[i] == '\t';
    if (text)
        return "\"" + std::string(c.data.begin(), c.data.end() - 1) + "\"";
    std::string out;
    char buf[4];
    for (size_t i = 0; i < c.data.size() && i < 24; i++) {
        std::snprintf(buf, sizeof buf, "%02x", c.data[i]);
        out += buf;
    }
    return c.data.size() > 24 ? out + "..." : out;
}

void printScenario(const Scenario &s) {
    std::printf("scenario: %s, in %s, starting at %d,%d\n", s.name().c_str(), s.city().c_str(), s.start().row,
                s.start().column);
    std::printf("checkpoints:");
    for (const CityTile &t : s.checkpoints())
        std::printf(" %d,%d", t.row, t.column);
    std::printf("\nevents: %zu\n", s.events().size());
    for (const ScenarioEvent &e : s.events()) {
        std::printf("  %4d kind %d:", e.number, e.kind);
        for (int32_t f : e.fields)
            std::printf(" %d", f);
        std::printf("  \"%s\" \"%s\" %s\n", e.message.c_str(), e.label.c_str(), e.sound.c_str());
    }
}

// A MIFF file's chunks; a scenario's or a car's fields as read.
int cmdMiff(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool sparkal miff <file.scn or file.car>\n");
        return 2;
    }
    MiffFile file;
    if (Error e = file.open(argv[2])) {
        std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
        return 1;
    }
    std::printf("MIFF %s %s, %zu chunks\n", file.family().c_str(), file.kind().c_str(), file.chunks().size());
    for (const MiffChunk &c : file.chunks())
        std::printf("  %s %5zu  %s\n", c.tag.c_str(), c.data.size(), brief(c).c_str());
    if (file.kind() == "STSC") {
        Scenario s;
        if (Error e = s.read(file)) {
            std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
            return 1;
        }
        printScenario(s);
    } else if (file.kind() == "SCAR") {
        CarFile car;
        if (Error e = car.read(file)) {
            std::fprintf(stderr, "%s: %s\n", argv[2], e.message.c_str());
            return 1;
        }
        std::printf("car: %s, worth $%d, %d miles, fuel %d of %d, %d weapons\n", car.plate().c_str(), car.value(),
                    car.mileage(), car.fuel(), car.tank(), car.weapons());
    }
    return 0;
}

const Commands kCommands("sparkal", {
                                        {"miff", "<file.scn or file.car>",
                                         "a MIFF file's chunks, and a scenario's or a car's fields as read", cmdMiff},
                                    });

} // namespace
