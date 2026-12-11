// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_search.h"

#include "tests/support/content_fixture.h"

#include <fstream>
#include <limits>

using namespace reluva;
using namespace reluva::test;

namespace {

void testLooseLayers(const std::filesystem::path &tmp) {
    ContentFixture fixture(tmp);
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
    CHECK(succeeded(mountContentSession(*session, set, 100, 10)));
    CHECK(set.size() == 3);
    CHECK(readFile(set, "asset") == "beta");
    CHECK(readFile(set, "only-base") == "base");
    CHECK(readFile(set, "maps/alpha.map") == "alpha");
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
    ContentFixture fixture(tmp);
    CHECK(succeeded(fixture.manager.setEnabled(fixture.profile, fixture.campaign, true)));
    CHECK(succeeded(fixture.manager.setNative(fixture.profile, fixture.campaign)));
    const auto session = fixture.start();
    if (!session)
        return;

    // A native mod needs its engine's opener; a failure adds nothing.
    SearchSet set;
    fixture.base(set);
    CHECK(mountContentSession(*session, set, 100, 10));
    CHECK(set.size() == 1 && readFile(set, "asset") == "base");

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
    CHECK(succeeded(mountContentSession(*session, set, 100, 10, engineOpener)));
    CHECK(seen.size() == 3 && set.size() == 5);
    CHECK(readFile(set, "asset") == "beta");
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
    ContentFixture fixture(tmp);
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
