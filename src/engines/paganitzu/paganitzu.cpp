// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Paganitzu: the engine's MetaEngine (its three parts and the releases it
// recognises) and its Engine, which can't play them yet.

#include "engines/engine.h"
#include "engines/paganitzu/detection.h"

namespace reluva::paganitzu {

namespace {

const char *const kNotPlayedYet = "Reluva recognises Paganitzu, but can't play it yet.";

/** The game running: for now, the reason it can't. */
class PaganitzuEngine : public Engine {
public:
    Error run() override { return Error::fail(kNotPlayedYet); }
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
        if (!findPart(gameId))
            return caps;
        caps.resumeRestriction = kNotPlayedYet;
        caps.pauseRestriction = kNotPlayedYet;
        caps.fpsRestriction = kNotPlayedYet;
        return caps;
    }

    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return std::make_unique<PaganitzuEngine>();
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
