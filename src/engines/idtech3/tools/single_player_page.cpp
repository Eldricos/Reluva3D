// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's id Tech 3 commands: Elite Force's single player as it is
// played (its page, with levels changed and saved games kept, but no
// window), for the achievements; and the files fair play checks.

#include "devtools/null_renderer.h"
#include "devtools/tool.h"

#include "common/achievements.h"
#include "common/headless_system.h"
#include "engines/achievement_sets.h"
#include "engines/idtech3/client/sp_play_page.h"
#include "engines/idtech3/eliteforce/play_files.h"
#include "engines/idtech3/eliteforce/sp_progress.h"
#include "engines/idtech3/filesystem.h"

#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::idtech3;
using reluva::tool::Commands;

constexpr uint32_t kFrameMs = 50; // each of the page's

int cmdPlayFiles(int argc, char **argv) {
    if (argc < 3) {
        std::fprintf(stderr, "usage: reluva-tool idtech3 play-files <install> [-noexpansion]\n");
        return 2;
    }
    const bool expansion = argc < 4 || std::string(argv[3]) != "-noexpansion";
    const std::vector<PlayFiles> files = eliteforce::playFiles(argv[2], {}, expansion);
    for (const PlayFiles &f : files)
        std::printf("%-9s %zu files  %s\n", f.what.c_str(), f.count, f.digest.c_str());
    const PlayRelease *release = playRelease(files, eliteforce::playReleases());
    std::printf("release: %s\n", release ? release->name.c_str() : "not a known one");
    return 0;
}

class WindowlessSystem : public HeadlessSystem {
public:
    Error init3D(int, int, gfx::Renderer3D *&out) override {
        out = &_renderer;
        return Error::success();
    }

private:
    NullRenderer _renderer;
};

int cmdSpPlay(int argc, char **argv) {
    std::vector<std::string> steps;
    bool expansion = true;
    bool fair = false;
    for (int i = 4; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "-noexpansion")
            expansion = false;
        else if (a == "-fair")
            fair = true;
        else
            steps.push_back(a);
    }
    if (argc < 5 || steps.empty()) {
        std::fprintf(stderr, "usage: reluva-tool idtech3 sp-play <install> <save folder> [-noexpansion] [-fair] "
                             "\"<console command>\" | \"wait <seconds>\" | \"key f<number>\"...\n");
        return 2;
    }
    const GameInfo &game = *findGame("stvef");
    SearchSet files;
    std::vector<std::string> warnings;
    if (Error err = mountGame(files, argv[2], argv[3], game.baseDir, "", warnings,
                              expansion ? std::vector<std::string>{} : std::vector<std::string>{kExpansionPak})) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    ShaderLibrary shaders;
    shaders.load(files, nullptr);
    achievements::AchievementSet set;
    if (Error err = builtInAchievements("idtech3", "stvef", set)) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    achievements::UnlockStore store;
    int64_t earned = 0;
    achievements::Session session(
        "idtech3/stvef", std::move(set), fair ? achievements::Play::kFair : achievements::Play::kCasual, store,
        [](const achievements::Event &event) {
            if (event.achievement)
                std::printf("[progress] earned: %s\n", event.achievement->title.c_str());
        },
        [&earned] { return ++earned; });

    WindowlessSystem system;
    Surface screen;
    screen.create(640, 480, PixelFormat::kRGBA32);
    PageContext ctx{.sys = system,
                    .screen = screen,
                    .files = files,
                    .shaders = shaders,
                    .game = game,
                    .warnings = warnings,
                    .savePath = argv[3],
                    .cvars = {},
                    .bindings = {},
                    .requestPage = {},
                    .requestMap = {},
                    .requestConnect = {},
                    .addPak = {},
                    .requestCommands = {},
                    .installPath = argv[2],
                    .requestDemo = {},
                    .singlePlayerPath = singlePlayerDir(argv[2], game, expansion),
                    .gameDir = {},
                    .homePath = argv[3],
                    .achievements = &session,
                    .actionSettings = {},
                    .configSnapshotPath = {},
                    .configSnapshotBytes = {}};
    loadConfig(ctx);
    SpPlayPage page(ctx);
    if (!page.count()) {
        std::fprintf(stderr, "no single player in %s\n", argv[2]);
        return 1;
    }
    page.watchProgress([](const std::string &name, std::optional<int64_t> value) {
        std::printf("[progress] %s: %s\n", name.c_str(), value ? std::to_string(*value).c_str() : "none");
    });
    page.activate();
    auto frame = [&] {
        // Any cinematic skipped, by a key the game has no use for.
        Event key;
        key.type = EventType::kKeyDown;
        key.key = '|';
        page.handleEvent(key);
        page.update(system.getMillis());
        system.delayMillis(kFrameMs);
    };
    frame();
    for (const std::string &step : steps) {
        std::printf("> %s\n", step.c_str());
        if (step.rfind("wait ", 0) == 0) {
            for (int ms = int(std::atof(step.c_str() + 5) * 1000); ms > 0; ms -= int(kFrameMs))
                frame();
        } else if (step.rfind("key f", 0) == 0) {
            Event key;
            key.type = EventType::kKeyDown;
            key.key = key::kF1 + uint32_t(std::atoi(step.c_str() + 5)) - 1;
            page.handleEvent(key);
            frame();
            key.type = EventType::kKeyUp;
            page.handleEvent(key);
            frame();
        } else {
            page.console(step);
            // A level change waits one, for the picture of the last.
            frame();
            frame();
        }
        std::printf("%s\n", page.report().c_str());
    }
    page.deactivate();
    return 0;
}

const Commands kCommands(
    "idtech3",
    {
        {"play-files", "<install> [-noexpansion]",
         "the files fair play checks in Elite Force's single player, and the release they are", cmdPlayFiles},
        {"sp-play",
         "<install> <save folder> [-noexpansion] [-fair] \"<console command>\" | \"wait <seconds>\" | \"key f<number>\"...",
         "play Elite Force's single player without a window, by console commands, as its page does: what achievements "
         "are judged by, as it changes, and those earned",
         cmdSpPlay},
    });

} // namespace
