// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Commander Keen: the engine's MetaEngine (its name, the releases it
// recognises, importing them, making an Engine to run one) and its Engine.

#include "common/stream.h"
#include "engines/engine.h"
#include "engines/keen/detection.h"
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

constexpr int kPlayed = 3; // episodes, from the first
constexpr const char *kNotPlayed = "This episode can't be played in Reluva yet";

// Which episode a game is, or 0 for one that can't be played.
int playedEpisode(const std::string &gameId) {
    for (int episode = 1; episode <= kPlayed; ++episode)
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
        const int episode = playedEpisode(_target.gameId);
        if (!episode)
            return Error::fail(std::string(kNotPlayed) + ": it's only recognised and imported.");
        vorticons::Data data;
        if (Error err = vorticons::load(_target.path, episode, data))
            return err;
        if (Error err = vorticons::check(data))
            return err;
        vorticons::Console console(_sys, _target.settings, data.sounds,
                                   [this](bool toLauncher) { return confirmQuit(toLauncher); });
        if (Error err = console.start())
            return err;
        _sys.setWindowTitle("Reluva - " + _target.description);
        _sys.setMouseCursorVisible(false);
        vorticons::Game game(data, console, startRandom(data.program), _target.path, _target.savePath);
        std::optional<char> slot;
        if (!_target.resumeSave.empty()) {
            slot = _target.resumeSave[0];
            if (!vorticons::loadGame(game, *slot))
                return Error::fail("Saved game " + _target.resumeSave + " can't be read.");
        }
        try {
            vorticons::play(game, slot);
        } catch (const vorticons::GameLeft &) {
            return Error::success();
        }
    }

private:
    bool confirmQuit(bool toLauncher) {
        return _sys.confirmQuit(_target.description + " is still running. What hasn't been saved will be lost.\n\n" +
                                    (toLauncher ? "Return to the launcher anyway?" : "Quit anyway?"),
                                toLauncher);
    }

    System &_sys;
    GameTarget _target;
};

// The games saved on the map, by the digits the player gave them.
std::vector<SavedGameInfo> listSaves(const GameTarget &target) {
    std::vector<SavedGameInfo> saves;
    const int episode = playedEpisode(target.gameId);
    if (!episode)
        return saves;
    for (char slot = '1'; slot <= '9'; ++slot) {
        const auto file = vorticons::findSave(target.savePath, target.path, episode, slot);
        std::vector<uint8_t> bytes;
        vorticons::Progress progress;
        if (!file || !readFile(*file, bytes) || !vorticons::Progress::load(bytes, progress))
            continue;
        SavedGameInfo save;
        save.id = slot;
        save.label = "Game " + save.id + ": " + std::to_string(progress.score) + " points, " +
                     std::to_string(std::ranges::count(progress.done, true)) + " levels done";
        std::error_code error;
        if (const auto when = std::filesystem::last_write_time(*file, error); !error)
            save.modified =
                std::chrono::duration_cast<std::chrono::seconds>(when - std::filesystem::file_time_type::clock::now() +
                                                                 std::chrono::system_clock::now().time_since_epoch())
                    .count();
        saves.push_back(std::move(save));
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

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (!findGame(gameId))
            return caps;
        if (playedEpisode(gameId)) {
            caps.resume = true;
            caps.actionBindings = true;
            caps.nativeControls = NativeControls::kLimited;
            caps.nativeControlsNotice = "Keys chosen in the game's own keyboard window (F3) work as well as the "
                                        "launcher's, and don't change those.";
            caps.manualPause = true;
            caps.fpsRestriction = "The game draws a picture for each of its own steps, about 24 a second.";
            return caps;
        }
        caps.resumeRestriction = kNotPlayed;
        caps.pauseRestriction = kNotPlayed;
        caps.fpsRestriction = kNotPlayed;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override { return listSaves(target); }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        return playedEpisode(gameId) ? vorticons::controlActions() : std::vector<InputAction>{};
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
