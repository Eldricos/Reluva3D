// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's Harbinger commands for a game's folder as the engine sees it:
// its parts and files, what its data holds, and every conversation played
// through (STDS9H's test with the game's own data, as a command).
//
// A game folder is anything the launcher takes: a CD (or a copy of one),
// both CDs side by side, an install, or Reluva's import of them.

#include "common/headless_system.h"
#include "common/log.h"
#include "engines/stharbinger/detection.h"
#include "engines/stharbinger/formats/dialogue.h"
#include "engines/stharbinger/game/game.h"
#include "engines/stharbinger/harbinger.h"
#include "engines/stharbinger/platform.h"
#include "devtools/tool.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <random>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::stharbinger;
using namespace reluva::tool;

// The engine's options for the game in `folder`; false (said why) if
// there's none.
bool gameOptions(const char *folder, Options &options) {
    for (const GamePart &part : findGameParts(folder))
        options.paths.push_back(part.folder.string());
    if (options.paths.empty()) {
        std::fprintf(stderr, "%s: no part of Harbinger found (a CD, both CDs or an install)\n", folder);
        return false;
    }
    return true;
}

// Runs `fn` on the game, reporting a fault in its data as the engine does;
// with the translation pack in `pack`, if not empty.
template<class Fn>
int withGame(const char *folder, Fn fn, const std::filesystem::path &pack = {}) {
    Options options;
    if (!gameOptions(folder, options))
        return 1;
    options.translation = pack;
    if (!pack.empty())
        options.translationFolder = std::filesystem::temp_directory_path() /
                                    ("reluva-stharbinger-tool-" + std::to_string(std::random_device()())) /
                                    "translation";
    struct Cleanup {
        std::filesystem::path folder;
        ~Cleanup() {
            std::error_code ec;
            if (!folder.empty())
                std::filesystem::remove_all(folder.parent_path(), ec);
        }
    } cleanup{options.translationFolder};
    HeadlessSystem system;
    Platform platform(system, nullptr, {});
    try {
        Harbinger engine(&platform, options);
        engine.initResources();
        return fn(engine);
    } catch (const FatalError &e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
}

// The parts of the game in a folder, and every file the engine can read,
// by the name the game uses.
int cmdFiles(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool stharbinger files <game folder>\n");
        return 2;
    }
    const auto parts = findGameParts(argv[2]);
    if (parts.empty()) {
        std::fprintf(stderr, "%s: no part of Harbinger found\n", argv[2]);
        return 1;
    }
    for (const GamePart &p : parts)
        std::printf("part: %s (%s%s%s%s)\n", p.folder.string().c_str(),
                    p.disc >= 0 ? ("disc " + std::to_string(p.disc + 1)).c_str() : "no CD",
                    p.scripts ? ", scripts" : "", p.data ? ", data" : "", p.exe ? ", DEEP.EXE" : "");
    // As the engine searches them, without needing the scene scripts.
    Resources resources;
    for (const GamePart &p : parts)
        resources.addGamePath(p.folder.string());
    const SearchSet &set = resources.getSearchSet();
    for (const std::string &name : set.list()) {
        const Archive *a = set.find(name);
        std::printf("%-48s %s\n", name.c_str(), a ? a->describe().c_str() : "");
    }
    return 0;
}

// What the game's data holds: its scenes (with how many of their
// backgrounds, animations and sounds are found), its dialogues and credits.
int cmdInfo(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool stharbinger info <game folder>\n");
        return 2;
    }
    return withGame(argv[2], [](Harbinger &engine) {
        engine.printInfo();
        return 0;
    });
}

// Plays every conversation `runs` times, picking replies at random (from
// seeds 1, 2, ...), as far as each goes without the player: a conversation
// is stuck if it neither ends nor asks for 200 s of game time. With a
// translation pack, the labels shown are counted, and those in brackets
// (a made-up pack's).
int cmdConversations(int argc, char **argv) {
    if (argc < 3 || argc > 5) {
        std::fprintf(stderr, "usage: reluva-tool stharbinger conversations <game folder> [runs] [translation pack]\n");
        return 2;
    }
    const int runs = argc >= 4 ? std::max(1, std::atoi(argv[3])) : 3;
    const std::filesystem::path pack = argc == 5 ? argv[4] : "";
    return withGame(
        argv[2],
        [runs, translated = !pack.empty()](Harbinger &engine) {
            int played = 0;
            int stuck = 0;
            int menus = 0;
            int labels = 0;
            int bracketed = 0;
            for (int seed = 1; seed <= runs; seed++) {
                std::srand(unsigned(seed));
                Game game(&engine);
                for (int d = 0; d < kNumDialogues; d++) {
                    if (!game.debugTalk(getDialogueName(d)))
                        continue;
                    played++;
                    int steps = 0;
                    int lastMenu = 0;
                    while (game.isConversationActive() && steps < 20000 && steps - lastMenu < 10000) {
                        const std::vector<std::string> menu = game.getMenuLabels();
                        if (!menu.empty()) {
                            menus++;
                            labels += int(menu.size());
                            bracketed += int(std::count_if(menu.begin(), menu.end(),
                                                           [](const std::string &l) { return l.starts_with('['); }));
                            lastMenu = steps;
                            game.pickMenuEntry(std::rand() % int(menu.size()));
                        }
                        game.runSteps(1);
                        steps++;
                    }
                    if (game.isConversationActive() && steps - lastMenu >= 10000) {
                        std::printf("%s did not end (run %d)\n", getDialogueName(d), seed);
                        stuck++;
                    }
                }
            }
            std::printf("%d conversations played, %d menus, %d stuck\n", played, menus, stuck);
            if (translated)
                std::printf("%d labels shown, %d of them in brackets\n", labels, bracketed);
            return played > 0 && stuck == 0 ? 0 : 1;
        },
        pack);
}

// The screen as a PPM, and a checksum of its pixels for a record.
std::string shot(const Game &game, const std::filesystem::path &file) {
    const Surface &screen = game.getScreen();
    std::string ppm = "P6\n" + std::to_string(screen.w) + " " + std::to_string(screen.h) + "\n255\n";
    uint64_t sum = 1469598103934665603ull;
    for (int y = 0; y < screen.h; y++)
        for (int x = 0; x < screen.w; x++) {
            const uint8_t index = *draw::at(screen, x, y);
            sum = (sum ^ index) * 1099511628211ull;
            uint8_t rgb[3];
            game.getPalette().getColor(index, rgb[0], rgb[1], rgb[2]);
            ppm.append(reinterpret_cast<const char *>(rgb), 3);
        }
    std::FILE *out = std::fopen(file.string().c_str(), "wb");
    if (out) {
        std::fwrite(ppm.data(), 1, ppm.size(), out);
        std::fclose(out);
    }
    char hex[17];
    std::snprintf(hex, sizeof hex, "%016llx", static_cast<unsigned long long>(sum));
    return hex;
}

// Shots of each kind of text: a conversation's reply menu (COM010's, the
// computer's directions), the game menu's question for a new game, and the
// credits, with a translation pack if given.
int cmdShots(int argc, char **argv) {
    if (argc != 4 && argc != 5) {
        std::fprintf(stderr, "usage: reluva-tool stharbinger shots <game folder> <out folder> [translation pack]\n");
        return 2;
    }
    const std::filesystem::path out = argv[3];
    std::error_code ec;
    std::filesystem::create_directories(out, ec);
    return withGame(
        argv[2],
        [&out](Harbinger &engine) {
            Game game(&engine);
            if (!game.debugTalk("COM010")) {
                std::fprintf(stderr, "COM010 doesn't start\n");
                return 1;
            }
            for (int steps = 0; steps < 20000 && game.getMenuLabels().empty(); steps++)
                game.runSteps(1);
            if (game.getMenuLabels().empty()) {
                std::fprintf(stderr, "COM010 asks nothing\n");
                return 1;
            }
            game.runSteps(1);
            std::printf("menu: %zu labels, %s\n", game.getMenuLabels().size(), shot(game, out / "menu.ppm").c_str());
            Game menu(&engine);
            menu.start(0);
            menu.runSteps(1);
            menu.showMenu();
            menu.pressMenuButton(0);
            menu.runSteps(1);
            std::printf("new game?: %s\n", shot(menu, out / "confirm.ppm").c_str());
            menu.answerMenu(false);
            menu.pressMenuButton(10);
            menu.runSteps(250);
            std::printf("credits: %s\n",
                        menu.isCreditsActive() ? shot(menu, out / "credits.ppm").c_str() : "not shown");
            return 0;
        },
        argc == 5 ? std::filesystem::path(argv[4]) : std::filesystem::path());
}

const Commands kCommands(
    "stharbinger",
    {
        {"files", "<game folder>",
         "the game's parts in a folder (CDs, an install), and every file the engine reads from them, with where "
         "it comes from (a folder, or an archive such as SSE.ALL)",
         cmdFiles},
        {"info", "<game folder>",
         "the scenes (with the backgrounds, animations and sounds found for each), the dialogues and the credits",
         cmdInfo},
        {"conversations", "<game folder> [runs] [translation pack]",
         "play every conversation through [runs] times (3), picking replies at random, with a translation pack if "
         "given; fails if one gets stuck",
         cmdConversations},
        {"shots", "<game folder> <out folder> [translation pack]",
         "pictures of a conversation's reply menu, the game menu's question and the credits (PPM), and their "
         "checksums, with a translation pack if given",
         cmdShots},
    });

} // namespace
