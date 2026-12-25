// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Commander Keen commands for a game's files.

#include "common/fs.h"
#include "devtools/tool.h"
#include "engines/keen/detection.h"

#include <cstdio>
#include <filesystem>
#include <string>

namespace {

using namespace reluva;
using namespace reluva::tool;

// The games in a folder, or the one asked for, and how each of its files compares with the release Reluva knows.
int cmdFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool keen files <game folder> [game id]\n");
        return 2;
    }
    const std::filesystem::path dir = argv[2];
    const std::string wanted = argc > 3 ? argv[3] : "";
    size_t listed = 0;
    size_t wrong = 0;
    for (const DetectedGame &detected : keen::detectGames("keen", dir)) {
        const keen::Game *game = keen::findGame(detected.gameId);
        if (!game || (!wanted.empty() && wanted != detected.gameId))
            continue;
        ++listed;
        std::printf("%s: %s\n", detected.gameId.c_str(), detected.description.c_str());
        size_t whole = 0;
        for (const keen::ReleaseFile &file : game->files) {
            const auto path = fs::findFile(dir, file.name);
            const std::string problem = path ? keen::wholeFileTest(file)(*path) : "is missing";
            std::printf("%8llu  %-12s  %s\n", static_cast<unsigned long long>(file.size), file.name,
                        problem.empty() ? "whole" : problem.c_str());
            whole += problem.empty();
        }
        std::printf("%zu of %zu files whole\n", whole, game->files.size());
        wrong += game->files.size() - whole;
    }
    if (listed == 0)
        std::fprintf(stderr, "%s isn't in %s\n", wanted.empty() ? "Commander Keen" : wanted.c_str(), argv[2]);
    return listed == 0 || wrong ? 1 : 0;
}

int cmdVerify(int argc, char **argv) {
    if (argc < 4) {
        std::fprintf(stderr, "usage: reluva-tool keen verify <game folder> <game id>\n");
        return 2;
    }
    const Error err = keen::verifyGameFiles(argv[3], argv[2]);
    std::printf("%s\n", err ? err.message.c_str() : "nothing wrong");
    return err ? 1 : 0;
}

const Commands kCommands("keen", {
                                     {"files", "<game folder> [game id]",
                                      "compare each game's files with the release Reluva knows", cmdFiles},
                                     {"verify", "<game folder> <game id>",
                                      "what the launcher's Verify Game Files says of a game", cmdVerify},
                                 });

} // namespace
