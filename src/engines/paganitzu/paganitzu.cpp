// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu: the engine's MetaEngine (its three parts and the releases it
// recognises) and its Engine, which plays Part 1.

#include "engines/engine.h"
#include "engines/paganitzu/detection.h"
#include "engines/paganitzu/game/part_state.h"
#include "engines/paganitzu/game/save_slots.h"
#include "engines/paganitzu/parts.h"
#include "engines/paganitzu/render/artwork.h"
#include "engines/paganitzu/ui/controls.h"
#include "engines/paganitzu/ui/game.h"

#include <algorithm>
#include <chrono>
#include <memory>
#include <random>
#include <string>
#include <system_error>
#include <vector>

namespace reluva::paganitzu {

namespace {

const char *const kNotPlayedYet = "Reluva recognises Paganitzu, but can only play its Parts 1 and 2 yet.";

bool isPlayed(const Part *part) {
    return part && paganitzu::isPlayed(part->number);
}

/** The saved games the menu's five places hold; one that can't be read isn't among them. */
std::vector<SavedGameInfo> listSaves(int part, const GameTarget &target) {
    std::vector<SavedGameInfo> saves;
    const SaveSlots slots(part, target.savePath, target.path);
    for (int slot = 1; slot <= SaveSlots::kCount; ++slot) {
        const std::optional<std::filesystem::path> file = slots.find(slot);
        const std::unique_ptr<PartState> state = makeState(part);
        if (!file || slots.load(slot, *state))
            continue;
        SavedGameInfo save;
        save.id = std::to_string(slot);
        save.label = "File " + save.id + ": room " + std::to_string(state->roomNumber) + ", " +
                     std::to_string(state->score) + " points";
        std::error_code failed;
        const auto written = std::filesystem::last_write_time(*file, failed);
        if (!failed)
            save.modified = std::chrono::duration_cast<std::chrono::seconds>(
                                (written - std::filesystem::file_time_type::clock::now()) +
                                std::chrono::system_clock::now().time_since_epoch())
                                .count();
        saves.push_back(std::move(save));
    }
    return saves;
}

/** The game running. */
class PaganitzuEngine : public Engine {
public:
    PaganitzuEngine(System &system, const GameTarget &target) : _system(system), _target(target) {}

    Error run() override {
        const Part *part = findPart(_target.gameId);
        if (!isPlayed(part))
            return Error::fail(kNotPlayedYet);
        const std::string &save = _target.resumeSave;
        if (!save.empty() &&
            std::ranges::none_of(listSaves(part->number, _target), [&](const auto &s) { return s.id == save; }))
            return Error::fail("paganitzu: no saved game " + save);
        Artwork art;
        if (Error err = art.load(*part, _target.path))
            return err;
        return Game(_system, _target, art, std::random_device()()).run();
    }

private:
    System &_system;
    GameTarget _target;
};

/**
 * The engine as the launcher sees it: its name, the three parts it
 * recognises, and making a PaganitzuEngine to run one.
 */
class PaganitzuMetaEngine : public MetaEngine {
public:
    const char *id() const override { return "paganitzu"; }
    const char *name() const override { return "Paganitzu"; }

    bool runsSeveralGames() const override { return true; }

    std::vector<DetectedGame> detect(const std::filesystem::path &dir) const override { return detectGames(id(), dir); }

    // DOS programs hold no icon, so the launcher draws its own.
    std::vector<std::string> iconCandidates(const std::string &gameId) const override {
        const Part *part = findPart(gameId);
        return part ? std::vector<std::string>{std::string(part->prefix) + ".exe"} : std::vector<std::string>{};
    }

    GameTitleInfo titleInfo(const std::string &gameId, const std::filesystem::path &dir) const override {
        GameTitleInfo title;
        const Part *part = findPart(gameId);
        if (!part)
            return title;
        title.name = part->name;
        title.version = installedVersion(gameId, dir);
        if (!title.version.empty())
            title.language = "English";
        return title;
    }

    Error verifyGameFiles(const std::string &gameId, const std::filesystem::path &dir) const override {
        return paganitzu::verifyGameFiles(gameId, dir);
    }

    GameplayCapabilities gameplayCapabilities(const std::string &gameId) const override {
        GameplayCapabilities caps;
        const Part *part = findPart(gameId);
        if (!part)
            return caps;
        if (isPlayed(part)) {
            caps.nativeControls = NativeControls::kLauncherOnly;
            caps.actionBindings = true;
            caps.resume = true;
            // Everything goes by the system's clock, which the pause stops.
            caps.manualPause = true;
            caps.maximumSafeFps = 240;
            return caps;
        }
        caps.resumeRestriction = kNotPlayedYet;
        caps.pauseRestriction = kNotPlayedYet;
        caps.fpsRestriction = kNotPlayedYet;
        return caps;
    }

    std::vector<SavedGameInfo> savedGames(const GameTarget &target) const override {
        const Part *part = findPart(target.gameId);
        return isPlayed(part) ? listSaves(part->number, target) : std::vector<SavedGameInfo>{};
    }

    std::vector<InputAction> inputActions(const std::string &gameId) const override {
        const Part *part = findPart(gameId);
        return isPlayed(part) ? playActions(part->number) : std::vector<InputAction>{};
    }

    std::unique_ptr<Engine> create(System &system, const GameTarget &target) const override {
        return std::make_unique<PaganitzuEngine>(system, target);
    }
};

} // namespace

} // namespace reluva::paganitzu

namespace reluva {

const MetaEngine &paganitzuMetaEngine() {
    static const paganitzu::PaganitzuMetaEngine kInstance;
    return kInstance;
}

} // namespace reluva
