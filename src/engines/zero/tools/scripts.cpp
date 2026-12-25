// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool zero scripts: reads every compiled script of the game.

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/zero/formats/catalog.h"
#include "engines/zero/script/host.h"
#include "engines/zero/swbf/files.h"
#include "engines/zero/swbf/mission_script.h"

#include <cstdio>

using namespace reluva;
using namespace reluva::tool;
using namespace reluva::zero;

namespace {

constexpr const char *kMissions = "mission.lvl";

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
    std::vector<std::string> missions;
    for (const CatalogEntry &entry : catalog.entries()) {
        if (entry.tag != tag("scr_"))
            continue;
        LoadedChunk chunk;
        Error err = catalog.load(entry, chunk);
        if (!err)
            err = ScriptHost::check(chunk.chunk());
        ++(err ? bad : read);
        if (fs::toLower(catalog.files()[entry.file]) == kMissions)
            missions.push_back(entry.name);
        std::printf("%s%s%s\n", entry.name.c_str(), err ? ": " : "", err.message.c_str());
    }
    int wrong = 0;
    for (const std::string &name : missions) {
        MissionSetup setup;
        const Error err = swbf::readMission(catalog, name, setup);
        wrong += err ? 1 : 0;
        std::printf("%s:%s%s\n", name.c_str(), err ? " " : "", err.message.c_str());
        for (size_t i = 1; i < kTeams; ++i) {
            const TeamSetup &team = setup.teams[i];
            if (!team.classes.empty())
                std::printf("  %zu: %s, %zu classes, %d at once of %d%s%s\n", i, team.name.c_str(), team.classes.size(),
                            team.units, team.reinforcements, team.hero.empty() ? "" : ", and ", team.hero.c_str());
        }
    }
    std::printf("%zu missions set up, %d of them wrong\n", missions.size(), wrong);
    std::printf("%d scripts read, %d couldn't be\n", read, bad);
    return bad == 0 && wrong == 0 ? 0 : 1;
}

const Commands kCommands("zero", {{"scripts", "<game folder>", "read every compiled script, and set every mission up",
                                   cmdScripts}});

} // namespace
