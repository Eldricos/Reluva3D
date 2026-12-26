// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Commander Keen: the engine's MetaEngine (its name, the releases it
// recognises, importing them, making an Engine to run one) and its Engine.

#include "common/stream.h"
#include "engines/engine.h"
#include "engines/keen/monitor.h"
#include "engines/keen/detection.h"
#include "engines/keen/galaxy/console.h"
#include "engines/keen/galaxy/data.h"
#include "engines/keen/galaxy/game.h"
#include "engines/keen/galaxy/saves.h"
#include "engines/keen/galaxy/title.h"
#include "engines/keen/releases.h"
#include "engines/keen/vorticons/console.h"
#include "engines/keen/vorticons/data.h"
#include "engines/keen/vorticons/episode.h"
#include "engines/keen/vorticons/game.h"
#include "engines/keen/vorticons/saves.h"

#include <algorithm>
#include <chrono>
#include <ctime>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <vector>

namespace reluva::keen {

namespace {

constexpr int kEpisodes = 5;
constexpr int kFirstGalaxy = 4; // the first with the second engine

// Which episode a game is, or 0 for none.
int episodeOf(const std::string &gameId) {
    for (int episode = 1; episode <= kEpisodes; ++episode)
        if (gameId == "keen" + std::to_string(episode))
            return episode;
    return 0;
}

vorticons::Random startRandom(const vorticons::Program &program) {
    const auto now = std::chrono::system_clock::now();
    const std::time_t seconds = std::chrono::system_clock::to_time_t(now);
    std::tm local = {};
    if (const std::tm *time = std::localtime(&seconds))
        local = *time;
    const auto part = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000 / 10;
    return {program.randomTables(), local.tm_hour, local.tm_min, local.tm_sec, int(part)};
}

/** The game running. */
class KeenEngine : public Engine {
public:
    KeenEngine(System &system, const GameTarget &target) : _sys(system), _target(target) {}

    Error run() override {
        const int episode = episodeOf(_target.gameId);
        if (!episode)
            return Error::fail("There's no such episode of Commander Keen: " + _target.gameId);
        _sys.setWindowTitle("Reluva - " + _target.description);
        _sys.setMouseCursorVisible(false);
        try {
            return episode < kFirstGalaxy ? runVorticons(episode) : runGalaxy(episode);
        } catch (const GameLeft &) {
            return Error::success();
        }
    }

private:
    Error runVorticons(int episode) {
        vorticons::Data data;
        if (Error err = vorticons::load(_target.path, episode, data))
            return err;
        if (Error err = vorticons::check(data))
            return err;
        vorticons::Console console(_sys, _target.settings, data.sounds,
                                   [this](bool toLauncher) { return confirmQuit(toLauncher); });
        if (Error err = console.start())
            return err;
        vorticons::Game game(data, console, startRandom(data.program), _target.path, _target.savePath);
        std::optional<char> slot;
        if (!_target.resumeSave.empty()) {
            slot = _target.resumeSave[0];
            if (!vorticons::loadGame(game, *slot))
                return unreadable();
        }
        vorticons::play(game, slot);
    }

    Error runGalaxy(int episode) {
        galaxy::Data data;
        if (Error err = galaxy::load(_target.path, episode, data))
            return err;
        galaxy::Console console(_sys, _target.settings, data.audio,
                                [this](bool toLauncher) { return confirmQuit(toLauncher); });
        if (Error err = console.start())
            return err;
        galaxy::Game game(data, console, _target.path, _target.savePath);
        if (!_target.resumeSave.empty()) {
            game.request.load = galaxy::loadGame(game, _target.resumeSave[0] - '1');
            if (!game.request.load)
                return unreadable();
        }
        galaxy::runTitle(game);
    }

    Error unreadable() const { return Error::fail("Saved game " + _target.resumeSave + " can't be read."); }

    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description + " is still running. What hasn't been saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
};

// A saved game as the launcher lists it.
SavedGameInfo describeSave(const std::string &id, const std::string &name, const std::string &progress,
                           const std::filesystem::path &file) {
    SavedGameInfo save;
    save.id = id;
    save.label = name + ": " + progress;
    std::error_code error;
    if (const auto when = std::filesystem::last_write_time(file, error); !error)
        save.modified =
            std::chrono::duration_cast<std::chrono::seconds>(when - std::filesystem::file_time_type::clock::now() +
                                                             std::chrono::system_clock::now().time_since_epoch())
                .count();
    return save;
}

// By the digits that the game or its player has for them.
std::vector<SavedGameInfo> listSaves(const GameTarget &target) {
    std::vector<SavedGameInfo> saves;
    const int episode = episodeOf(target.gameId);
    if (!episode)
        return saves;
    const auto say = [](int32_t score, int done) {
        return std::to_string(score) + " points, " + std::to_string(done) +
               (done == 1 ? " level done" : " levels done");
    };
    std::vector<uint8_t> bytes;
    for (int slot = 0; episode >= kFirstGalaxy && slot < galaxy::kSlots; ++slot) {
        const auto file = galaxy::findSave(target.savePath, target.path, episode, slot);
        galaxy::SavedGame game;
        if (file && readFile(*file, bytes) && galaxy::unpackStart(bytes, episode, game))
            saves.push_back(
                describeSave(std::to_string(slot + 1), game.name,
                             say(game.progress.score,
                                 int(std::ranges::count_if(game.progress.done, [](int how) { return how != 0; }))),
                             *file));
    }
    for (char slot = '1'; episode < kFirstGalaxy && slot <= '9'; ++slot) {
        const auto file = vorticons::findSave(target.savePath, target.path, episode, slot);
        vorticons::Progress progress;
        if (file && readFile(*file, bytes) && vorticons::Progress::load(bytes, progress))
            saves.push_back(describeSave(std::string(1, slot), std::string("Game ") + slot,
                                         say(progress.score, int(std::ranges::count(progress.done, true))), *file));
    }
    return saves;
}

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, and making a KeenEngine to run one.
 */
class KeenMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "keen"; }
    const char *name() const override { return "Commander Keen"; }

    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGames(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return keen::planImport(id(), source);
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return keen::verifyGameFiles(gameId, dir);
    }

    // DOS programs have no icon, so the launcher makes one.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        const Game *game = findGame(gameId);
        return game ? std::vector<std::string>{game->program()} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        const Game *game = findGame(gameId);
        if (!game)
            return {};
        const bool known = isKnownRelease(*game, dir);
        return {game->title, "", known ? game->version : "", known ? "English" : ""};
    }

    // Episodes 4 and 5 have a black one, which isn't shown.
    std::vector<GameOption> options(const std::string &gameId, const std::filesystem::path & /*dir*/) const override {
        const int episode = episodeOf(gameId);
        if (!episode || episode >= kFirstGalaxy)
            return {};
        return {{kBorderSetting,
                 "Show the Screen's Border",
                 "The cyan edge that monitors showed round the game's picture, which flashes when\n"
                 "something big happens. Without it the picture fills the window.",
                 true,
                 {},
                 false,
                 {}}};
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        const int episode = episodeOf(gameId);
        if (!episode)
            return caps;
        const bool isGalaxy = episode >= kFirstGalaxy;
        caps.resume = true;
        caps.actionBindings = true;
        caps.joystickEventMode = JoystickEventMode::kRaw;
        caps.nativeControls = NativeControls::kLimited;
        caps.nativeControlsNotice = std::string("Keys chosen in the game's own ") +
                                    (isGalaxy ? "control panel" : "keyboard window (F3)") +
                                    " work as well as the launcher's, and don't change those.";
        caps.manualPause = true;
        caps.fpsRestriction = std::string("The game draws a picture for each of its own steps, ") +
                              (isGalaxy ? "at most 35 a second." : "about 24 a second.");
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override { return listSaves(target); }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        const int episode = episodeOf(gameId);
        if (!episode)
            return {};
        return actionsOf(episode < kFirstGalaxy ? vorticons::controlKeys() : galaxy::controlKeys());
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<KeenEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::keen

namespace reluva {

const MetaEngine &keenMetaEngine() {
    static const keen::KeenMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
