// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_identity.h"

#include "common/config.h"
#include "tests/support/test.h"

#include <fstream>

using namespace reluva;

namespace {

void testIdentity(const std::filesystem::path &) {
    Config config;
    config.set("old name", "engine", "test");
    config.set("other", "engine", "test");
    std::string first, second;
    CHECK(!ensureContentTargetIdentity(config, "old name", first));
    CHECK(first.size() == 32);
    CHECK(!ensureContentTargetIdentity(config, "other", second));
    CHECK(first != second);
    for (const auto &[key, value] : config.values("old name"))
        config.set("new name", key, value);
    config.removeSection("old name");
    CHECK(!ensureContentTargetIdentity(config, "new name", second));
    CHECK(first == second);
    config.set("other", "content.target_id", first);
    CHECK(ensureContentTargetIdentity(config, "new name", second));
}

void testRegistry(const std::filesystem::path &tmp) {
    const auto a = tmp / "mod-a";
    const auto b = tmp / "mod-b";
    const auto renamed = tmp / "renamed";
    std::filesystem::create_directory(a);
    std::filesystem::create_directory(b);
    std::ofstream(a / "asset") << "original";
    const auto path = tmp / "registry.ini";
    LocalModRegistry registry;
    CHECK(!registry.load(path));
    std::string first, second, again;
    CHECK(!registry.registerFolder("game", a, "package", first));
    CHECK(!registry.registerFolder("game", b, "package", second));
    CHECK(first != second);
    CHECK(!registry.registerFolder("game", a, "package", again));
    CHECK(first == again);
    CHECK(registry.registerFolder("game", a, "other", again));
    CHECK(!registry.save());
    LocalModRegistry restored;
    CHECK(!restored.load(path));
    CHECK(restored.records().size() == 2);
    CHECK(restored.relocate(first, b));
    std::filesystem::rename(a, renamed);
    CHECK(restored.relocate(first, b));
    CHECK(!restored.relocate(first, renamed));
    CHECK(!restored.save());
    CHECK(registry.save()); // stale registry must not overwrite relocation
    CHECK(!registry.load(path));
    CHECK(!registry.registerFolder("game", renamed, "package", again));
    CHECK(first == again);
    CHECK(std::filesystem::is_regular_file(renamed / "asset"));
    CHECK(!std::filesystem::exists(renamed / "reluva.mod.ini"));
    std::ofstream(path) << "[registry]\nschema=2\n";
    CHECK(registry.load(path));
    CHECK(registry.records().size() == 2);
    CHECK(registry.save());
    std::ofstream(path) << "[registry]\nschema=1\n[reluva]\nextra=bad\n";
    CHECK(registry.load(path));
    CHECK(registry.records().size() == 2);
    LocalModRecovery inspection;
    CHECK(!LocalModRegistry::inspectRecovery(path, inspection));
    CHECK(inspection.records().size() == 2);
    std::ofstream(path, std::ios::app) << "; changed after inspection\n";
    CHECK(registry.confirmRecovery(inspection));
    CHECK(!LocalModRegistry::inspectRecovery(path, inspection));
    CHECK(!registry.confirmRecovery(inspection));
    CHECK(registry.confirmRecovery(inspection));
    CHECK(restored.save());
    CHECK(registry.records().size() == 2);
    // Recovery restores the previous paths, including missing folders.
    CHECK(!registry.load(path));
    CHECK(registry.records().size() == 2);
}

} // namespace

static const reluva::test::Suite kSuite("common.unit.content_identity", {
    {"stable target identity", testIdentity},
    {"local mod registry", testRegistry},
    {"registry physical aliases", [](const std::filesystem::path &tmp) {
        const auto folder = tmp / "mod";
        std::filesystem::create_directory(folder);
        const auto alias = tmp / "alias";
        std::error_code ec;
        std::filesystem::create_directory_symlink(folder, alias, ec);
        if (ec)
            return;
        Config file;
        const auto path = tmp / "aliases.ini";
        CHECK(!file.loadStrict(path, true));
        file.set("registry", "schema", "1");
        const auto a = "mod:" + std::string(32, 'a');
        const auto b = "mod:" + std::string(32, 'b');
        for (const auto &section : {a, b}) {
            file.set(section, "game", "game");
            file.set(section, "package", "pack");
        }
        file.set(a, "folder", std::filesystem::canonical(folder).generic_string());
        file.set(b, "folder", std::filesystem::absolute(alias).generic_string());
        CHECK(!file.saveStrictAtomic());
        LocalModRegistry registry;
        CHECK(registry.load(path));
    }},
});
