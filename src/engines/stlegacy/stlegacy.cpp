// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Star Trek: Legacy: the engine's MetaEngine (its name, the releases it
// recognises, importing them, making an Engine to run one) and its Engine,
// which can't play the game yet; in developer mode, with Developer: Native
// Game on, it starts the native game's skeleton (game/game.h).

#include "common/developer.h"
#include "common/events.h"
#include "common/system.h"
#include "common/verify.h"
#include "engines/engine.h"
#include "engines/stlegacy/detection.h"
#include "engines/stlegacy/game/game.h"
#include "engines/stlegacy/game/game_view.h"
#include "engines/stlegacy/game_files.h"
#include "engines/stlegacy/release_files.h"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace reluva::stlegacy {

namespace {

const char *const kNotPlayed = "Reluva can't play Star Trek: Legacy yet.";

// A developer setting (MetaEngine::engineOptions): not part of the game.
constexpr const char *kNativeGame = "native_game";
// The most game cycles run between two frames: a slow frame slows the
// game rather than running it in bursts.
constexpr int kCyclesPerFrame = 10;

bool flag(const GameTarget &target, const char *key) {
    const auto it = target.settings.find(key);
    return it != target.settings.end() && !it->second.empty() && it->second != "0";
}

/**
 * The game, which Reluva can't play yet: it says so, for the launcher to
 * show; or the native game's skeleton, for developers.
 */
class StlegacyEngine : public Engine {
public:
    StlegacyEngine(System &system, GameTarget target) : _system(system), _target(std::move(target)) {}

    Error run() override {
        if (!developerMode() || !flag(_target, kNativeGame))
            return Error::fail("Reluva can't play Star Trek: Legacy yet: it only recognises the game and imports it.");
        return playNative();
    }

private:
    // The campaign's first mission, its cycles run at their fixed length
    // by the clock and drawn after each, the player's ship flown by the
    // keys; Esc leaves.
    Error playNative() {
        GameFiles files;
        if (Error e = files.open(_target.path))
            return e;
        const std::optional<std::string> mission = firstCampaignMission(files);
        if (!mission)
            return Error::fail("No campaign's first mission to start: campaign/Legacy/Legacy.xml names none");
        Game game;
        if (Error e = game.open(files, *mission))
            return e;
        gfx::Renderer3D *renderer = nullptr;
        if (Error e = _system.init3D(kViewW, kViewH, renderer))
            return e;
        if (!renderer)
            return Error::fail("The native game needs a GPU");
        GameView view(files);
        if (Error e = view.begin(*renderer, game, GraphicsDetail::kLow))
            return e;
        uint64_t last = _system.getMillis();
        uint64_t owed = 0;
        while (true) {
            Event ev;
            while (_system.pollEvent(ev)) {
                if (ev.type == EventType::kQuit || ev.type == EventType::kReturnToLauncher)
                    return Error::success();
                if (ev.type == EventType::kKeyDown && ev.key == key::kEscape)
                    return Error::success();
                // The player's ship takes the keys its key map binds; the
                // camera the rest, and those with Control held.
                if (ev.type == EventType::kKeyDown && !game.setKey(ev.key, true))
                    view.handleKey(ev.key);
                if (ev.type == EventType::kKeyUp)
                    game.setKey(ev.key, false);
            }
            const uint64_t now = _system.getMillis();
            owed = std::min<uint64_t>(owed + (now - last), uint64_t(Game::kCycleMs) * kCyclesPerFrame);
            last = now;
            for (; owed >= uint64_t(Game::kCycleMs); owed -= Game::kCycleMs)
                game.cycle();
            view.draw(game, nullptr);
            _system.setWindowTitle("Reluva - " + _target.description + " - native game, cycle " +
                                   std::to_string(game.cycles()) +
                                   " (the ship by its keys, W/A/S/D and -/= as the game has them; the camera with "
                                   "Control held; Esc: leave)");
        }
    }

    System &_system;
    GameTarget _target;
};

/**
 * The engine as the launcher sees it: its name, the releases it
 * recognises, importing them, and what it says of the game.
 */
class StlegacyMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "stlegacy"; }
    const char *name() const override { return "Star Trek: Legacy"; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGame(id(), dir); }

    std::vector<ImportPlan> planImport(const std::filesystem::path &source) const override {
        return stlegacy::planImport(id(), source);
    }

    bool addToImport(ImportPlan &plan, const std::filesystem::path &file, std::string &message) const override {
        return stlegacy::addToImport(id(), plan, file, message);
    }

    // The patches after the release found; an unknown release takes none.
    GameAddons addons(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return {};
        const std::string version = knownVersion(folderLookup(dir));
        if (version.empty())
            return {};
        return {version == "1.2" ? AddonStatus::kInstalled : AddonStatus::kAvailable, AddonStatus::kUnsupported};
    }

    // Every file of the release, by the tables built in (release_files.h).
    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        if (gameId != kGameId)
            return MetaEngine::verifyGameFiles(gameId, dir);
        return verifyGame(dir, releaseFiles());
    }

    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        return gameId == kGameId ? std::vector<std::string>{"Legacy.exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        return gameId == kGameId ? gameTitle(folderLookup(dir)) : GameTitleInfo{};
    }

    // What the setup copies beside the program, and what patch 1.2 adds
    // (docs/engines/stlegacy/systems/game-files.md).
    std::vector<GameDocument> documents(const std::string &gameId) const override {
        if (gameId != kGameId)
            return {};
        return {{"Readme.txt", "Readme", ""},
                {"STLegacy_1.2_Notes.txt", "1.2 Patch Notes", ""},
                {"license-enus.rtf", "License", ""}};
    }

    // It has a controls screen and key files of its own (ui/controls.xml,
    // Input.map), not looked at for the launcher yet.
    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        if (gameId != kGameId)
            return caps;
        caps.nativeControls = NativeControls::kUnreviewed;
        caps.resumeRestriction = kNotPlayed;
        caps.pauseRestriction = kNotPlayed;
        caps.fpsRestriction = kNotPlayed;
        return caps;
    }

    // Developer settings (docs/engines/stlegacy/systems/native-game.md):
    // not part of the game; in developer mode only.
    std::vector<GameOption> engineOptions() const override {
        if (!developerMode())
            return {};
        GameOption native;
        native.key = kNativeGame;
        native.label = "Developer: Native Game";
        native.tooltip = "Starts the native game as far as it goes: the campaign's first mission's map and\n"
                         "its scripts, without the shell, the HUD or anything moving yet.";
        native.defaultOn = false;
        return {native};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<StlegacyEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::stlegacy

namespace reluva {

const MetaEngine &stlegacyMetaEngine() {
    static const stlegacy::StlegacyMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
