// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's shared commands for finding and importing games, as the
// launcher does.

#include "devtools/tool.h"

#include "engines/registry.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {

using namespace reluva::tool;

// What the launcher finds in a folder (Add Game), and what it would
// import from one (Import Game), done here without the launcher: with a
// destination, the files are copied there.
int cmdDetect(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool detect <folder>\n");
        return 1;
    }
    const auto found = reluva::detectGames(argv[2]);
    for (const reluva::DetectedGame &g : found)
        std::printf("%s/%s: %s (%s, %s)\n", g.engineId.c_str(), g.gameId.c_str(), g.description.c_str(),
                    g.language.c_str(), g.platform.c_str());
    if (found.empty())
        std::printf("no game found\n");
    return found.empty() ? 1 : 0;
}

// Leaves the plans of the game with the ID `wanted`, or of the only one; false, having said why, if there's no telling.
bool chooseGame(std::vector<reluva::ImportPlan> &plans, const std::string &wanted) {
    auto games = reluva::importGames(std::move(plans));
    const auto chosen = std::ranges::find_if(games, [&](const std::vector<reluva::ImportPlan> &game) {
        return (wanted.empty() && games.size() == 1) ||
               std::ranges::any_of(game, [&](const reluva::ImportPlan &plan) { return plan.game.gameId == wanted; });
    });
    if (chosen != games.end()) {
        plans = std::move(*chosen);
        return true;
    }
    std::fprintf(stderr, "%s. Choose one with --game:\n",
                 wanted.empty() ? "several games found" : (wanted + " isn't one of the games found").c_str());
    for (const std::vector<reluva::ImportPlan> &game : games)
        std::fprintf(stderr, "  %-16s %s\n", game.front().game.gameId.c_str(), game.front().game.description.c_str());
    return false;
}

int cmdImport(int argc, char **argv) {
    constexpr const char *kUsage =
        "usage: reluva-tool import <source folder> [destination folder] [--game <id>] [--language <code>] "
        "[-patch file]...\n";
    if (argc < 3) {
        std::fputs(kUsage, stderr);
        return 1;
    }
    std::vector<std::string> patches;
    std::vector<std::string> positional;
    std::string game;
    std::string language;
    for (int i = 3; i < argc; ++i) {
        if (std::strcmp(argv[i], "-patch") == 0 && i + 1 < argc)
            patches.emplace_back(argv[++i]);
        else if (std::strcmp(argv[i], "--language") == 0 || std::strcmp(argv[i], "--game") == 0) {
            std::string &value = std::strcmp(argv[i], "--game") == 0 ? game : language;
            if (!value.empty() || i + 1 == argc || !argv[i + 1][0] || argv[i + 1][0] == '-') {
                std::fputs(kUsage, stderr);
                return 1;
            }
            value = argv[++i];
        } else
            positional.emplace_back(argv[i]);
    }
    auto plans = reluva::planImports(argv[2]);
    if (plans.empty()) {
        std::printf("nothing to import found in %s\n", argv[2]);
        return 1;
    }
    // Listing shows every game; copying takes one.
    if ((!game.empty() || !positional.empty()) && !chooseGame(plans, game))
        return 1;
    const auto choices = reluva::importLanguageChoices(plans);
    if (!language.empty()) {
        const auto selected = std::find_if(choices.begin(), choices.end(),
                                           [&](size_t index) { return plans[index].game.language == language; });
        if (selected == choices.end()) {
            std::fprintf(stderr, "%s is not an available import language", language.c_str());
            for (size_t n = 0; n < choices.size(); ++n)
                std::fprintf(stderr, "%s%s", n ? ", " : ". Choose from ", plans[choices[n]].game.language.c_str());
            std::fputc('\n', stderr);
            return 1;
        }
        reluva::ImportPlan plan = std::move(plans[*selected]);
        plans.clear();
        plans.push_back(std::move(plan));
    } else if (!choices.empty()) {
        std::printf("Import languages (default %s):", plans.front().game.language.c_str());
        for (size_t index : choices)
            std::printf(" %s", plans[index].game.language.c_str());
        std::fputc('\n', stdout);
    }
    for (const std::string &patch : patches) {
        std::string message;
        const reluva::MetaEngine *meta = reluva::findEngine(plans.front().game.engineId);
        if (!meta || !meta->addToImport(plans.front(), patch, message))
            std::printf("%s: %s\n", patch.c_str(), message.c_str());
    }
    for (const reluva::ImportPlan &plan : plans) {
        std::printf("%s: %zu files, %.1f MB\n", plan.game.description.c_str(), plan.files.size(),
                    double(plan.totalBytes()) / (1024 * 1024));
        for (const std::string &note : plan.notes)
            std::printf("  %s\n", note.c_str());
        if (!plan.incomplete.empty())
            std::printf("  %s\n", plan.incomplete.c_str());
        for (const reluva::ImportPlan::File &f : plan.files) {
            std::string where;
            if (f.packed)
                where = " (packed at " + std::to_string(f.packed->offset) + ")";
            else if (f.archiveFile)
                where = " (packed at " + std::to_string(f.archiveFile->offset) + ")";
            else if (f.cabinetFile)
                where = " (file " + std::to_string(*f.cabinetFile) + ")";
            std::printf("  %-28s <- %s%s\n", f.to.c_str(), f.from.generic_string().c_str(), where.c_str());
        }
    }
    if (positional.empty())
        return 0;
    const std::string dest = positional.front();
    int lastPercent = -1;
    if (reluva::Error err = reluva::runImport(plans.front(), dest, [&](uint64_t done, uint64_t total) {
            const int percent = total ? int(done * 100 / total) : 100;
            if (percent / 10 != lastPercent / 10)
                std::printf("  %d%%\n", percent);
            lastPercent = percent;
            return true;
        })) {
        std::fprintf(stderr, "import: %s\n", err.message.c_str());
        return 1;
    }
    std::printf("imported to %s; found there:\n", dest.c_str());
    std::string destArg = dest;
    char *detectArgs[] = {argv[0], argv[1], destArg.data()};
    return cmdDetect(3, detectArgs);
}

const Commands kCommands("",
                         {
                             {"detect", "<folder>", "what the launcher finds in a folder (Add Game)", cmdDetect},
                             {"import",
                              "<source folder> [destination folder] [--game <id>] [--language <code>] [-patch file]...",
                              "import a game as Import Game does: list what a folder holds to import, or copy it to a "
                              "destination, applying patches",
                              cmdImport},
                         });

} // namespace
