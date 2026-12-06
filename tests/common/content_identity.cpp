// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_identity.h"

#include "common/config.h"
#include "common/content_limits.h"
#include "tests/support/test.h"

#include <fstream>

using namespace reluva;

namespace {

void testBoundedIdentityAllocation(const std::filesystem::path &) {
    const std::string occupied(32, 'a');
    const std::string available(32, 'b');
    std::string out = "unchanged";
    unsigned attempts = 0;
    const auto check = [&](std::string_view candidate, bool &exists) {
        exists = candidate == occupied;
        return Error::success();
    };
    CHECK(!allocateContentIdentity(out, check, [&](std::string &candidate) {
        candidate = ++attempts < 3 ? occupied : available;
        return Error::success();
    }));
    CHECK(attempts == 3);
    CHECK(out == available);
    attempts = 0;
    CHECK(allocateContentIdentity(out, check, [&](std::string &candidate) {
        ++attempts;
        candidate = occupied;
        return Error::success();
    }));
    CHECK(attempts == 16);
    CHECK(out == available);
    CHECK(allocateContentIdentity(out, check, [](std::string &candidate) {
        candidate = "invalid";
        return Error::success();
    }));
    CHECK(out == available);
    CHECK(allocateContentIdentity(
        out, [](std::string_view, bool &) { return Error::fail("Injected occupancy failure"); },
        [&](std::string &candidate) {
            candidate = available;
            return Error::success();
        }));
    CHECK(out == available);
    CHECK(allocateContentIdentity(out, check, [](std::string &) { return Error::fail("Injected generator failure"); }));
    CHECK(out == available);
}

void testIdentity(const std::filesystem::path &) {
    Config config;
    config.set("old name", "engine", "test");
    config.set("other", "engine", "test");
    std::string first;
    std::string second;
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

void testRegistryDomainRecovery(const std::filesystem::path &tmp) {
    const auto path = tmp / "domain-registry.ini";
    LocalModRegistry registry;
    CHECK(!registry.load(path));
    CHECK(!registry.save());
    CHECK(registry.saveDetailed([](ConfigSavePoint point) { return point == ConfigSavePoint::kBackup; }).state ==
          ConfigSaveState::kRecoveryRequired);
    CHECK(LocalModRegistry::reconcile(path).state == ConfigReconcileState::kCompleted);
    CHECK(!registry.load(path));
    ConfigQuarantine inspection;
    CHECK(LocalModRegistry::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, inspection));
    std::ofstream(path) << "[registry]\nschema=999\n";
    CHECK(!LocalModRegistry::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, inspection));
    std::filesystem::path preserved;
    CHECK(!Config::confirmQuarantine(inspection, preserved));
    CHECK(std::filesystem::exists(preserved));
    CHECK(!registry.recover(path));
    CHECK(registry.records().empty());
    const auto folder = tmp / "recovery-copy";
    std::filesystem::create_directory(folder);
    std::string id;
    CHECK(!registry.registerFolder("game", folder, "package", id));
    CHECK(registry.records().size() == 1);
    const auto record = registry.records().front();
    auto previous = path;
    previous += ".previous";
    CHECK(!registry.save());
    std::filesystem::resize_file(previous, kRegistryIniLimit + 1);
    ConfigQuarantine previousInspection;
    CHECK(!LocalModRegistry::inspectQuarantine(path, ConfigRecoveryFile::kPrevious, previousInspection));
    CHECK(previousInspection.oversized());
    CHECK(previousInspection.size() == kRegistryIniLimit + 1);
    const auto previousResult = Config::confirmQuarantineDetailed(previousInspection);
    CHECK(previousResult.state == ConfigSaveState::kCommitted);
    CHECK(!std::filesystem::exists(previous));
    CHECK(std::filesystem::file_size(previousResult.preservedPath) == kRegistryIniLimit + 1);
    CHECK(!registry.load(path));
    CHECK(registry.records().size() == 1);
    CHECK(registry.records().front() == record);
    std::filesystem::resize_file(path, kRegistryIniLimit + 1);
    CHECK(registry.load(path));
    CHECK(registry.records().size() == 1);
    CHECK(registry.records().front() == record);
    ConfigQuarantine oversized;
    CHECK(!LocalModRegistry::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, oversized));
    CHECK(oversized.oversized());
    CHECK(oversized.size() == kRegistryIniLimit + 1);
    const auto result = Config::confirmQuarantineDetailed(oversized);
    CHECK(result.state == ConfigSaveState::kCommitted);
    CHECK(!std::filesystem::exists(path));
    CHECK(std::filesystem::file_size(result.preservedPath) == kRegistryIniLimit + 1);
}

void testRegistryRemovalAndRelocation(const std::filesystem::path &tmp) {
    const auto folder = tmp / "copy";
    const auto destination = tmp / "moved";
    std::filesystem::create_directory(folder);
    std::ofstream(folder / "asset") << "original";
    LocalModRegistry registry;
    const auto path = tmp / "registry.ini";
    CHECK(!registry.load(path));
    std::string id;
    CHECK(!registry.registerFolder("game", folder, "package", id));
    CHECK(!registry.save());
    const auto original = registry.records().front();
    CHECK(registry.removeRecord(original, {}));
    CHECK(registry.removeRecord(original, [](std::string_view, bool &referenced) {
        referenced = true;
        return Error::success();
    }));
    CHECK(registry.removeRecord(
        original, [](std::string_view, bool &) { return Error::fail("Reference inventory unavailable"); }));
    std::filesystem::rename(folder, destination);
    LocalModRelocation observation;
    const LocalModMetadata metadata{"Updated", "2", "moved", ""};
    CHECK(!registry.inspectRelocation(id, destination, "package", metadata, observation));
    CHECK(observation.metadataDiffers());
    CHECK(registry.confirmRelocation(observation, false));
    CHECK(registry.records().front() == original);
    CHECK(!registry.confirmRelocation(observation, true));
    CHECK(registry.confirmRelocation(observation, true));
    CHECK(registry.records().front().id == id);
    CHECK(registry.records().front().metadata == metadata);
    CHECK(!registry.associateGame(id, "other-game"));
    const auto beforeImmediate = registry.records().front();
    const auto finalFolder = tmp / "final";
    CHECK(registry.relocate(id, finalFolder));
    CHECK(registry.records().front() == beforeImmediate);
    std::filesystem::rename(destination, finalFolder);
    CHECK(registry.relocate(id, destination));
    CHECK(registry.records().front() == beforeImmediate);
    CHECK(!registry.relocate(id, finalFolder));
    auto expected = beforeImmediate;
    expected.folder = std::filesystem::canonical(finalFolder);
    CHECK(registry.records().front() == expected);
    CHECK(!registry.save());
    CHECK(!registry.load(path));
    CHECK(registry.records().front() == expected);
    const auto updated = registry.records().front();
    const auto unreferenced = [](std::string_view, bool &referenced) {
        referenced = false;
        return Error::success();
    };
    CHECK(registry.removeRecord(original, unreferenced));
    CHECK(!registry.removeRecord(updated, unreferenced));
    CHECK(!registry.save());
    CHECK(!registry.load(path));
    CHECK(registry.records().empty());
    CHECK(std::filesystem::is_regular_file(finalFolder / "asset"));
}

void testRegistryMetadata(const std::filesystem::path &tmp) {
    const auto folder = tmp / "copy";
    std::filesystem::create_directory(folder);
    const auto path = tmp / "metadata.ini";
    LocalModRegistry registry;
    CHECK(!registry.load(path));
    std::string id;
    CHECK(!registry.registerFolder("game", folder, "original", id));
    const auto initial = registry.records().front();
    const LocalModMetadata metadata{"Display name", "1.2", "copy", "native"};
    CHECK(registry.reconcileMetadata(initial, "different", metadata, false));
    CHECK(registry.records().front() == initial);
    CHECK(!registry.reconcileMetadata(initial, "original", metadata, false));
    CHECK(registry.reconcileMetadata(initial, "original", metadata, false));
    const auto updated = registry.records().front();
    CHECK(!registry.reconcileMetadata(updated, "different", metadata, true));
    CHECK(!registry.save());
    std::filesystem::remove(folder);
    CHECK(!registry.load(path));
    CHECK(registry.records().front().id == id);
    CHECK(registry.records().front().packageId == "different");
    CHECK(registry.records().front().metadata == metadata);
}

void testRegistryAssociations(const std::filesystem::path &tmp) {
    const auto folder = tmp / "copy";
    std::filesystem::create_directory(folder);
    const auto path = tmp / "legacy.ini";
    const std::string id(32, 'a');
    const auto section = "mod:" + id;
    Config legacy;
    CHECK(!legacy.loadStrict(path, true));
    legacy.set("registry", "schema", "1");
    legacy.set(section, "game", "first");
    legacy.set(section, "package", "package");
    const auto encoded = std::filesystem::canonical(folder).generic_u8string();
    legacy.set(section, "folder", std::string(encoded.begin(), encoded.end()));
    legacy.set(section, "ordinary_extension", "retained");
    CHECK(!legacy.saveStrictAtomic());
    LocalModRegistry registry;
    CHECK(!registry.load(path));
    CHECK(registry.records().size() == 1);
    CHECK(registry.records()[0].associatedWith("first"));
    CHECK(!registry.records()[0].associatedWith("second"));
    std::string observed;
    CHECK(registry.registerFolder("second", folder, "package", observed));
    CHECK(!registry.associateGame(id, "second"));
    CHECK(!registry.associateGame(id, "second"));
    CHECK(registry.associateGame(id, "Invalid"));
    CHECK(!registry.registerFolder("second", folder, "package", observed));
    CHECK(observed == id);
    CHECK(registry.records().size() == 1);
    CHECK(!registry.save());
    CHECK(!registry.load(path));
    CHECK(registry.records()[0].associatedGames == std::vector<std::string>{"second"});
    Config migrated;
    CHECK(!migrated.loadStrict(path, false, kRegistryIniLimit, IniValueEncoding::kManaged));
    CHECK(migrated.get("registry", "schema") == "2");
    CHECK(migrated.get(section, "ordinary_extension") == "retained");
    CHECK(migrated.get(section, "associated_games") == "second");
    std::filesystem::remove(folder);
    CHECK(!registry.load(path));
    CHECK(registry.records()[0].associatedWith("second"));
}

void testRegistryFolderDiagnostics(const std::filesystem::path &tmp) {
    const auto folder = tmp / "copy";
    const auto missing = tmp / "missing";
    const auto unsafe = tmp / "unsafe";
    std::filesystem::create_directory(folder);
    std::filesystem::create_directory(missing);
    std::filesystem::create_directory(unsafe);
    const auto path = tmp / "diagnostics.ini";
    LocalModRegistry registry;
    CHECK(!registry.load(path));
    std::string a;
    std::string b;
    std::string c;
    CHECK(!registry.registerFolder("game", folder, "package", a));
    CHECK(!registry.registerFolder("game", missing, "package", b));
    CHECK(!registry.registerFolder("game", unsafe, "package", c));
    CHECK(!registry.save());
    std::filesystem::remove(missing);
    std::filesystem::remove(unsafe);
    std::ofstream(unsafe) << "not a directory";
    CHECK(!registry.load(path));
    CHECK(registry.records().size() == 3);
    const auto diagnostics = registry.folderDiagnostics();
    CHECK(diagnostics.size() == 3);
    for (const auto &diagnostic : diagnostics) {
        if (diagnostic.id == a)
            CHECK(diagnostic.state == LocalModFolderState::kAvailable);
        if (diagnostic.id == b)
            CHECK(diagnostic.state == LocalModFolderState::kMissing);
        if (diagnostic.id == c)
            CHECK(diagnostic.state == LocalModFolderState::kUnsafe);
    }
    CHECK(!registry.save());
    CHECK(!registry.load(path));
    CHECK(registry.records().size() == 3);
}

void testRegistryUnicodeFolder(const std::filesystem::path &tmp) {
    const auto folder = tmp / std::filesystem::path(u8"mod-\u00e9-\u6c34");
    std::filesystem::create_directory(folder);
    const auto path = tmp / "unicode-registry.ini";
    LocalModRegistry registry;
    CHECK(!registry.load(path));
    std::string id;
    CHECK(!registry.registerFolder("game", folder, "package", id));
    CHECK(!registry.save());
    LocalModRegistry restored;
    CHECK(!restored.load(path));
    CHECK(restored.records().size() == 1);
    std::string observed;
    CHECK(!restored.registerFolder("game", folder, "package", observed));
    CHECK(observed == id);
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
    std::string first;
    std::string second;
    std::string again;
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
    std::ofstream(path) << "[registry]\nschema=999\n";
    CHECK(registry.load(path));
    CHECK(registry.records().size() == 2);
    CHECK(registry.save());
    std::ofstream(path) << "[registry]\nschema=1\n[reluva]\nextra=bad\n";
    CHECK(registry.load(path));
    CHECK(registry.records().size() == 2);
    CHECK(!registry.recover(path));
    CHECK(restored.save());
    CHECK(registry.records().size() == 2);
    // Recovery restores the previous paths, including missing folders.
    CHECK(!registry.load(path));
    CHECK(registry.records().size() == 2);
}

} // namespace

static const reluva::test::Suite
    kSuite("common.unit.content_identity",
           {
               {"stable target identity", testIdentity},
               {"bounded identity allocation", testBoundedIdentityAllocation},
               {"local mod registry", testRegistry},
               {"registry Unicode folder round trip", testRegistryUnicodeFolder},
               {"registry folder diagnostics", testRegistryFolderDiagnostics},
               {"registry explicit game associations", testRegistryAssociations},
               {"registry last-known metadata", testRegistryMetadata},
               {"registry removal and relocation", testRegistryRemovalAndRelocation},
               {"registry domain quarantine and outcomes", testRegistryDomainRecovery},
               {"registry physical aliases",
                [](const std::filesystem::path &tmp) {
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
