// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// A game target with registered mods and a selected profile, started the
// way the launcher starts one, for tests of what engines get from a
// launch session.

#pragma once

#include "common/archive.h"
#include "common/content_manager.h"
#include "tests/support/test.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace reluva::test {

/** Whether `error` is success, printing it if not, so a failure says why. */
inline bool succeeded(const Error &error) {
    if (error)
        std::fprintf(stderr, "  error: %s\n", error.message.c_str());
    return !error;
}

inline void writeFile(const std::filesystem::path &path, const std::string &text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

/** A file as the set would supply it, or "(missing)". */
inline std::string readFile(const SearchSet &set, const std::string &name) {
    std::vector<uint8_t> bytes;
    if (set.read(name, bytes))
        return "(missing)";
    return {bytes.begin(), bytes.end()};
}

/**
 * Elite Force with a base folder and five registered mods: overlays alpha
 * and beta, enabled in that order in the selected profile "Main"; native
 * mods campaign and story; and unused, never enabled.
 */
struct ContentFixture {
    std::filesystem::path data;
    std::filesystem::path main;
    std::filesystem::path game;
    std::filesystem::path mods;
    ContentManager manager;
    std::string alpha;
    std::string beta;
    std::string campaign;
    std::string story;
    std::string unused;
    std::string profile;

    explicit ContentFixture(const std::filesystem::path &tmp)
        : data(tmp / "data"), main(tmp / "data" / "reluva.ini"), game(tmp / "game"), mods(tmp / "mods") {
        std::filesystem::create_directories(data);
        writeFile(game / "asset", "base");
        writeFile(game / "only-base", "base");
        writeFile(mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\n");
        writeFile(mods / "alpha" / "asset", "alpha");
        writeFile(mods / "alpha" / "maps" / "alpha.map", "alpha");
        writeFile(mods / "beta" / "reluva.mod.ini", "[mod]\nschema=1\nname=Beta\n");
        writeFile(mods / "beta" / "Asset", "beta");
        writeFile(mods / "campaign" / "reluva.mod.ini", "[mod]\nschema=1\nid=campaign\nname=Campaign\ntype=native\n");
        writeFile(mods / "campaign" / "asset", "campaign");
        writeFile(mods / "Story" / "reluva.mod.ini", "[mod]\nschema=1\ntype=native\n");
        writeFile(mods / "Story" / "asset", "story");
        writeFile(mods / "unused" / "reluva.mod.ini", "[mod]\nschema=1\nname=Unused\n");
        writeFile(mods / "unused" / "secret", "unused");
        Config config;
        CHECK(!config.load(main));
        config.set("Elite Force", "engine", "idtech3");
        config.set("Elite Force", "gameid", "stvef");
        config.set("Elite Force", "path", game.string());
        CHECK(!config.save());
        CHECK(succeeded(manager.open({data, data, data, data}, main, "Elite Force", "stvef", game)));
        CHECK(succeeded(manager.addModFolder(mods / "alpha", alpha)));
        CHECK(succeeded(manager.addModFolder(mods / "beta", beta)));
        CHECK(succeeded(manager.addModFolder(mods / "campaign", campaign)));
        CHECK(succeeded(manager.addModFolder(mods / "Story", story)));
        CHECK(succeeded(manager.addModFolder(mods / "unused", unused)));
        CHECK(succeeded(manager.createProfile("Main", profile)));
        CHECK(succeeded(manager.setEnabled(profile, alpha, true)));
        CHECK(succeeded(manager.setEnabled(profile, beta, true)));
        CHECK(succeeded(manager.select(profile)));
    }

    /** The game's own files, as an engine would have mounted them. */
    void base(SearchSet &set) const {
        auto archive = std::make_unique<DirectoryArchive>();
        CHECK(!archive->open(game));
        set.add(std::move(archive), 0);
    }

    /** Start the selected profile as the launcher does; null if it can't. */
    std::shared_ptr<const ContentSession> start(ContentSupport support = {true, true},
                                                std::vector<std::string> capabilities = {}) {
        auto game = baseContentGame("idtech3", "stvef", "install", support);
        game.capabilities = std::move(capabilities);
        return startGame(game);
    }

    /**
     * The same, as `game` describes Elite Force, choosing its official
     * layers in the profile first.
     */
    std::shared_ptr<const ContentSession> startGame(const ContentGame &game, std::vector<std::string> official) {
        // The manager has no way to choose them yet, so it is written as
        // the manager would.
        ContentManagementPaths paths;
        CHECK(succeeded(contentManagementPaths({data, data, data, data}, paths)));
        const auto *found = manager.findProfile(profile);
        CHECK(found != nullptr);
        if (!found)
            return nullptr;
        auto stored = *found;
        stored.choices.officialContent = std::move(official);
        CHECK(succeeded(writeStoredContentProfile(paths.profiles, stored)));
        return startGame(game);
    }

    /** The same, as `game` describes Elite Force. */
    std::shared_ptr<const ContentSession> startGame(const ContentGame &game) {
        std::optional<ContentSessionReview> review;
        std::shared_ptr<const ContentSession> session;
        if (succeeded(manager.prepareLaunch(game, review)) && review)
            CHECK(succeeded(manager.startLaunch(game, *review, false, session)));
        return session;
    }
};

} // namespace reluva::test
