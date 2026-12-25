// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// reluva-tool's age commands that run the game and its data viewer: each
// as reluva and reluva-viewer run it, on a System with no window whose
// clock moves only as it waits, so a run is the same on every machine.
// Without a window there is no 3D renderer, so the race screen and the 3D
// pages say they need one; the rest is drawn. Used by the game-files test
// (tests/engines/age/gamedata.cmake).

#include "common/achievements.h"
#include "common/headless_system.h"
#include "devtools/null_renderer.h"
#include "devtools/tool.h"
#include "engines/achievement_sets.h"
#include "engines/age/filesystem.h"
#include "engines/age/game/play_files.h"
#include "engines/age/games.h"
#include "engines/age/ui/screen.h"
#include "engines/registry.h"
#include "engines/viewer_registry.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace {

using namespace reluva;
using namespace reluva::tool;

// FNV-1a, 64 bits: the same on every machine.
struct Hash {
    uint64_t h = 0xcbf29ce484222325ull;
    void bytes(const uint8_t *p, size_t n) {
        for (size_t i = 0; i < n; ++i)
            h = (h ^ p[i]) * 0x100000001b3ull;
    }
    std::string hex() const {
        char s[17];
        std::snprintf(s, sizeof s, "%016llx", static_cast<unsigned long long>(h));
        return s;
    }
};

// The headless System with a player: keys at given times. It keeps a
// checksum of every screen shown and the window's titles in turn.
class PlayingSystem : public HeadlessSystem {
public:
    struct Input {
        uint64_t at;
        Event event;
    };
    std::vector<Input> inputs;
    Hash screens;
    int shown = 0;
    std::vector<std::string> titles;

    void updateScreen(const Surface &s) override {
        HeadlessSystem::updateScreen(s);
        screens.bytes(s.pixels.data(), s.pixels.size());
        shown++;
    }
    void setWindowTitle(const std::string &t) override {
        if (titles.empty() || titles.back() != t)
            titles.push_back(t);
    }
    bool pollEvent(Event &ev) override {
        if (_next < inputs.size() && inputs[_next].at <= getMillis()) {
            ev = inputs[_next++].event;
            return true;
        }
        return false;
    }

private:
    size_t _next = 0;
};

Event keyDown(uint32_t k) {
    Event e;
    e.type = EventType::kKeyDown;
    e.key = k;
    return e;
}

// Detects the game in the folder and prints it; false, with a message, if
// there's none.
bool findGame(const std::filesystem::path &dir, std::vector<DetectedGame> &found) {
    const MetaEngine *engine = findEngine("age");
    if (engine)
        found = engine->detect(dir);
    if (found.empty()) {
        std::fprintf(stderr, "No Midtown Madness 2 in %s\n", dir.string().c_str());
        return false;
    }
    std::printf("game: %s %s\n", found[0].gameId.c_str(), found[0].description.c_str());
    return true;
}

// How a run ended, every screen's checksum and the window's titles.
void printRun(const PlayingSystem &sys, const Error &err) {
    std::printf("result: %s\n", err ? ("error: " + err.message).c_str() : "ok");
    std::printf("screens: %d %s, %.1f s\n", sys.shown, sys.screens.hex().c_str(), double(sys.getMillis()) / 1000);
    std::string titles;
    for (const std::string &title : sys.titles)
        titles += (titles.empty() ? "" : " / ") + title;
    std::printf("titles: %s\n", titles.c_str());
}

// Runs what create() makes with the keys given, half a second apart, then
// says whether Esc ended it.
int playKeys(const std::filesystem::path &gameDir, bool viewer, const std::vector<uint32_t> &keys) {
    std::vector<DetectedGame> found;
    if (!findGame(gameDir, found))
        return 1;
    PlayingSystem sys;
    uint64_t t = 1000;
    for (const uint32_t k : keys) {
        sys.inputs.push_back({t, keyDown(k)});
        t += 500;
    }
    // Esc should have ended it: this only stops a run that didn't.
    sys.inputs.push_back({t + 5000, Event{EventType::kReturnToLauncher}});
    const std::filesystem::path save = std::filesystem::temp_directory_path() / "reluva-age-run";
    std::filesystem::remove_all(save);
    GameTarget target{"mm2", "age", found[0].gameId, found[0].description, gameDir, save, {}};
    std::unique_ptr<Engine> run;
    if (viewer) {
        const MetaViewer *v = findViewer("age");
        if (!v) {
            std::fprintf(stderr, "age's viewer isn't in this build\n");
            return 1;
        }
        run = v->create(sys, target);
    } else {
        run = findEngine("age")->create(sys, target);
    }
    const Error err = run->run();
    std::filesystem::remove_all(save);
    printRun(sys, err);
    std::printf("left by: %s\n", sys.getMillis() < t + 5000 ? "Esc" : "nothing: still running");
    return err ? 1 : 0;
}

int cmdGameRun(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool age game-run <game folder>\n");
        return 2;
    }
    // The opening movie skipped, the race screen (which needs 3D) left.
    return playKeys(argv[2], false, {key::kEscape, key::kEscape});
}

int cmdViewerRun(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool age viewer-run <game folder>\n");
        return 2;
    }
    // Past the 3D pages to the textures, three of them; the files, three
    // down, one opened and closed; round, and Esc.
    return playKeys(argv[2], true,
                    {key::kTab, key::kTab, key::kTab, key::kTab, key::kRight, key::kRight, key::kRight, key::kTab,
                     key::kDown, key::kDown, key::kDown, key::kReturn, key::kEscape, key::kTab, key::kEscape});
}

// A System whose 3D renderer draws nothing, for the race screen.
class RacingSystem : public HeadlessSystem {
public:
    Error init3D(int, int, gfx::Renderer3D *&out) override {
        out = &_renderer;
        return Error::success();
    }

private:
    NullRenderer _renderer;
};

int cmdPlayFiles(int argc, char **argv) {
    if (argc != 3) {
        std::fprintf(stderr, "usage: reluva-tool age play-files <game folder>\n");
        return 2;
    }
    const std::vector<PlayFiles> files = age::playFiles(argv[2]);
    for (const PlayFiles &f : files)
        std::printf("%-28s %zu files  %s\n", f.what.c_str(), f.count, f.digest.c_str());
    const PlayRelease *release = playRelease(files, age::playReleases());
    std::printf("release: %s\n", release ? release->name.c_str() : "not a known one");
    return 0;
}

// "sf:blitz:0:a:vpbug".
bool parseRace(const std::string &text, age::RaceScreen::ChosenRace &out) {
    std::vector<std::string> parts;
    std::istringstream in(text);
    for (std::string part; std::getline(in, part, ':');)
        parts.push_back(part);
    static const std::map<std::string, age::RaceKind> kKinds = {{"blitz", age::RaceKind::kBlitz},
                                                                {"circuit", age::RaceKind::kCircuit},
                                                                {"checkpoint", age::RaceKind::kCheckpoint},
                                                                {"lesson", age::RaceKind::kCrashCourse},
                                                                {"cruise", age::RaceKind::kCruise}};
    if (parts.size() != 5 || !kKinds.count(parts[1]))
        return false;
    out = {parts[0], kKinds.at(parts[1]), std::atoi(parts[2].c_str()), parts[3] == "p", parts[4]};
    return true;
}

int cmdRace(int argc, char **argv) {
    const std::string play = argc > 4 ? argv[4] : "";
    if (argc < 6 || (play != "fair" && play != "casual")) {
        std::fprintf(stderr, "usage: reluva-tool age race <game folder> <save folder> <fair | casual> "
                             "[<city>:<kind>:<n>:<a | p>:<car> | key <letter> | limit <s> | replay <s>]...\n");
        return 2;
    }
    SearchSet files;
    std::vector<std::string> warnings;
    achievements::AchievementSet set;
    Error err = age::mountGame(files, argv[2], warnings);
    if (!err)
        err = builtInAchievements("age", "mm2", set);
    if (err) {
        std::fprintf(stderr, "%s\n", err.message.c_str());
        return 1;
    }
    achievements::UnlockStore unlocks;
    achievements::Session session(
        "age/mm2", std::move(set), play == "fair" ? achievements::Play::kFair : achievements::Play::kCasual, unlocks,
        [](const achievements::Event &event) {
            if (event.achievement)
                std::printf("[progress] earned: %s\n", event.achievement->title.c_str());
        },
        [] { return int64_t(1); });
    RacingSystem sys;
    Surface screen;
    screen.create(age::kScreenW, age::kScreenH, PixelFormat::kRGBA32);
    age::ScreenContext ctx{sys, screen, files, age::games().front(), warnings, nullptr, argv[3], true, &session};
    age::RaceScreen race(ctx);
    if (race.count() == 0) {
        std::fprintf(stderr, "No races in %s\n", argv[2]);
        return 1;
    }
    // The race's own facts change all the time: said once it's over.
    std::map<std::string, std::optional<int64_t>> raceFacts;
    race.watchProgress([&](const std::string &name, std::optional<int64_t> value) {
        const bool running = name.compare(0, 5, "race.") == 0;
        if (running)
            raceFacts[name] = value;
        else if (value)
            std::printf("[progress] %s: %lld\n", name.c_str(), static_cast<long long>(*value));
    });
    race.activate();
    uint64_t now = 1000;
    uint64_t limit = 600;
    uint64_t replayAt = 0;
    for (int i = 5; i < argc; ++i) {
        const std::string step = argv[i];
        age::RaceScreen::ChosenRace chosen;
        if (step == "key" && i + 1 < argc) {
            race.handleEvent(keyDown(uint32_t(argv[++i][0])));
        } else if (step == "limit" && i + 1 < argc) {
            limit = uint64_t(std::atoi(argv[++i]));
        } else if (step == "replay" && i + 1 < argc) {
            replayAt = uint64_t(std::atoi(argv[++i]));
        } else if (!parseRace(step, chosen)) {
            std::fprintf(stderr, "what is \"%s\"?\n", step.c_str());
            return 2;
        } else if (Error failed = race.startChosen(chosen)) {
            std::printf("[race] %s: %s\n", step.c_str(), failed.message.c_str());
        } else {
            const uint64_t start = now;
            while (!race.raceEnded() && now - start < limit * 1000) {
                race.update(now += 16);
                if (replayAt && now - start >= replayAt * 1000) {
                    // The pause menu's third line; out of the replay,
                    // without saving it, and out of the pause.
                    for (const uint32_t k : {key::kEscape, key::kDown, key::kDown, key::kReturn}) {
                        race.handleEvent(keyDown(k));
                        race.update(now += 16);
                    }
                    for (int f = 0; f < 60; ++f)
                        race.update(now += 16);
                    for (int n = 0; n < 3; ++n) {
                        race.handleEvent(keyDown(key::kEscape));
                        race.update(now += 16);
                    }
                    std::printf("[race] taken up again after its replay\n");
                    replayAt = 0;
                }
            }
            race.update(now += 16); // what it earned on the step after
            std::printf("[race] %s: %s, %.1f s\n", step.c_str(), race.raceEnded() ? race.outcome().c_str() : "not over",
                        double(now - start) / 1000);
            std::string facts;
            for (const auto &[name, value] : raceFacts)
                if (value)
                    facts += " " + name.substr(5) + "=" + std::to_string(*value);
            std::printf("[race]%s\n", facts.c_str());
        }
    }
    return 0;
}

const Commands kCommands("age",
                         {
                             {"game-run", "<game folder>",
                              "run the game headless: the opening skipped and the race screen left; a checksum of "
                              "every screen shown and the window's titles",
                              cmdGameRun},
                             {"play-files", "<game folder>",
                              "the files that decide how the game plays, a digest of each kind, and the release "
                              "they're of",
                              cmdPlayFiles},
                             {"race",
                              "<game folder> <save folder> <fair | casual> "
                              "[<city>:<kind>:<n>:<a | p>:<car> | key <letter> | limit <s> | replay <s>]...",
                              "run races one after another without a window (sf:blitz:0:a:vpbug: the kinds are blitz, "
                              "circuit, checkpoint, lesson and cruise), the car driving itself through the "
                              "checkpoints: how each ends, and what the achievements are judged by as it changes; "
                              "or press a key in the menus first, or have the next race stopped after some seconds "
                              "to watch its replay",
                              cmdRace},
                             {"viewer-run", "<game folder>",
                              "run the data viewer headless: its pages in turn, a few keys on the textures and the "
                              "files, then Esc; a checksum of every screen shown and the window's titles",
                              cmdViewerRun},
                         });

} // namespace
