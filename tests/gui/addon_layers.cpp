// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Tests for Apply Patch... and Add Expansion... while the content system
// keeps a game's mods (P9.2): the add-on kept as official layers by the
// engine's own reading of it, the game's folder left as it was.

#include "gui/addon_layers.h"

#include "tests/support/test.h"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace reluva;
namespace stdfs = std::filesystem;

bool succeeded(const Error &error) {
    if (error)
        std::fprintf(stderr, "  error: %s\n", error.message.c_str());
    return !error;
}

void writeFile(const stdfs::path &file, const std::string &text) {
    stdfs::create_directories(file.parent_path());
    std::ofstream(file, std::ios::binary) << text;
}

// An engine whose patch is a layer of the files the plan names, and whose
// expansion it can't keep apart.
class AddOnEngine : public MetaEngine {
public:
    const char *id() const override { return "addons"; }
    const char *name() const override { return "Add-ons"; }
    std::vector<DetectedGame> detect(const stdfs::path & /*dir*/) const override { return {}; }
    std::unique_ptr<Engine> create(System & /*system*/, const GameTarget & /*target*/) const override {
        return nullptr;
    }
    AddonLayers addonLayers(const std::string & /*gameId*/) const override { return {"patch", ""}; }
    Error addOnLayers(const GameTarget & /*target*/, const ImportPlan &plan, bool expansion,
                      std::vector<OfficialLayerPlan> &out) const override {
        if (expansion)
            return Error::fail("no expansion here");
        auto files = std::make_shared<const ImportPlan>(plan);
        OfficialLayerPlan patch;
        patch.id = "patch";
        patch.sourceRelease = std::string(kBaseContentRelease);
        patch.resultRelease = "1.1";
        for (const ImportPlan::File &file : files->files)
            patch.files.push_back(importLayerSource(files, file, file.to));
        out = {std::move(patch)};
        return Error::success();
    }
};

void testStatus(const stdfs::path & /*tmp*/) {
    const AddonLayers layers{"patch", ""};
    const GameAddons available{AddonStatus::kAvailable, AddonStatus::kAvailable};
    // Stored, it's installed; an add-on with no layer isn't offered.
    GameAddons shown = addonsWithLayers(available, layers, {"patch"});
    CHECK(shown.patch == AddonStatus::kInstalled && shown.expansion == AddonStatus::kUnsupported);
    shown = addonsWithLayers(available, layers, {"other"});
    CHECK(shown.patch == AddonStatus::kAvailable);
    // What the folder has stays as the engine said.
    shown = addonsWithLayers({AddonStatus::kInstalled, AddonStatus::kUnsupported}, {"", ""}, {});
    CHECK(shown.patch == AddonStatus::kInstalled && shown.expansion == AddonStatus::kUnsupported);
}

void testKeep(const stdfs::path &tmp) {
    const stdfs::path data = tmp / "data";
    const stdfs::path main = data / "reluva.ini";
    const stdfs::path game = tmp / "game";
    writeFile(game / "asset", "base");
    writeFile(tmp / "patch" / "asset", "patched");
    stdfs::create_directories(data);
    Config config;
    CHECK(!config.load(main));
    config.set("Game", "engine", "addons");
    config.set("Game", "gameid", "game");
    config.set("Game", "path", game.string());
    CHECK(!config.save());
    const ContentStorageRoots roots{data, data, data, data};
    ContentManager manager;
    CHECK(succeeded(manager.open(roots, main, "Game", "game", game)));
    GameTarget target;
    target.target = "Game";
    target.engineId = "addons";
    target.gameId = "game";
    target.path = game;
    ImportPlan plan;
    plan.files.push_back({tmp / "patch" / "asset", "asset", 7});
    const AddOnEngine engine;

    // An expansion the engine can't keep apart keeps nothing.
    const Error refused = keepAddOn(engine, manager, target, plan, true);
    CHECK(refused && refused.message == "no expansion here");
    std::vector<std::string> stored;
    CHECK(succeeded(storedOfficialLayers(roots, config, "Game", stored)) && stored.empty());

    CHECK(succeeded(keepAddOn(engine, manager, target, plan, false)));
    std::ifstream in(game / "asset");
    CHECK(std::string(std::istreambuf_iterator<char>(in), {}) == "base");
    CHECK((manager.targetOfficial() == std::vector<std::string>{"patch"}));
    // The launcher's own copy of reluva.ini takes the content keys.
    manager.syncTo(config);
    CHECK(succeeded(storedOfficialLayers(roots, config, "Game", stored)) &&
          (stored == std::vector<std::string>{"patch"}));
    CHECK(config.get("Game", "content.release_layers") == "patch");
}

} // namespace

static const reluva::test::Suite kSuite("gui.unit.addon_layers", {
                                                                     {"status", testStatus},
                                                                     {"kept as layers", testKeep},
                                                                 });
