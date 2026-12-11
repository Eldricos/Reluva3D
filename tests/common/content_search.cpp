// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_manager.h"
#include "common/content_search.h"

#include "tests/support/test.h"

#include <cstdio>
#include <fstream>
#include <limits>

using namespace reluva;

namespace {

bool ok(const Error &error) {
    if (error)
        std::fprintf(stderr, "  error: %s\n", error.message.c_str());
    return !error;
}

void write(const std::filesystem::path &path, const std::string &text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

std::string read(const SearchSet &set, const std::string &name) {
    std::vector<uint8_t> bytes;
    if (set.read(name, bytes))
        return "(missing)";
    return {bytes.begin(), bytes.end()};
}

// A game with a base folder and four registered mods: two overlays, a
// native mod and one never enabled.
struct Fixture {
    std::filesystem::path data;
    std::filesystem::path main;
    std::filesystem::path game;
    std::filesystem::path mods;
    ContentManager manager;
    std::string alpha;
    std::string beta;
    std::string campaign;
    std::string unused;
    std::string profile;

    explicit Fixture(const std::filesystem::path &tmp)
        : data(tmp / "data"), main(tmp / "data" / "reluva.ini"), game(tmp / "game"), mods(tmp / "mods") {
        std::filesystem::create_directories(data);
        write(game / "asset", "base");
        write(game / "only-base", "base");
        write(mods / "alpha" / "reluva.mod.ini", "[mod]\nschema=1\nname=Alpha\n");
        write(mods / "alpha" / "asset", "alpha");
        write(mods / "alpha" / "maps" / "alpha.map", "alpha");
        write(mods / "beta" / "reluva.mod.ini", "[mod]\nschema=1\nname=Beta\n");
        write(mods / "beta" / "Asset", "beta");
        write(mods / "campaign" / "reluva.mod.ini", "[mod]\nschema=1\nname=Campaign\ntype=native\n");
        write(mods / "campaign" / "asset", "campaign");
        write(mods / "unused" / "reluva.mod.ini", "[mod]\nschema=1\nname=Unused\n");
        write(mods / "unused" / "secret", "unused");
        Config config;
        CHECK(!config.load(main));
        config.set("Elite Force", "engine", "idtech3");
        config.set("Elite Force", "gameid", "stvef");
        config.set("Elite Force", "path", game.string());
        CHECK(!config.save());
        CHECK(ok(manager.open({data, data, data, data}, main, "Elite Force", "stvef", game)));
        CHECK(ok(manager.addModFolder(mods / "alpha", alpha)));
        CHECK(ok(manager.addModFolder(mods / "beta", beta)));
        CHECK(ok(manager.addModFolder(mods / "campaign", campaign)));
        CHECK(ok(manager.addModFolder(mods / "unused", unused)));
        CHECK(ok(manager.createProfile("Main", profile)));
        CHECK(ok(manager.setEnabled(profile, alpha, true)));
        CHECK(ok(manager.setEnabled(profile, beta, true)));
        CHECK(ok(manager.select(profile)));
    }

    // The game's own files, as an engine would have mounted them.
    void base(SearchSet &set) const {
        auto archive = std::make_unique<DirectoryArchive>();
        CHECK(!archive->open(game));
        set.add(std::move(archive), 0);
    }

    std::shared_ptr<const ContentSession> start() {
        const auto game = baseContentGame("idtech3", "stvef", "install", {true, true});
        std::optional<ContentSessionReview> review;
        std::shared_ptr<const ContentSession> session;
        if (ok(manager.prepareLaunch(game, review)) && review)
            CHECK(ok(manager.startLaunch(game, *review, false, session)));
        return session;
    }
};

void testLooseLayers(const std::filesystem::path &tmp) {
    Fixture fixture(tmp);
    const auto session = fixture.start();
    if (!session)
        return;
    const auto layers = contentSearchLayers(*session);
    CHECK(layers.size() == 2);
    if (layers.size() == 2)
        CHECK(layers[0].id == "mod:" + fixture.alpha && layers[1].id == "mod:" + fixture.beta &&
              std::filesystem::equivalent(layers[1].folder, fixture.mods / "beta") && layers[1].mod &&
              layers[1].mod->name == "Beta");

    SearchSet set;
    fixture.base(set);
    CHECK(ok(mountContentSession(*session, set, 100, 10)));
    CHECK(set.size() == 3);
    CHECK(read(set, "asset") == "beta");
    CHECK(read(set, "only-base") == "base");
    CHECK(read(set, "maps/alpha.map") == "alpha");
    // Neither a manifest nor a mod that isn't enabled can be reached.
    CHECK(!set.has("reluva.mod.ini") && !set.has("secret"));
    const auto names = set.list();
    CHECK((names == std::vector<std::string>{"Asset", "maps/alpha.map", "only-base"}));

    // The mods' own files are left as they were.
    std::ifstream in(fixture.mods / "alpha" / "asset");
    std::string bytes;
    in >> bytes;
    CHECK(bytes == "alpha");
}

void testEngineOpeners(const std::filesystem::path &tmp) {
    Fixture fixture(tmp);
    CHECK(ok(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(ok(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    const auto session = fixture.start();
    if (!session)
        return;

    // A native mod needs its engine's opener; a failure adds nothing.
    SearchSet set;
    fixture.base(set);
    CHECK(mountContentSession(*session, set, 100, 10));
    CHECK(set.size() == 1 && read(set, "asset") == "base");

    // An engine applying its native mod another way leaves it out here, and
    // can rank several archives inside one layer.
    std::vector<std::string> seen;
    const auto engineOpener = [&](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
        seen.push_back(layer.id);
        if (layer.kind == ContentKind::kNativeMod)
            return Error::success();
        if (Error e = openLooseContentLayer(layer, out))
            return e;
        auto again = std::make_unique<DirectoryArchive>();
        if (Error e = again->open(layer.folder))
            return e;
        out.push_back({std::move(again), 9});
        return Error::success();
    };
    CHECK(ok(mountContentSession(*session, set, 100, 10, engineOpener)));
    CHECK(seen.size() == 3 && set.size() == 5);
    CHECK(read(set, "asset") == "beta");
    const auto archives = set.archives();
    CHECK(archives.size() == 5 &&
          std::filesystem::equivalent(std::filesystem::path(archives[0]->describe()), fixture.mods / "beta"));

    // Out-of-range ranks, spans and priorities are refused whole.
    const auto outOfLayer = [](const ContentSearchLayer &layer, std::vector<ContentLayerArchive> &out) {
        if (layer.kind == ContentKind::kNativeMod)
            return Error::success();
        if (Error e = openLooseContentLayer(layer, out))
            return e;
        out.back().rank = 10;
        return Error::success();
    };
    CHECK(mountContentSession(*session, set, 100, 10, outOfLayer));
    CHECK(mountContentSession(*session, set, 100, 0, engineOpener));
    const auto nothing = [](const ContentSearchLayer &, std::vector<ContentLayerArchive> &) {
        return Error::success();
    };
    CHECK(mountContentSession(*session, set, 100, 0, nothing));
    CHECK(mountContentSession(*session, set, std::numeric_limits<int>::max() - 5, 10, engineOpener));
    CHECK(set.size() == 5);
}

void testMovedFolder(const std::filesystem::path &tmp) {
    Fixture fixture(tmp);
    const auto session = fixture.start();
    if (!session)
        return;
    // Gone after the session started: the start fails rather than playing
    // without it.
    std::filesystem::rename(fixture.mods / "beta", fixture.mods / "moved");
    SearchSet set;
    fixture.base(set);
    CHECK(mountContentSession(*session, set, 100, 10));
    CHECK(set.size() == 1);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_search", {
                                                                          {"loose layers", testLooseLayers},
                                                                          {"engine openers", testEngineOpeners},
                                                                          {"moved folder", testMovedFolder},
                                                                      });
