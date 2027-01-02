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
#include "common/random.h"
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
#include <set>
#include <string>
#include <string_view>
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
// with the translation pack in `pack`, if not empty, and the subtitles as
// `subtitles` says (off, on, speaker; empty: the game's way).
// With `saves`, if not empty, the folder the game saves in (none: it can't).
template<class Fn>
int withGame(const char *folder, Fn fn, const std::filesystem::path &pack = {}, const std::string &subtitles = {},
             const std::filesystem::path &saves = {}) {
    Options options;
    if (!gameOptions(folder, options))
        return 1;
    options.translation = pack;
    options.subtitles = subtitles;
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
    Platform platform(system, nullptr, saves);
    try {
        Harbinger engine(&platform, options);
        engine.initResources();
        return fn(engine, system);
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
        std::printf("part: %s (%s%s%s%s)\n", p.folder.generic_string().c_str(),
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
    return withGame(argv[2], [](Harbinger &engine, HeadlessSystem &) {
        engine.printInfo();
        return 0;
    });
}

// The arguments but `-subtitles <choice>`, which is taken out into `subtitles`; with no
// choice after it, "-", which isn't one.
std::vector<std::string> withoutSubtitles(int argc, char **argv, std::string &subtitles) {
    std::vector<std::string> out;
    for (int i = 0; i < argc; i++) {
        if (std::string_view(argv[i]) == "-subtitles")
            subtitles = i + 1 < argc ? argv[++i] : "-";
        else
            out.emplace_back(argv[i]);
    }
    return out;
}

// Plays every conversation `runs` times, picking replies at random (from
// seeds 1, 2, ...), as far as each goes without the player: a conversation
// is stuck if it neither ends nor asks for 200 s of game time. With a
// translation pack, the labels shown are counted, and those in brackets
// (a made-up pack's); with subtitles, the lines said, those told to the
// subtitles, and the lines shown over the picture, and those in brackets.
int cmdConversations(int argc, char **argv) {
    std::string subtitles;
    const std::vector<std::string> args = withoutSubtitles(argc, argv, subtitles);
    if (args.size() < 3 || args.size() > 5 || !validSubtitleChoice(subtitles)) {
        std::fprintf(stderr, "usage: reluva-tool stharbinger conversations <game folder> [runs] [translation pack] "
                             "[-subtitles off|on|speaker]\n");
        return 2;
    }
    const int runs = args.size() >= 4 ? std::max(1, std::atoi(args[3].c_str())) : 3;
    const std::filesystem::path pack = args.size() == 5 ? args[4] : "";
    return withGame(
        args[2].c_str(),
        [runs, translated = !pack.empty()](Harbinger &engine, HeadlessSystem &system) {
            int played = 0;
            int stuck = 0;
            int menus = 0;
            int labels = 0;
            int bracketed = 0;
            int said = 0;
            int told = 0;
            std::set<std::string> shown;
            Surface over;
            over.create(kScreenWidth, kScreenHeight, PixelFormat::kRGBA32);
            int drawn = 0;
            for (int seed = 1; seed <= runs; seed++) {
                std::mt19937 random{uint32_t(seed)};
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
                            game.pickMenuEntry(int(random::below(random, uint32_t(menu.size()))));
                        }
                        game.runSteps(1);
                        steps++;
                        if (const SubtitleTrack *track = engine.getSubtitles()) {
                            for (const ShownSubtitle &line : track->shown(game.getMillis()))
                                shown.insert(line.text);
                            // Drawn now and then, as the screen is shown.
                            if (steps % 50 == 0 && system.screenOverlay() && system.screenOverlay()(over))
                                drawn++;
                        }
                    }
                    if (game.isConversationActive() && steps - lastMenu >= 10000) {
                        std::printf("%s did not end (run %d)\n", getDialogueName(d), seed);
                        stuck++;
                    }
                }
                said += game.getLinesSaid();
                told += game.getLinesTold();
            }
            std::printf("%d conversations played, %d menus, %d stuck\n", played, menus, stuck);
            if (translated)
                std::printf("%d labels shown, %d of them in brackets\n", labels, bracketed);
            if (engine.getSubtitles())
                std::printf("%d lines said, %d told to the subtitles; %zu lines shown, %zu of them in brackets; "
                            "drawn over %d pictures\n",
                            said, told, shown.size(),
                            size_t(std::count_if(shown.begin(), shown.end(),
                                                 [](const std::string &l) { return l.starts_with('['); })),
                            drawn);
            return played > 0 && stuck == 0 ? 0 : 1;
        },
        pack, subtitles);
}

// The screen as a PPM, and a checksum of its pixels for a record: with
// what's drawn over it (`over`, the picture's size) where given.
std::string shot(const Game &game, const std::filesystem::path &file, const Surface *over = nullptr) {
    const Surface &screen = game.getScreen();
    std::string ppm = "P6\n" + std::to_string(screen.w) + " " + std::to_string(screen.h) + "\n255\n";
    uint64_t sum = 1469598103934665603ull;
    for (int y = 0; y < screen.h; y++)
        for (int x = 0; x < screen.w; x++) {
            const uint8_t index = *draw::at(screen, x, y);
            sum = (sum ^ index) * 1099511628211ull;
            uint8_t rgb[3];
            game.getPalette().getColor(index, rgb[0], rgb[1], rgb[2]);
            if (over) {
                const uint8_t *o = over->row(y) + x * 4;
                for (int c = 0; c < 3; c++)
                    rgb[c] = uint8_t((o[c] * o[3] + rgb[c] * (255 - o[3]) + 127) / 255);
                sum = (sum ^ o[3]) * 1099511628211ull;
            }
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

// The game menu's Save, a name typed letter by letter as the player's
// keyboard gives it, and the name shown; not saved, so the game's folder
// keeps no save.
int shotOfTypedName(Harbinger &engine, HeadlessSystem &system, const std::string &typed,
                    const std::filesystem::path &out) {
    Game menu(&engine);
    menu.start(0);
    menu.runSteps(1);
    menu.showMenu();
    menu.pressMenuButton(1); // Save
    menu.runSteps(1);
    for (size_t i = 0; i < typed.size();) {
        size_t n = 1;
        while (i + n < typed.size() && (uint8_t(typed[i + n]) & 0xc0) == 0x80 && n < 4)
            ++n;
        Event e;
        e.type = EventType::kTextInput;
        typed.copy(e.text, std::min(n, sizeof e.text - 1), i);
        system.queueEvent(e);
        i += n;
    }
    menu.takeEvents();
    menu.runSteps(2);
    std::printf("typed: %s\n", shot(menu, out / "typed.ppm").c_str());
    return 0;
}

// The automatic saves the game makes before its action sequences, made
// as it makes them in the save folder, each then shown in the game menu,
// its name in the description bar; and the menu's Load and Delete
// questions, answered no.
int shotsOfSaves(Harbinger &engine, const std::filesystem::path &out) {
    Game game(&engine);
    game.start(0);
    game.runSteps(1);
    for (const int type : {0x04, 0x05, 0x06, 0x19, 0x1b})
        game.debugAutosave(type);
    game.showMenu();
    game.runSteps(1);
    const int saves = game.getSaveCount();
    if (saves == 0) {
        std::fprintf(stderr, "No automatic save made\n");
        return 1;
    }
    // From the first, in the order of their files' names.
    for (int i = 0; i < saves; i++)
        game.pressMenuButton(11); // the one before
    for (int i = 0; i < saves; i++) {
        game.runSteps(1);
        std::printf("save %d: %s\n", i + 1, shot(game, out / ("save" + std::to_string(i + 1) + ".ppm")).c_str());
        game.pressMenuButton(12); // the next
    }
    game.pressMenuButton(2); // Load
    game.runSteps(1);
    std::printf("load?: %s\n", shot(game, out / "load.ppm").c_str());
    game.answerMenu(false);
    game.pressMenuButton(5); // Delete
    game.runSteps(1);
    std::printf("delete?: %s\n", shot(game, out / "delete.ppm").c_str());
    game.answerMenu(false);
    return 0;
}

// Shots of each kind of text: a conversation's reply menu (COM010's, the
// computer's directions), the game menu's question for a new game, and the
// credits, with a translation pack if given; with -type, a save's name
// typed; with -saves, the automatic saves' names and the Load and Delete
// questions, the saves made in the out folder's saves.
int cmdShots(int argc, char **argv) {
    std::string subtitles;
    std::vector<std::string> args = withoutSubtitles(argc, argv, subtitles);
    std::string typed;
    for (size_t i = 0; i + 1 < args.size(); i++)
        if (args[i] == "-type") {
            typed = args[i + 1];
            args.erase(args.begin() + long(i), args.begin() + long(i) + 2);
            break;
        }
    const auto savesArg = std::find(args.begin(), args.end(), "-saves");
    const bool saves = savesArg != args.end();
    if (saves)
        args.erase(savesArg);
    if ((args.size() != 4 && args.size() != 5) || !validSubtitleChoice(subtitles) || (saves && !typed.empty())) {
        std::fprintf(stderr, "usage: reluva-tool stharbinger shots <game folder> <out folder> [translation pack] "
                             "[-subtitles off|on|speaker] [-type <save name> | -saves]\n");
        return 2;
    }
    const std::filesystem::path out = args[3];
    std::error_code ec;
    std::filesystem::create_directories(out, ec);
    return withGame(
        args[2].c_str(),
        [&out, &typed, saves](Harbinger &engine, HeadlessSystem &system) {
            if (saves)
                return shotsOfSaves(engine, out);
            if (!typed.empty())
                return shotOfTypedName(engine, system, typed, out);
            Game game(&engine);
            if (!game.debugTalk("COM010")) {
                std::fprintf(stderr, "COM010 doesn't start\n");
                return 1;
            }
            // A line said, a second in, with its subtitle over it.
            bool line = false;
            for (int steps = 0; steps < 20000 && game.getMenuLabels().empty(); steps++) {
                game.runSteps(1);
                if (!line && engine.getSubtitles() && !engine.getSubtitles()->shown(game.getMillis()).empty()) {
                    game.runSteps(50);
                    Surface over;
                    over.create(kScreenWidth, kScreenHeight, PixelFormat::kRGBA32);
                    if (system.screenOverlay() && system.screenOverlay()(over))
                        std::printf("line: %s\n", shot(game, out / "line.ppm", &over).c_str());
                    line = true;
                }
            }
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
        args.size() == 5 ? std::filesystem::path(args[4]) : std::filesystem::path(), subtitles,
        saves ? out / "saves" : std::filesystem::path());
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
        {"conversations", "<game folder> [runs] [translation pack] [-subtitles off|on|speaker]",
         "play every conversation through [runs] times (3), picking replies at random, with a translation pack if "
         "given; fails if one gets stuck. With subtitles (on by the game's way where the pack has them), the lines "
         "said, told to the subtitles and shown are counted",
         cmdConversations},
        {"shots",
         "<game folder> <out folder> [translation pack] [-subtitles off|on|speaker] [-type <save name> | -saves]",
         "pictures of a conversation's reply menu, the game menu's question and the credits (PPM), and their "
         "checksums, with a translation pack if given; with subtitles, a line said with its subtitle over it; "
         "with -type, the game menu's Save with that name typed instead, not saved; with -saves, the game's "
         "automatic saves made in <out folder>/saves, the game menu with each, and its Load and Delete questions",
         cmdShots},
    });

} // namespace
