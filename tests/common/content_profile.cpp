// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_profile.h"
#include "common/content_storage.h"

#include "common/config.h"
#include "common/content_identity.h"
#include "common/content_limits.h"
#include "tests/support/test.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <chrono>
#include <thread>
#include <cstdlib>
#include <cerrno>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#if defined(__linux__) || defined(__APPLE__)
#include <sys/xattr.h>
#endif
#include <signal.h>
#include <unistd.h>
#endif

using namespace reluva;

namespace {

void testProfiles(const std::filesystem::path &tmp) {
    Config config;
    CHECK(!config.loadChecked(tmp / "profiles.ini"));
    config.set("one", "engine", "test");
    config.set("two", "engine", "test");
    config.set(Config::kGlobalSection, "content.default.mods", "unwanted");
    ContentProfile profile{{"a", "b"}, {"patch"}, "b"};
    CHECK(!storeContentProfile(config, "one", "default", profile));
    CHECK(!storeContentProfile(config, "one", "vanilla", {}));
    CHECK(storeContentProfile(config, "one", "../bad", profile));
    CHECK(storeContentProfile(config, "one", "bad", {{"a"}, {}, "b"}));
    CHECK(!config.saveAtomic());
    Config restored;
    CHECK(!restored.loadChecked(tmp / "profiles.ini"));
    ContentProfile loaded;
    CHECK(!loadContentProfile(restored, "one", "default", loaded));
    CHECK(loaded.enabledMods == profile.enabledMods && loaded.officialContent == profile.officialContent &&
          loaded.nativeMod == "b");
    CHECK(!loadContentProfile(restored, "two", "default", loaded) && loaded.enabledMods.empty());
    CHECK(!loadContentProfile(restored, "one", "vanilla", loaded) && loaded.officialContent.empty());
    restored.set("one", "content.broken.mods", "a");
    CHECK(loadContentProfile(restored, "one", "broken", loaded));
    CHECK(loaded.enabledMods.empty());
    restored.set("one", "content.broken.schema", "");
    CHECK(loadContentProfile(restored, "one", "broken", loaded));
    restored.set("one", "content.broken.schema", "1");
    CHECK(loadContentProfile(restored, "one", "broken", loaded));
    CHECK(loaded.enabledMods.empty());
    restored.set("one", "content.broken.schema", "2");
    CHECK(loadContentProfile(restored, "one", "broken", loaded));
}

void testAtomic(const std::filesystem::path &tmp) {
    const auto path = tmp / "atomic.ini";
    Config config;
    CHECK(!config.loadChecked(path));
    config.set("game", "engine", "test");
    config.set(Config::kGlobalSection, "unrelated", "keep");
    CHECK(!saveContentProfile(config, "game", "default", {{"a"}, {}, {}}));
    CHECK(!saveContentProfile(config, "game", "default", {{"b"}, {}, {}}));
    Config restored;
    CHECK(!restored.loadChecked(path));
    ContentProfile loaded;
    CHECK(!loadContentProfile(restored, "game", "default", loaded));
    CHECK(loaded.enabledMods == std::vector<std::string>{"b"});
    CHECK(restored.get(Config::kGlobalSection, "unrelated") == "keep");
    CHECK(restored.loadChecked(tmp));
    CHECK(!loadContentProfile(restored, "game", "default", loaded));
    CHECK(loaded.enabledMods == std::vector<std::string>{"b"});

    // An invalid profile must not replace the existing disk configuration.
    CHECK(saveContentProfile(config, "game", "default", {{"a"}, {}, "missing"}));
    CHECK(!restored.loadChecked(path));
    CHECK(!loadContentProfile(restored, "game", "default", loaded));
    CHECK(loaded.enabledMods == std::vector<std::string>{"b"});

    config.set("game", "bad", "line\nother=value");
    CHECK(saveContentProfile(config, "game", "default", {{"c"}, {}, {}}));
    CHECK(!restored.loadChecked(path));
    CHECK(!loadContentProfile(restored, "game", "default", loaded));
    CHECK(loaded.enabledMods == std::vector<std::string>{"b"});
    config.unset("game", "bad");

    // Block the destination; failure must preserve the in-memory profile.
    std::filesystem::rename(path, tmp / "previous.ini");
    std::filesystem::create_directory(path);
    CHECK(saveContentProfile(config, "game", "default", {{"c"}, {}, {}}));
    CHECK(!loadContentProfile(config, "game", "default", loaded));
    CHECK(loaded.enabledMods == std::vector<std::string>{"b"});
    CHECK(!restored.loadChecked(tmp / "previous.ini"));
    CHECK(!loadContentProfile(restored, "game", "default", loaded));
    CHECK(loaded.enabledMods == std::vector<std::string>{"b"});
}

void testStrictConfig(const std::filesystem::path &tmp) {
    const auto path = tmp / "strict.ini";
    Config config;
    config.set("keep", "value", "original");
    CHECK(config.loadStrict(path));
    CHECK(config.get("keep", "value") == "original");
    CHECK(!config.loadStrict(path, true));
    std::ofstream(path, std::ios::binary) << "\xef\xbb\xbf[profile]\r\nname=Caf\xc3\xa9\r\n";
    CHECK(!config.loadStrict(path));
    CHECK(config.get("profile", "name") == "Caf\xc3\xa9");
    for (const auto *invalid :
         {"[profile]\nname=a\nname=b\n", "[profile]\n[profile]\n", "name=a\n", "[profile]\nbroken\n",
          "[profile]\nname=\xc0\xaf\n", "[profile]\nname=\xed\xa0\x80\n"}) {
        std::ofstream(path, std::ios::binary) << invalid;
        CHECK(config.loadStrict(path));
        CHECK(config.get("profile", "name") == "Caf\xc3\xa9");
    }
    config.set("profile", "name", "\xff");
    CHECK(config.saveRecoverable());
    // Invalid existing data must not be overwritten by either managed API.
    config.set("profile", "name", "valid");
    CHECK(config.saveStrictAtomic());
    CHECK(config.saveRecoverable());
    const auto fresh = tmp / "strict-fresh.ini";
    CHECK(!config.loadStrict(fresh, true));
    config.set("profile", "name", "\xff");
    CHECK(config.saveStrictAtomic());
    CHECK(!std::filesystem::exists(fresh));
    config.set("profile", "name", "valid");
    CHECK(!config.saveStrictAtomic());
    CHECK(!config.loadStrict(fresh));
    CHECK(config.get("profile", "name") == "valid");
    std::ofstream(path, std::ios::binary) << std::string(4 * 1024 * 1024 + 1, 'a');
    CHECK(config.loadStrict(path));
    CHECK(config.get("profile", "name") == "valid");
}

void testManagedEncoding(const std::filesystem::path &tmp) {
    const auto path = tmp / "encoded.ini";
    Config file;
    CHECK(!file.loadStrict(path, true, kProfileIniLimit, IniValueEncoding::kManaged));
    const std::string padded = " Caf\xc3\xa9 \t";
    const std::string literal = "@hex:6162";
    const std::string multiline = "first\nsecond";
    file.set("profile", "name", padded);
    file.set("profile", "future", literal);
    file.set("profile", "notes", multiline);
    CHECK(!file.saveRecoverable());
    Config read;
    CHECK(read.loadStrict(path));
    CHECK(!read.loadStrict(path, false, kProfileIniLimit, IniValueEncoding::kManaged));
    CHECK(read.get("profile", "name") == padded);
    CHECK(read.get("profile", "future") == literal);
    CHECK(read.get("profile", "notes") == multiline);
    read.set("profile", "name", "new");
    CHECK(!read.saveRecoverable());
    Config backup;
    CHECK(!backup.loadBackup(path, kProfileIniLimit, IniValueEncoding::kManaged));
    CHECK(backup.get("profile", "name") == padded);
    CHECK(!backup.restoreBackup(path));
    CHECK(!read.loadStrict(path, false, kProfileIniLimit, IniValueEncoding::kManaged));
    CHECK(read.get("profile", "name") == padded);
    std::ofstream(path) << "[profile]\nname=@hex:6162\n";
    CHECK(!read.loadStrict(path, false, kProfileIniLimit, IniValueEncoding::kManaged));
    CHECK(read.get("profile", "name") == literal);
    std::ofstream(path) << "; reluva-managed-values=1\n[profile]\nname=@hex:zz\n";
    CHECK(read.loadStrict(path, false, kProfileIniLimit, IniValueEncoding::kManaged));
    CHECK(read.get("profile", "name") == literal);
}

void testManagedLimits(const std::filesystem::path &tmp) {
    const auto path = tmp / "bounded.ini";
    Config file;
    CHECK(!file.loadStrict(path, true, 96));
    file.set("test", "value", std::string(128, 'x'));
    CHECK(file.saveRecoverable());
    CHECK(!std::filesystem::exists(path));
    file.set("test", "value", "small");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "second");
    CHECK(!file.saveRecoverable());
    Config backup;
    CHECK(!backup.loadBackup(path, 96));
    CHECK(backup.get("test", "value") == "small");
    CHECK(!backup.restoreBackup(path));
    backup.set("test", "value", std::string(128, 'x'));
    CHECK(backup.saveRecoverable());
    Config limited;
    CHECK(limited.loadStrict(path, false, 8));
    CHECK(!limited.loadStrict(path, false, 96));
    CHECK(limited.get("test", "value") == "small");
    CHECK(limited.loadStrict(path, false, kRegistryIniLimit + 1));

    // Exercise the actual format budgets, not only a small synthetic limit.
    for (const auto limit : {kManifestIniLimit, kProfileIniLimit, kPortableIniLimit, kRegistryIniLimit}) {
        const auto oversized = tmp / ("oversized-" + std::to_string(limit) + ".ini");
        const std::string header = "[test]\nvalue=boundary\n;";
        {
            std::ofstream stream(oversized, std::ios::binary);
            stream << header << std::string(static_cast<size_t>(limit - header.size()), 'x');
            CHECK(stream.good());
        }
        CHECK(std::filesystem::file_size(oversized) == limit);
        CHECK(!limited.loadStrict(oversized, false, limit, IniValueEncoding::kManaged));
        CHECK(limited.get("test", "value") == "boundary");
        {
            std::ofstream stream(oversized, std::ios::binary | std::ios::app);
            stream << 'x';
            CHECK(stream.good());
        }
        CHECK(limited.loadStrict(oversized, false, limit, IniValueEncoding::kManaged));
        CHECK(limited.get("test", "value") == "boundary");
        std::filesystem::remove(oversized);
    }
}

void testSaveTransaction(const std::filesystem::path &tmp) {
    const auto path = tmp / "transaction.ini";
    auto journal = path;
    journal += ".transaction";
    Config config;
    CHECK(!config.loadStrict(path, true));
    config.set("test", "value", "older");
    CHECK(!config.saveRecoverable());
    config.set("test", "value", "old");
    CHECK(!config.saveRecoverable());
    config.set("test", "value", "new");
    CHECK(config.saveRecoverableDetailed([](ConfigSavePoint point) { return point == ConfigSavePoint::kPrimary; })
              .state == ConfigSaveState::kRecoveryRequired);
    const auto other = tmp / "other.ini";
    auto otherJournal = other;
    otherJournal += ".transaction";
    std::filesystem::copy_file(journal, otherJournal);
    CHECK(Config::reconcileSaveTransaction(other));
    CHECK(std::filesystem::exists(otherJournal));
    CHECK(Config::reconcileSaveTransaction(path, kMainIniLimit, IniValueEncoding::kManaged));
    CHECK(std::filesystem::exists(journal));
    Config read;
    CHECK(read.loadStrict(path));
    CHECK(read.loadBackup(path));
    CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kAbandoned);
    CHECK(!config.loadStrict(path));
    CHECK(config.get("test", "value") == "old");
    config.set("test", "value", "new");
    CHECK(
        config.saveRecoverableDetailed([](ConfigSavePoint point) { return point == ConfigSavePoint::kBackup; }).state ==
        ConfigSaveState::kRecoveryRequired);
    CHECK(Config::reconcileSaveTransactionDetailed(path, kMainIniLimit, IniValueEncoding::kPlain,
                                                   [](const Config &generation) {
                                                       return generation.get("test", "value") == "old"
                                                                  ? Error::fail("Invalid domain generation")
                                                                  : Error::success();
                                                   })
              .state == ConfigReconcileState::kBlocked);
    CHECK(std::filesystem::exists(journal));
    CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kCompleted);
    CHECK(!read.loadStrict(path));
    CHECK(read.get("test", "value") == "new");
    CHECK(!read.loadBackup(path));
    CHECK(read.get("test", "value") == "old");
    std::ofstream(journal, std::ios::binary) << "damaged";
    CHECK(Config::reconcileSaveTransaction(path));
    CHECK(std::filesystem::exists(journal));
}

void testMalformedTransactionGenerations(const std::filesystem::path &tmp) {
    const auto path = tmp / "malformed-generation.ini";
    auto journal = path;
    journal += ".transaction";
    auto previous = path;
    previous += ".previous";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "older");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    const auto oldGeneration = file.generation();
    file.set("test", "value", "new");
    CHECK(
        file.saveRecoverableDetailed([](ConfigSavePoint point) { return point == ConfigSavePoint::kPrimary; }).state ==
        ConfigSaveState::kRecoveryRequired);
    const auto readBytes = [](const std::filesystem::path &name) {
        std::ifstream in(name, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    };
    const auto originalJournal = readBytes(journal);
    const auto originalPrimary = readBytes(path);
    const auto originalBackup = readBytes(previous);
    const auto marker = originalJournal.rfind("; reluva-generation=");
    CHECK(marker != std::string::npos);
    if (marker == std::string::npos)
        return;
    const auto offset = marker + std::string_view("; reluva-generation=").size();
    auto repeated = originalJournal;
    repeated.replace(offset, oldGeneration.size(), oldGeneration);
    auto invalid = originalJournal;
    invalid[offset] = 'z';
    auto trailing = originalJournal + "extra";
    auto truncated = originalJournal.substr(0, originalJournal.size() - 1);
    for (const auto &damaged : {repeated, invalid, trailing, truncated}) {
        std::ofstream(journal, std::ios::binary | std::ios::trunc) << damaged;
        CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kBlocked);
        CHECK(readBytes(path) == originalPrimary);
        CHECK(readBytes(previous) == originalBackup);
        CHECK(readBytes(journal) == damaged);
    }
    std::ofstream(journal, std::ios::binary | std::ios::trunc) << originalJournal;
    CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kAbandoned);
    CHECK(readBytes(path) == originalPrimary);
    CHECK(readBytes(previous) == originalBackup);
}

void testTransactionDirectoryReplacement(const std::filesystem::path &tmp) {
    const auto directory = tmp / "managed";
    const auto displaced = tmp / "displaced";
    std::filesystem::create_directory(directory);
    const auto path = directory / "profile.ini";
    Config config;
    CHECK(!config.loadStrict(path, true));
    config.set("test", "value", "old");
    CHECK(!config.saveRecoverable());
    config.set("test", "value", "new");
    CHECK(
        config.saveRecoverableDetailed([](ConfigSavePoint point) { return point == ConfigSavePoint::kBackup; }).state ==
        ConfigSaveState::kRecoveryRequired);
    std::filesystem::rename(directory, displaced);
    std::filesystem::copy(displaced, directory, std::filesystem::copy_options::recursive);
    CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kBlocked);
    CHECK(std::filesystem::exists(directory / "profile.ini.transaction"));
    std::filesystem::remove_all(directory);
    std::filesystem::rename(displaced, directory);
    CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kCompleted);
}

void testExactSnapshot(const std::filesystem::path &tmp) {
    const auto path = tmp / "exact.ini";
    Config config;
    CHECK(!config.loadStrict(path, true));
    config.set("test", "value", "original");
    CHECK(!config.saveRecoverable());
    std::ofstream(path, std::ios::app) << "; external comment\n";
    CHECK(config.checkRecoverableSnapshot());
    config.set("test", "value", "changed");
    CHECK(config.saveRecoverable());
    CHECK(!config.loadStrict(path));
    CHECK(config.get("test", "value") == "original");
#if !defined(_WIN32)
    std::filesystem::permissions(path, std::filesystem::perms::owner_read | std::filesystem::perms::owner_write |
                                           std::filesystem::perms::group_read);
    config.set("test", "value", "updated");
    CHECK(!config.saveRecoverable());
    CHECK((std::filesystem::status(path).permissions() & std::filesystem::perms::mask) ==
          (std::filesystem::perms::owner_read | std::filesystem::perms::owner_write |
           std::filesystem::perms::group_read));
#endif
}

template<ConfigSavePoint Point>
bool failSaveAt(ConfigSavePoint point) {
    return point == Point;
}

void testSaveFaults(const std::filesystem::path &tmp) {
    struct Case {
        ConfigSaveFault fault;
        ConfigSaveState state;
        bool published;
        bool pending;
    };
    const Case cases[] = {
        {failSaveAt<ConfigSavePoint::kSerialize>, ConfigSaveState::kFailed, false, false},
        {failSaveAt<ConfigSavePoint::kIntent>, ConfigSaveState::kFailed, false, false},
        {failSaveAt<ConfigSavePoint::kPrimary>, ConfigSaveState::kRecoveryRequired, false, true},
        {failSaveAt<ConfigSavePoint::kBackup>, ConfigSaveState::kRecoveryRequired, true, true},
        {failSaveAt<ConfigSavePoint::kFinalize>, ConfigSaveState::kRecoveryRequired, true, true},
        {failSaveAt<ConfigSavePoint::kCreateTemporary>, ConfigSaveState::kFailed, false, false},
        {failSaveAt<ConfigSavePoint::kWriteTemporary>, ConfigSaveState::kFailed, false, false},
        {failSaveAt<ConfigSavePoint::kSyncTemporary>, ConfigSaveState::kFailed, false, false},
        {failSaveAt<ConfigSavePoint::kReadbackTemporary>, ConfigSaveState::kFailed, false, false},
        {failSaveAt<ConfigSavePoint::kReplaceDestination>, ConfigSaveState::kFailed, false, false},
        {failSaveAt<ConfigSavePoint::kSyncDirectory>, ConfigSaveState::kUncertain, false, true},
    };
    unsigned index = 0;
    for (const auto &item : cases) {
        const auto path = tmp / ("fault-" + std::to_string(index++) + ".ini");
        Config file;
        CHECK(!file.loadStrict(path, true));
        file.set("test", "value", "older");
        CHECK(!file.saveRecoverable());
        file.set("test", "value", "old");
        CHECK(!file.saveRecoverable());
        file.set("test", "value", "new");
        const auto result = file.saveRecoverableDetailed(item.fault);
        CHECK(result.error);
        CHECK(result.state == item.state);
        Config read;
        if (item.pending) {
            CHECK(read.loadStrict(path));
            CHECK(file.saveRecoverableDetailed().state == ConfigSaveState::kRecoveryRequired);
        }
        CHECK(!Config::reconcileSaveTransaction(path));
        CHECK(!Config::reconcileSaveTransaction(path));
        CHECK(!read.loadStrict(path));
        CHECK(read.get("test", "value") == (item.published ? "new" : "old"));
        CHECK(!read.loadBackup(path));
        CHECK(read.get("test", "value") == (item.published ? "old" : "older"));
    }
}

void testGenerationFaults(const std::filesystem::path &tmp) {
    const ConfigSavePoint points[] = {ConfigSavePoint::kCreateTemporary,    ConfigSavePoint::kWriteTemporary,
                                      ConfigSavePoint::kSyncTemporary,      ConfigSavePoint::kReadbackTemporary,
                                      ConfigSavePoint::kReplaceDestination, ConfigSavePoint::kSyncDirectory};
    unsigned index = 0;
    // The first, second and third atomic writes target intent, primary
    // and backup respectively. Each callback has independent state.
    for (unsigned generation = 1; generation <= 3; ++generation) {
        for (const auto point : points) {
            const auto path = tmp / ("generation-fault-" + std::to_string(index++) + ".ini");
            Config file;
            CHECK(!file.loadStrict(path, true));
            file.set("test", "value", "older");
            CHECK(!file.saveRecoverable());
            file.set("test", "value", "old");
            CHECK(!file.saveRecoverable());
            file.set("test", "value", "new");
            const auto result =
                file.saveRecoverableDetailed([point, generation, calls = 0u](ConfigSavePoint current) mutable {
                    return current == point && ++calls == generation;
                });
            CHECK(result.error);
            const bool afterReplace = point == ConfigSavePoint::kSyncDirectory;
            const bool publicationPhase = afterReplace || point == ConfigSavePoint::kReplaceDestination;
            const bool pending = publicationPhase && (generation > 1 || afterReplace);
            const bool published = publicationPhase && (generation == 3 || (generation == 2 && afterReplace));
            CHECK(result.state == (afterReplace ? ConfigSaveState::kUncertain
                                   : pending    ? ConfigSaveState::kRecoveryRequired
                                                : ConfigSaveState::kFailed));
            const auto reconciled = Config::reconcileSaveTransactionDetailed(path);
            CHECK(!reconciled.error);
            CHECK(reconciled.state == (published ? ConfigReconcileState::kCompleted
                                       : pending ? ConfigReconcileState::kAbandoned
                                                 : ConfigReconcileState::kNoTransaction));
            CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kNoTransaction);
            Config read;
            CHECK(!read.loadStrict(path));
            CHECK(read.get("test", "value") == (published ? "new" : "old"));
            CHECK(!read.loadBackup(path));
            CHECK(read.get("test", "value") == (published ? "old" : "older"));
        }
    }
}

void testGenerationIdentity(const std::filesystem::path &tmp) {
    const auto path = tmp / "generation.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "same");
    CHECK(!file.saveRecoverable());
    const auto first = file.generation();
    CHECK(first.size() == 32);
    Config stale;
    CHECK(!stale.loadStrict(path));
    CHECK(!file.saveRecoverable());
    CHECK(file.generation() != first);
    CHECK(stale.saveRecoverable());
    Config backup;
    CHECK(!backup.loadBackup(path));
    CHECK(backup.generation() == first);
    const auto second = file.generation();
    CHECK(!backup.restoreBackup(path));
    CHECK(backup.generation() != first);
    CHECK(backup.generation() != second);
    CHECK(stale.saveRecoverable());
    Config legacy;
    CHECK(!legacy.load(path));
    CHECK(legacy.get("test", "value") == "same");
}

void testRecoveryPreservation(const std::filesystem::path &tmp) {
    const auto path = tmp / "preserve.ini";
    Config file;
    CHECK(!file.loadStrict(path, true, 256));
    file.set("test", "value", "first");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "second");
    CHECK(!file.saveRecoverable());
    const std::string damaged("bad\0bytes\n", 10);
    std::ofstream(path, std::ios::binary) << damaged;
    Config inspection;
    CHECK(!inspection.loadBackup(path, 256));
    CHECK(inspection.recoveryPrimaryExists());
    std::filesystem::path preserved;
    CHECK(!inspection.restoreBackup(path, {}, {}, true, preserved));
    CHECK(!preserved.empty());
    CHECK(preserved.parent_path() == std::filesystem::absolute(path).parent_path());
    std::ifstream copy(preserved, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(copy)), std::istreambuf_iterator<char>());
    CHECK(bytes == damaged);
    CHECK(inspection.get("test", "value") == "first");
    std::ofstream(path, std::ios::binary) << std::string(257, 'x');
    CHECK(inspection.loadBackup(path, 256));
    CHECK(std::filesystem::file_size(path) == 257);
    std::filesystem::remove(path);
    CHECK(!inspection.loadBackup(path, 256));
    CHECK(!inspection.recoveryPrimaryExists());
    CHECK(!inspection.restoreBackup(path, {}, {}, true, preserved));
    CHECK(preserved.empty());
    CHECK(inspection.get("test", "value") == "first");
}

void testExceptionalRecovery(const std::filesystem::path &tmp) {
    const auto path = tmp / "exceptional.ini";
    auto previous = path;
    previous += ".previous";
    Config file;
    CHECK(!file.prepareFreshConfiguration(path, 256));
    file.set("test", "value", "first");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "second");
    CHECK(!file.saveRecoverable());
    ConfigQuarantine inspection;
    CHECK(Config::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, inspection, 256));
    CHECK(Config::inspectQuarantine(path, ConfigRecoveryFile::kPrevious, inspection, 256));
    CHECK(file.prepareFreshConfiguration(path, 256));
    std::ofstream(path, std::ios::binary) << std::string(257, 'x');
    CHECK(!Config::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, inspection, 256));
    CHECK(inspection.oversized() && inspection.size() == 257);
    std::ofstream(path, std::ios::binary | std::ios::app) << 'y';
    std::filesystem::path preserved;
    CHECK(Config::confirmQuarantine(inspection, preserved));
    CHECK(preserved.empty());
    CHECK(std::filesystem::file_size(path) == 258);
    CHECK(!Config::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, inspection, 256));
    CHECK(!Config::confirmQuarantine(inspection, preserved));
    CHECK(!std::filesystem::exists(path));
    CHECK(std::filesystem::file_size(preserved) == 258);
    CHECK(Config::confirmQuarantine(inspection, preserved));
    CHECK(file.prepareFreshConfiguration(path, 256)); // valid backup still exists
    CHECK(!file.loadBackup(path, 256));
    CHECK(!file.restoreBackup(path));
    std::ofstream(path, std::ios::binary) << "invalid primary\n";
    std::ofstream(previous, std::ios::binary) << "invalid previous\n";
    CHECK(!Config::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, inspection, 256));
    CHECK(!inspection.oversized());
    CHECK(!Config::confirmQuarantine(inspection, preserved));
    CHECK(file.prepareFreshConfiguration(path, 256));
    CHECK(!Config::inspectQuarantine(path, ConfigRecoveryFile::kPrevious, inspection, 256));
    CHECK(!Config::confirmQuarantine(inspection, preserved));
    CHECK(!file.prepareFreshConfiguration(path, 256));
    file.set("test", "value", "fresh");
    CHECK(!file.saveRecoverable());
    CHECK(!std::filesystem::exists(previous));
    CHECK(!file.loadStrict(path, false, 256));
    CHECK(file.get("test", "value") == "fresh");
    const auto unsafe = tmp / "unsafe.ini";
    std::error_code ec;
    std::filesystem::create_hard_link(path, unsafe, ec);
    if (!ec)
        CHECK(Config::inspectQuarantine(unsafe, ConfigRecoveryFile::kPrimary, inspection, 256));
}

void testProfileDomainRecovery(const std::filesystem::path &tmp) {
    const auto root = std::filesystem::absolute(tmp);
    StoredContentProfile profile{std::string(32, 'a'), std::string(32, 'b'), "Original", {}, {}};
    std::filesystem::path path;
    CHECK(!contentProfilePath(root, profile.targetId, profile.profileId, path));
    std::filesystem::create_directories(path.parent_path());
    CHECK(!writeStoredContentProfile(root, profile));
    const auto revision = profile.revision;
    profile.name = "Changed";
    const auto result = writeStoredContentProfileDetailed(
        root, profile, [](ConfigSavePoint point) { return point == ConfigSavePoint::kBackup; });
    CHECK(result.state == ConfigSaveState::kRecoveryRequired);
    CHECK(profile.revision == revision);
    CHECK(writeStoredContentProfileDetailed(root, profile).state == ConfigSaveState::kRecoveryRequired);
    CHECK(reconcileStoredProfile(root, profile.targetId, profile.profileId).state == ConfigReconcileState::kCompleted);
    CHECK(!readStoredContentProfile(root, profile.targetId, profile.profileId, profile));
    CHECK(profile.name == "Changed");
    ConfigQuarantine inspection;
    CHECK(inspectStoredProfileQuarantine(root, profile.targetId, profile.profileId, ConfigRecoveryFile::kPrimary,
                                         inspection));
    std::ofstream(path) << "[profile]\nschema=2\n";
    CHECK(Config::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, inspection, kProfileIniLimit,
                                    IniValueEncoding::kManaged));
    CHECK(!inspectStoredProfileQuarantine(root, profile.targetId, profile.profileId, ConfigRecoveryFile::kPrimary,
                                          inspection));
    std::filesystem::path preserved;
    const auto quarantine = Config::confirmQuarantineDetailed(inspection);
    if (quarantine.error)
        std::cerr << "Profile quarantine: " << quarantine.error.message << "\n";
    CHECK(quarantine.state == ConfigSaveState::kCommitted);
    preserved = quarantine.preservedPath;
#if defined(_WIN32)
    const auto attributes = GetFileAttributesW(contentWindowsPath(preserved).c_str());
    CHECK(attributes != INVALID_FILE_ATTRIBUTES);
    CHECK(attributes != INVALID_FILE_ATTRIBUTES &&
          !(attributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT)));
#else
    CHECK(std::filesystem::exists(preserved));
#endif
    CHECK(!recoverStoredContentProfile(root, profile.targetId, profile.profileId, profile));
    CHECK(profile.name == "Original");
    auto previous = path;
    previous += ".previous";
    profile.name = "Recovered and updated";
    CHECK(!writeStoredContentProfile(root, profile));
    const auto updatedRevision = profile.revision;
    std::filesystem::resize_file(previous, kProfileIniLimit + 1);
    ConfigQuarantine previousInspection;
    CHECK(!inspectStoredProfileQuarantine(root, profile.targetId, profile.profileId, ConfigRecoveryFile::kPrevious,
                                          previousInspection));
    CHECK(previousInspection.oversized());
    CHECK(previousInspection.size() == kProfileIniLimit + 1);
    const auto previousResult = Config::confirmQuarantineDetailed(previousInspection);
    CHECK(previousResult.state == ConfigSaveState::kCommitted);
    CHECK(!std::filesystem::exists(previous));
#if defined(_WIN32)
    CHECK(std::filesystem::file_size(contentWindowsPath(previousResult.preservedPath)) == kProfileIniLimit + 1);
#else
    CHECK(std::filesystem::file_size(previousResult.preservedPath) == kProfileIniLimit + 1);
#endif
    CHECK(!readStoredContentProfile(root, profile.targetId, profile.profileId, profile));
    CHECK(profile.name == "Recovered and updated");
    CHECK(profile.revision == updatedRevision);
    std::filesystem::resize_file(path, kProfileIniLimit + 1);
    CHECK(readStoredContentProfile(root, profile.targetId, profile.profileId, profile));
    CHECK(profile.name == "Recovered and updated");
    CHECK(profile.revision == updatedRevision);
    ConfigQuarantine oversized;
    CHECK(!inspectStoredProfileQuarantine(root, profile.targetId, profile.profileId, ConfigRecoveryFile::kPrimary,
                                          oversized));
    CHECK(oversized.oversized());
    CHECK(oversized.size() == kProfileIniLimit + 1);
    const auto oversizedResult = Config::confirmQuarantineDetailed(oversized);
    CHECK(oversizedResult.state == ConfigSaveState::kCommitted);
    CHECK(!std::filesystem::exists(path));
#if defined(_WIN32)
    CHECK(std::filesystem::file_size(contentWindowsPath(oversizedResult.preservedPath)) == kProfileIniLimit + 1);
#else
    CHECK(std::filesystem::file_size(oversizedResult.preservedPath) == kProfileIniLimit + 1);
#endif
}

void testDetailedRecovery(const std::filesystem::path &tmp) {
    const auto path = tmp / "detailed-recovery.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "new");
    CHECK(!file.saveRecoverable());
    Config inspection;
    CHECK(!inspection.loadBackup(path));
    auto result = inspection.restoreBackupDetailed(
        path, {}, {}, true, [](ConfigSavePoint point) { return point == ConfigSavePoint::kReplaceDestination; });
    CHECK(result.state == ConfigSaveState::kFailed);
    CHECK(result.preservation == ConfigPreservationState::kVerified);
    CHECK(std::filesystem::exists(result.preservedPath));
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "new");
    result = inspection.restoreBackupDetailed(
        path, {}, {}, true, [](ConfigSavePoint point) { return point == ConfigSavePoint::kSyncDirectory; });
    CHECK(result.state == ConfigSaveState::kUncertain);
    CHECK(result.preservation == ConfigPreservationState::kVerified);
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "old");
    CHECK(inspection.restoreBackupDetailed(path, {}, {}, false).error);
    std::ofstream(path) << "malformed\n";
    ConfigQuarantine quarantine;
    CHECK(!Config::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, quarantine));
    result = Config::confirmQuarantineDetailed(
        quarantine, [](ConfigSavePoint point) { return point == ConfigSavePoint::kReplaceDestination; });
    CHECK(result.state == ConfigSaveState::kFailed);
    CHECK(std::filesystem::exists(path));
    result = Config::confirmQuarantineDetailed(
        quarantine, [](ConfigSavePoint point) { return point == ConfigSavePoint::kSyncDirectory; });
    CHECK(result.state == ConfigSaveState::kUncertain);
    CHECK(result.preservation == ConfigPreservationState::kUncertain);
    CHECK(std::filesystem::exists(result.preservedPath));
    CHECK(!std::filesystem::exists(path));
}

void testPartialWritesAndPreservation(const std::filesystem::path &tmp) {
    const auto path = tmp / "partial.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    const std::string large(150000, 'x');
    file.set("test", "value", large);
    CHECK(file.saveRecoverableDetailed(
                  [](ConfigSavePoint point) { return point == ConfigSavePoint::kPartialTemporaryWrite; })
              .state == ConfigSaveState::kFailed);
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "old");
    file.set("test", "value", large);
    CHECK(!file.saveRecoverable());
    Config inspection;
    CHECK(!inspection.loadBackup(path));
    const ConfigSavePoint points[] = {ConfigSavePoint::kPreserveCreate, ConfigSavePoint::kPreservePartialWrite,
                                      ConfigSavePoint::kPreserveSync, ConfigSavePoint::kPreserveReadback,
                                      ConfigSavePoint::kPreserveDirectorySync};
    for (const auto point : points) {
        const auto result = inspection.restoreBackupDetailed(
            path, {}, {}, true, [point](ConfigSavePoint current) { return current == point; });
        CHECK(result.state == ConfigSaveState::kFailed);
        CHECK(result.preservation == (point == ConfigSavePoint::kPreserveCreate
                                          ? ConfigPreservationState::kNone
                                          : ConfigPreservationState::kIncomplete));
        if (point == ConfigSavePoint::kPreservePartialWrite) {
            CHECK(std::filesystem::file_size(result.preservedPath) > 0);
            CHECK(std::filesystem::file_size(result.preservedPath) < std::filesystem::file_size(path));
        }
        CHECK(!file.loadStrict(path));
        CHECK(file.get("test", "value") == large);
    }
    // POSIX applies permissions during preparation; Windows merges
    // security information at publication of an existing destination.
    file.set("test", "value", "changed");
    [[maybe_unused]] unsigned count = 0;
    const auto permissionFailure = file.saveRecoverableDetailed([&](ConfigSavePoint point) {
#if defined(_WIN32)
        return point == ConfigSavePoint::kApplyPermissions;
#else
        return point == ConfigSavePoint::kApplyPermissions && ++count == 2;
#endif
    });
#if defined(_WIN32)
    CHECK(permissionFailure.state == ConfigSaveState::kRecoveryRequired);
    CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kAbandoned);
#else
    CHECK(permissionFailure.state == ConfigSaveState::kFailed);
    CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kNoTransaction);
#endif
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == large);
}

// Exit without unwinding while the actual save path holds its lock.
// A distinctive exit status proves the requested checkpoint was reached.
constexpr int kInterruptedExit = 73;

int interruptConfigWorker(const std::string &stage) {
    Config config;
    const auto path = std::filesystem::current_path() / "process.ini";
    if (config.loadStrict(path))
        return 2;
    if (stage == "preserve-before" || stage == "preserve-after") {
        std::vector<ConfigStageObservation> stages;
        if (Config::inspectStages(path, stages))
            return 2;
        for (const auto &item : stages) {
            if (item.state != ConfigStageState::kMatchingReceipt)
                continue;
            ConfigStageRecovery inspection;
            if (Config::inspectStageRecovery(path, item.path, inspection))
                return 2;
            const auto point =
                stage == "preserve-before" ? ConfigSavePoint::kReplaceDestination : ConfigSavePoint::kSyncDirectory;
            Config::confirmStageRecovery(inspection, [point](ConfigSavePoint current) {
                if (current == point)
                    std::_Exit(kInterruptedExit);
                return false;
            });
            return 3;
        }
        return 2;
    }
    config.set("test", "value", "new");
    const auto point = stage == "prepare"   ? ConfigSavePoint::kCreateTemporary
                       : stage == "intent"  ? ConfigSavePoint::kPrimary
                       : stage == "primary" ? ConfigSavePoint::kBackup
                                            : ConfigSavePoint::kFinalize;
    config.saveRecoverableDetailed([point, stage, count = 0u](ConfigSavePoint current) mutable {
        if (current == point && (stage != "prepare" || ++count == 2))
            std::_Exit(kInterruptedExit);
        return false;
    });
    return 3;
}

static const reluva::test::WorkerRegistration kConfigWorker("config-interrupt", interruptConfigWorker);

bool runInterruptedWorker(const std::filesystem::path &directory, const std::string &stage) {
#if defined(_WIN32)
    std::wstring executable(32768, L'\0');
    const DWORD length = GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
    if (length == 0 || length >= executable.size())
        return false;
    executable.resize(length);
    std::wstring command =
        L"\"" + executable + L"\" --test-worker config-interrupt " + std::wstring(stage.begin(), stage.end());
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, directory.c_str(),
                        &startup, &process))
        return false;
    CloseHandle(process.hThread);
    const DWORD waited = WaitForSingleObject(process.hProcess, 15000);
    DWORD exitCode = 0;
    const bool ok =
        waited == WAIT_OBJECT_0 && GetExitCodeProcess(process.hProcess, &exitCode) && exitCode == kInterruptedExit;
    if (waited != WAIT_OBJECT_0) {
        TerminateProcess(process.hProcess, 4);
        WaitForSingleObject(process.hProcess, 5000);
    }
    CloseHandle(process.hProcess);
    return ok;
#else
    const pid_t child = ::fork();
    if (child < 0)
        return false;
    if (child == 0) {
        std::error_code ec;
        std::filesystem::current_path(directory, ec);
        if (ec)
            std::_Exit(2);
        std::_Exit(interruptConfigWorker(stage));
    }
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
    while (std::chrono::steady_clock::now() < deadline) {
        int status = 0;
        const auto waited = ::waitpid(child, &status, WNOHANG);
        if (waited == child)
            return WIFEXITED(status) && WEXITSTATUS(status) == kInterruptedExit;
        if (waited < 0 && errno != EINTR)
            return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    ::kill(child, SIGKILL);
    int status = 0;
    while (::waitpid(child, &status, 0) < 0 && errno == EINTR) {}
    return false;
#endif
}

void testProcessInterruption(const std::filesystem::path &tmp) {
    for (const std::string stage : {"intent", "primary", "backup"}) {
        const auto directory = tmp / stage;
        std::filesystem::create_directory(directory);
        const auto path = directory / "process.ini";
        Config config;
        CHECK(!config.loadStrict(path, true));
        config.set("test", "value", "older");
        CHECK(!config.saveRecoverable());
        config.set("test", "value", "old");
        CHECK(!config.saveRecoverable());
        const bool interrupted = runInterruptedWorker(directory, stage);
        CHECK(interrupted);
        if (!interrupted)
            continue;
        CHECK(std::filesystem::exists(directory / "process.ini.lock"));
        CHECK(std::filesystem::exists(directory / "process.ini.transaction"));
        Config read;
        CHECK(read.loadStrict(path));
        // Reconciliation acquires the same OS lock without deleting it.
        const auto result = Config::reconcileSaveTransactionDetailed(path);
        CHECK(!result.error);
        const bool published = stage != "intent";
        CHECK(result.state == (published ? ConfigReconcileState::kCompleted : ConfigReconcileState::kAbandoned));
        CHECK(!read.loadStrict(path));
        CHECK(read.get("test", "value") == (published ? "new" : "old"));
        CHECK(!read.loadBackup(path));
        CHECK(read.get("test", "value") == (published ? "old" : "older"));
        CHECK(!read.loadStrict(path));
        read.set("test", "value", "after interruption");
        CHECK(!read.saveRecoverable());
    }
}

void testStageRecovery(const std::filesystem::path &tmp) {
    const auto path = tmp / "process.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "older");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    if (!runInterruptedWorker(tmp, "prepare")) {
        CHECK(false);
        return;
    }
    CHECK(!std::filesystem::exists(tmp / "process.ini.transaction"));
    std::vector<ConfigStageObservation> stages;
    CHECK(!Config::inspectStages(path, stages));
    std::filesystem::path stage;
    for (const auto &item : stages)
        if (item.state == ConfigStageState::kMatchingReceipt)
            stage = item.path;
    CHECK(!stage.empty());
    if (stage.empty())
        return;
    CHECK(!Config::inspectStages(tmp / "other.ini", stages));
    for (const auto &item : stages)
        CHECK(item.state != ConfigStageState::kMatchingReceipt);
    ConfigStageRecovery inspection;
    CHECK(Config::inspectStageRecovery(tmp / "other.ini", stage, inspection));
    CHECK(!Config::inspectStageRecovery(path, stage, inspection));
    auto receipt = stage;
    receipt += ".receipt";
    const auto pending = tmp / "process.ini.transaction";
    std::ofstream(pending) << "unexpected";
    CHECK(Config::confirmStageRecovery(inspection).state == ConfigSaveState::kFailed);
    CHECK(std::filesystem::exists(stage));
    std::filesystem::remove(pending);
    // Substituting a receipt with identical bytes still invalidates confirmation.
    std::ifstream receiptInput(receipt, std::ios::binary);
    const std::string receiptBytes((std::istreambuf_iterator<char>(receiptInput)), std::istreambuf_iterator<char>());
    receiptInput.close();
    const auto displacedReceipt = tmp / "displaced-receipt";
    std::filesystem::rename(receipt, displacedReceipt);
    std::ofstream(receipt, std::ios::binary) << receiptBytes;
    CHECK(Config::confirmStageRecovery(inspection).state == ConfigSaveState::kFailed);
    CHECK(std::filesystem::exists(stage));
    CHECK(!Config::inspectStageRecovery(path, stage, inspection));
#if !defined(_WIN32)
    // A late substitution of the reserved directory must not redirect the move.
    std::filesystem::path reserved;
    const auto displaced = tmp / "displaced-recovery";
    const auto redirected = Config::confirmStageRecovery(inspection, [&](ConfigSavePoint point) {
        if (point != ConfigSavePoint::kReplaceDestination)
            return false;
        for (const auto &entry : std::filesystem::directory_iterator(tmp)) {
            if (entry.is_directory() && entry.path().filename().string().starts_with("process.ini.quarantine-")) {
                reserved = entry.path();
                break;
            }
        }
        if (!reserved.empty()) {
            std::filesystem::rename(reserved, displaced);
            std::filesystem::create_directory(reserved);
        }
        return false;
    });
    CHECK(!reserved.empty());
    CHECK(redirected.state == ConfigSaveState::kFailed);
    CHECK(std::filesystem::exists(stage));
#endif
    const auto result = Config::confirmStageRecovery(inspection);
    CHECK(result.state == ConfigSaveState::kCommitted);
    CHECK(result.preservation == ConfigPreservationState::kVerified);
    CHECK(std::filesystem::exists(result.preservedPath));
    CHECK(!std::filesystem::exists(stage));
    CHECK(std::filesystem::exists(receipt));
    CHECK(Config::confirmStageRecovery(inspection).state == ConfigSaveState::kFailed);
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "old");
    CHECK(!file.loadBackup(path));
    CHECK(file.get("test", "value") == "older");
}

void testStageRecoveryFailures(const std::filesystem::path &tmp) {
    for (const std::string mode : {"pre-change", "post-sync", "post-change"}) {
        const auto directory = tmp / mode;
        std::filesystem::create_directory(directory);
        const auto path = directory / "process.ini";
        Config file;
        CHECK(!file.loadStrict(path, true));
        file.set("test", "value", "older");
        CHECK(!file.saveRecoverable());
        file.set("test", "value", "old");
        CHECK(!file.saveRecoverable());
        if (!runInterruptedWorker(directory, "prepare")) {
            CHECK(false);
            continue;
        }
        std::vector<ConfigStageObservation> stages;
        CHECK(!Config::inspectStages(path, stages));
        std::filesystem::path stage;
        for (const auto &item : stages)
            if (item.state == ConfigStageState::kMatchingReceipt)
                stage = item.path;
        CHECK(!stage.empty());
        if (stage.empty())
            continue;
        auto receipt = stage;
        receipt += ".receipt";
        ConfigStageRecovery inspection;
        CHECK(!Config::inspectStageRecovery(path, stage, inspection));
        std::ifstream input(stage, std::ios::binary);
        CHECK(input.is_open());
        const std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        input.close();
        std::filesystem::path modified;
        const auto result = Config::confirmStageRecovery(inspection, [&](ConfigSavePoint point) {
            if (mode == "pre-change" && point == ConfigSavePoint::kReplaceDestination) {
                modified = stage;
                std::ofstream(stage, std::ios::binary | std::ios::app) << "changed";
            }
            if (point != ConfigSavePoint::kSyncDirectory)
                return false;
            if (mode == "post-change") {
                for (const auto &entry : std::filesystem::directory_iterator(directory)) {
                    const auto candidate = entry.path() / stage.filename();
                    if (entry.is_directory() && std::filesystem::exists(candidate)) {
                        modified = candidate;
                        std::ofstream(candidate, std::ios::binary | std::ios::app) << "changed";
                        break;
                    }
                }
            }
            return mode == "post-sync";
        });
        if (result.error)
            std::fprintf(stderr, "Stage recovery (%s): %s\n", mode.c_str(), result.error.message.c_str());
        const bool beforeMove = mode == "pre-change";
        CHECK(result.error);
        CHECK(result.state == (beforeMove ? ConfigSaveState::kFailed : ConfigSaveState::kUncertain));
        if (!beforeMove)
            CHECK(result.preservation == ConfigPreservationState::kUncertain);
        const auto retained = beforeMove ? stage : result.preservedPath;
        CHECK(!retained.empty());
        CHECK(std::filesystem::exists(stage) == beforeMove);
        CHECK(std::filesystem::exists(receipt));
        if (mode != "post-sync")
            CHECK(modified == retained);
        std::ifstream preserved(retained, std::ios::binary);
        CHECK(preserved.is_open());
        const std::string actual((std::istreambuf_iterator<char>(preserved)), std::istreambuf_iterator<char>());
        CHECK(actual == (mode == "post-sync" ? bytes : bytes + "changed"));
        CHECK(Config::confirmStageRecovery(inspection).state == ConfigSaveState::kFailed);
        CHECK(!file.loadStrict(path));
        CHECK(file.get("test", "value") == "old");
        CHECK(!file.loadBackup(path));
        CHECK(file.get("test", "value") == "older");
    }
}

void testStageRecoveryInterruption(const std::filesystem::path &tmp) {
    for (const std::string mode : {"preserve-before", "preserve-after"}) {
        const auto directory = tmp / mode;
        std::filesystem::create_directory(directory);
        const auto path = directory / "process.ini";
        Config file;
        CHECK(!file.loadStrict(path, true));
        file.set("test", "value", "older");
        CHECK(!file.saveRecoverable());
        file.set("test", "value", "old");
        CHECK(!file.saveRecoverable());
        if (!runInterruptedWorker(directory, "prepare")) {
            CHECK(false);
            continue;
        }
        std::vector<ConfigStageObservation> stages;
        CHECK(!Config::inspectStages(path, stages));
        std::filesystem::path stage;
        unsigned matching = 0;
        for (const auto &item : stages)
            if (item.state == ConfigStageState::kMatchingReceipt) {
                stage = item.path;
                ++matching;
            }
        CHECK(matching == 1);
        if (matching != 1)
            continue;
        auto receipt = stage;
        receipt += ".receipt";
        std::ifstream input(stage, std::ios::binary);
        CHECK(input.is_open());
        const std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
        input.close();
        const auto unrelated = directory / "unrelated.txt";
        std::ofstream(unrelated) << "retain";
        ConfigStageRecovery inspection;
        CHECK(!Config::inspectStageRecovery(path, stage, inspection));
        if (!runInterruptedWorker(directory, mode)) {
            CHECK(false);
            continue;
        }
        const bool before = mode == "preserve-before";
        CHECK(std::filesystem::exists(stage) == before);
        CHECK(std::filesystem::exists(receipt));
        CHECK(!std::filesystem::exists(directory / "process.ini.transaction"));
        std::filesystem::path preserved;
        if (before) {
            // The abandoned reservation must not prevent a new confirmation.
            const auto result = Config::confirmStageRecovery(inspection);
            if (result.error)
                std::fprintf(stderr, "Stage recovery retry: %s\n", result.error.message.c_str());
            CHECK(result.state == ConfigSaveState::kCommitted);
            CHECK(result.preservation == ConfigPreservationState::kVerified);
            preserved = result.preservedPath;
        } else {
            // The previous observation cannot authorize another relocation.
            CHECK(Config::confirmStageRecovery(inspection).state == ConfigSaveState::kFailed);
            unsigned found = 0;
            for (const auto &entry : std::filesystem::directory_iterator(directory)) {
                if (!entry.is_directory())
                    continue;
                const auto candidate = entry.path() / stage.filename();
                if (std::filesystem::exists(candidate)) {
                    preserved = candidate;
                    ++found;
                }
            }
            CHECK(found == 1);
        }
        CHECK(!preserved.empty());
        std::ifstream recovered(preserved, std::ios::binary);
        CHECK(recovered.is_open());
        const std::string actual((std::istreambuf_iterator<char>(recovered)), std::istreambuf_iterator<char>());
        CHECK(actual == bytes);
        CHECK(!std::filesystem::exists(stage));
        CHECK(std::filesystem::exists(receipt));
        CHECK(!Config::inspectStages(path, stages));
        for (const auto &item : stages)
            CHECK(item.state != ConfigStageState::kMatchingReceipt);
        CHECK(!file.loadStrict(path));
        CHECK(file.get("test", "value") == "old");
        CHECK(!file.loadBackup(path));
        CHECK(file.get("test", "value") == "older");
        // A new writer can acquire the released OS lock.
        CHECK(!file.loadStrict(path));
        file.set("test", "value", "after interruption");
        CHECK(!file.saveRecoverable());
        std::ifstream unrelatedInput(unrelated);
        const std::string unrelatedBytes((std::istreambuf_iterator<char>(unrelatedInput)),
                                         std::istreambuf_iterator<char>());
        CHECK(unrelatedBytes == "retain");
        CHECK(std::filesystem::exists(preserved));
        CHECK(std::filesystem::exists(receipt));
    }
}

void testReceiptPermissionMutation(const std::filesystem::path &tmp) {
#if !defined(_WIN32)
    const auto path = tmp / "receipt-permissions.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "new");
    std::filesystem::path changed;
    const auto result = file.saveRecoverableDetailed([&](ConfigSavePoint point) {
        if (point == ConfigSavePoint::kReplaceDestination && changed.empty()) {
            for (const auto &entry : std::filesystem::directory_iterator(tmp)) {
                if (entry.path().filename().string().ends_with(".receipt") &&
                    ::chmod(entry.path().c_str(), 0644) == 0) {
                    changed = entry.path();
                    break;
                }
            }
        }
        return false;
    });
    CHECK(!changed.empty());
    CHECK(std::filesystem::exists(changed));
    struct stat info {};
    CHECK(::lstat(changed.c_str(), &info) == 0);
    CHECK((info.st_mode & 0777) == 0644);
    // A changed receipt is evidence, not an owned cleanup target.
    (void)result;
#else
    (void)tmp;
#endif
}

void testReceiptOnlyEvidence(const std::filesystem::path &tmp) {
    const auto path = tmp / "process.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "older");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    if (!runInterruptedWorker(tmp, "prepare")) {
        CHECK(false);
        return;
    }
    std::vector<ConfigStageObservation> stages;
    CHECK(!Config::inspectStages(path, stages));
    std::filesystem::path stage;
    for (const auto &item : stages)
        if (item.state == ConfigStageState::kMatchingReceipt)
            stage = item.path;
    CHECK(!stage.empty());
    if (stage.empty())
        return;
    auto receipt = stage;
    receipt += ".receipt";
    std::ifstream receiptInput(receipt, std::ios::binary);
    CHECK(receiptInput.is_open());
    const std::string receiptBytes((std::istreambuf_iterator<char>(receiptInput)), std::istreambuf_iterator<char>());
    receiptInput.close();
    ConfigStageRecovery inspection;
    CHECK(!Config::inspectStageRecovery(path, stage, inspection));
    const auto result = Config::confirmStageRecovery(inspection);
    CHECK(result.state == ConfigSaveState::kCommitted);
    CHECK(result.preservation == ConfigPreservationState::kVerified);
    const auto unrelatedReceipt = tmp / ".reluva-config-unrelated.receipt";
    std::ofstream(unrelatedReceipt, std::ios::binary) << "unrelated";
    for (unsigned pass = 0; pass < 2; ++pass) {
        CHECK(!Config::inspectStages(path, stages));
        unsigned retained = 0;
        unsigned unrelated = 0;
        for (const auto &item : stages) {
            if (item.path == receipt) {
                CHECK(item.state == ConfigStageState::kReceiptOnly);
                ++retained;
            }
            if (item.path == unrelatedReceipt) {
                CHECK(item.state == ConfigStageState::kReceiptOnly);
                ++unrelated;
            }
        }
        CHECK(retained == 1);
        CHECK(unrelated == 1);
        CHECK(Config::inspectStageRecovery(path, receipt, inspection));
        CHECK(Config::inspectStageRecovery(path, stage, inspection));
        CHECK(Config::inspectStageRecovery(path, result.preservedPath, inspection));
        CHECK(Config::confirmStageRecovery(inspection).state == ConfigSaveState::kFailed);
        CHECK(!std::filesystem::exists(stage));
        CHECK(std::filesystem::exists(result.preservedPath));
        std::ifstream retainedInput(receipt, std::ios::binary);
        CHECK(retainedInput.is_open());
        const std::string actual((std::istreambuf_iterator<char>(retainedInput)), std::istreambuf_iterator<char>());
        CHECK(actual == receiptBytes);
        std::ifstream unrelatedInput(unrelatedReceipt, std::ios::binary);
        CHECK(unrelatedInput.is_open());
        const std::string unrelatedBytes((std::istreambuf_iterator<char>(unrelatedInput)),
                                         std::istreambuf_iterator<char>());
        CHECK(unrelatedBytes == "unrelated");
    }
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "old");
    CHECK(!file.loadBackup(path));
    CHECK(file.get("test", "value") == "older");
}

void testRecoveryDirectoryInventory(const std::filesystem::path &tmp) {
    const auto path = tmp / "process.ini";
    const auto empty = tmp / ("process.ini.quarantine-" + std::string(32, 'a'));
    const auto populated = tmp / ("process.ini.quarantine-" + std::string(32, 'b'));
    const auto unsafe = tmp / ("process.ini.quarantine-" + std::string(32, 'c'));
    const auto other = tmp / ("other.ini.quarantine-" + std::string(32, 'd'));
    std::filesystem::create_directory(empty);
    std::filesystem::create_directory(populated);
    std::filesystem::create_directory(other);
    std::filesystem::create_directory(populated / "nested");
    std::ofstream(populated / "nested" / "not-enumerated") << "retain";
    std::ofstream(populated / "evidence") << "retain";
    std::ofstream(unsafe) << "not a directory";
    std::filesystem::create_directory(tmp / "process.ini.quarantine-invalid");
#if !defined(_WIN32)
    const auto linked = tmp / ("process.ini.quarantine-" + std::string(32, 'e'));
    std::filesystem::create_directory_symlink(populated, linked);
    constexpr size_t kExpected = 4;
#else
    constexpr size_t kExpected = 3;
#endif
    std::vector<ConfigRecoveryDirectoryObservation> observations;
    for (unsigned pass = 0; pass < 2; ++pass) {
        CHECK(!Config::inspectRecoveryDirectories(path, observations));
        CHECK(observations.size() == kExpected);
        if (observations.size() != kExpected)
            continue;
        CHECK(observations[0].path == empty);
        CHECK(observations[0].safeDirectory && observations[0].entries.empty());
        CHECK(observations[1].path == populated);
        CHECK(observations[1].safeDirectory);
        CHECK(observations[1].entries.size() == 2);
        CHECK(observations[2].path == unsafe);
        CHECK(!observations[2].safeDirectory && observations[2].entries.empty());
#if !defined(_WIN32)
        CHECK(observations[3].path == linked);
        CHECK(!observations[3].safeDirectory && observations[3].entries.empty());
#endif
    }
    CHECK(std::filesystem::exists(populated / "nested" / "not-enumerated"));
    CHECK(std::filesystem::exists(populated / "evidence"));
    CHECK(std::filesystem::exists(unsafe));
    CHECK(std::filesystem::exists(other));
    // Failure must not return a misleading partial inventory.
    const auto crowded = tmp / ("process.ini.quarantine-" + std::string(32, 'f'));
    std::filesystem::create_directory(crowded);
    for (unsigned i = 0; i < 4097; ++i)
        std::ofstream(crowded / std::to_string(i)).close();
    CHECK(Config::inspectRecoveryDirectories(path, observations));
    CHECK(observations.size() == kExpected);
}

void testLockEntryReplacement(const std::filesystem::path &tmp) {
#if !defined(_WIN32)
    for (unsigned boundary = 1; boundary <= 3; ++boundary) {
        const auto directory = tmp / std::to_string(boundary);
        std::filesystem::create_directory(directory);
        const auto path = directory / "process.ini";
        const auto lock = directory / "process.ini.lock";
        const auto displaced = directory / "displaced-lock";
        Config file;
        CHECK(!file.loadStrict(path, true));
        file.set("test", "value", "older");
        CHECK(!file.saveRecoverable());
        file.set("test", "value", "old");
        CHECK(!file.saveRecoverable());
        file.set("test", "value", "new");
        unsigned count = 0;
        const auto result = file.saveRecoverableDetailed([&](ConfigSavePoint point) {
            if (point == ConfigSavePoint::kReplaceDestination && ++count == boundary) {
                std::filesystem::rename(lock, displaced);
                std::ofstream(lock) << "replacement";
            }
            return false;
        });
        CHECK(result.state == (boundary == 1 ? ConfigSaveState::kFailed : ConfigSaveState::kRecoveryRequired));
        CHECK(std::filesystem::exists(displaced));
        CHECK(std::filesystem::file_size(lock) == 11);
        if (boundary != 1) {
            const auto reconciled = Config::reconcileSaveTransactionDetailed(path);
            CHECK(reconciled.state ==
                  (boundary == 2 ? ConfigReconcileState::kAbandoned : ConfigReconcileState::kCompleted));
        }
        CHECK(!file.loadStrict(path));
        CHECK(file.get("test", "value") == (boundary == 3 ? "new" : "old"));
        CHECK(!file.loadBackup(path));
        CHECK(file.get("test", "value") == (boundary == 3 ? "old" : "older"));
    }
#else
    // Windows denies ordinary replacement of an open lock without delete sharing.
    (void)tmp;
#endif
}

void testQuarantineDestinationVerification(const std::filesystem::path &tmp) {
    const auto path = tmp / "process.ini";
    std::ofstream(path, std::ios::binary) << "invalid";
    ConfigQuarantine inspection;
    CHECK(!Config::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, inspection));
    std::filesystem::path changed;
    const auto result = Config::confirmQuarantineDetailed(inspection, [&](ConfigSavePoint point) {
        if (point == ConfigSavePoint::kSyncDirectory) {
            for (const auto &entry : std::filesystem::directory_iterator(tmp)) {
                const auto candidate = entry.path() / path.filename();
                if (entry.is_directory() && std::filesystem::exists(candidate)) {
                    changed = candidate;
                    std::ofstream(candidate, std::ios::binary | std::ios::trunc) << "altered";
                    break;
                }
            }
        }
        return false;
    });
    CHECK(result.state == ConfigSaveState::kUncertain);
    CHECK(result.preservation == ConfigPreservationState::kUncertain);
    CHECK(!changed.empty() && changed == result.preservedPath);
    CHECK(!std::filesystem::exists(path));
    std::ifstream input(changed, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    CHECK(bytes == "altered");
    CHECK(Config::confirmQuarantineDetailed(inspection).state == ConfigSaveState::kFailed);
}

void testRecoverySecurityBoundaries(const std::filesystem::path &tmp) {
#if !defined(_WIN32)
    for (const bool afterMove : {false, true}) {
        const auto directory = tmp / (afterMove ? "after" : "before");
        std::filesystem::create_directory(directory);
        const auto path = directory / "process.ini";
        std::ofstream(path) << "invalid";
        ConfigQuarantine inspection;
        CHECK(!Config::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, inspection));
        bool changed = false;
        const auto result = Config::confirmQuarantineDetailed(inspection, [&](ConfigSavePoint point) {
            if (point == (afterMove ? ConfigSavePoint::kSyncDirectory : ConfigSavePoint::kReplaceDestination)) {
                for (const auto &entry : std::filesystem::directory_iterator(directory)) {
                    if (entry.is_directory()) {
                        changed = ::chmod(entry.path().c_str(), 0755) == 0;
                        break;
                    }
                }
            }
            return false;
        });
        CHECK(changed);
        CHECK(result.state == (afterMove ? ConfigSaveState::kUncertain : ConfigSaveState::kFailed));
        CHECK(std::filesystem::exists(path) != afterMove);
        if (afterMove)
            CHECK(std::filesystem::exists(result.preservedPath));
    }
#endif
    const auto path = tmp / "restore.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "new");
    CHECK(!file.saveRecoverable());
    CHECK(!file.loadBackup(path));
    bool changed = false;
    const auto result = file.restoreBackupDetailed(path, {}, {}, true, [&](ConfigSavePoint point) {
        if (point == ConfigSavePoint::kPreserveDirectorySync) {
            for (const auto &entry : std::filesystem::directory_iterator(tmp)) {
                if (entry.path().filename().string().starts_with("restore.ini.recovery-")) {
                    std::ofstream(entry.path(), std::ios::app) << "changed";
                    changed = true;
                    break;
                }
            }
        }
        return false;
    });
    CHECK(changed);
    CHECK(result.state == ConfigSaveState::kFailed);
    CHECK(result.preservation == ConfigPreservationState::kIncomplete);
    CHECK(std::filesystem::exists(result.preservedPath));
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "new");
}

void testPublishedSecurityBoundary(const std::filesystem::path &tmp) {
#if !defined(_WIN32)
    const auto path = tmp / "published.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "new");
    bool changed = false;
    const auto result = file.saveRecoverableDetailed([&](ConfigSavePoint point) {
        if (point == ConfigSavePoint::kSyncDirectory && !changed) {
            // Mutate only the newly published primary, not the intent.
            std::ifstream input(path);
            const std::string bytes((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
            if (bytes.find("value=new") != std::string::npos)
                changed = ::chmod(path.c_str(), 0644) == 0;
        }
        return false;
    });
    CHECK(changed);
    CHECK(result.state == ConfigSaveState::kUncertain);
    struct stat info {};
    CHECK(::stat(path.c_str(), &info) == 0);
    CHECK((info.st_mode & 0777) == 0644);
    CHECK(std::filesystem::exists(tmp / "published.ini.transaction"));
#else
    (void)tmp;
#endif
}

void testCrossGenerationPublication(const std::filesystem::path &tmp) {
    for (unsigned boundary = 1; boundary <= 3; ++boundary) {
        const auto directory = tmp / std::to_string(boundary);
        std::filesystem::create_directory(directory);
        const auto path = directory / "process.ini";
        const auto backup = directory / "process.ini.previous";
        const auto journal = directory / "process.ini.transaction";
        Config file;
        CHECK(!file.loadStrict(path, true));
        file.set("test", "value", "older");
        CHECK(!file.saveRecoverable());
        file.set("test", "value", "old");
        CHECK(!file.saveRecoverable());
        file.set("test", "value", "new");
        const auto changed = boundary == 1 ? backup : journal;
        const std::string external = "[test]\nvalue=external\n";
        unsigned count = 0;
        const auto result = file.saveRecoverableDetailed([&](ConfigSavePoint point) {
            if (point == ConfigSavePoint::kReplaceDestination && ++count == boundary)
                std::ofstream(changed, std::ios::binary | std::ios::trunc) << external;
            return false;
        });
        CHECK(result.state == (boundary == 1 ? ConfigSaveState::kFailed : ConfigSaveState::kRecoveryRequired));
        CHECK(std::filesystem::exists(journal) == (boundary != 1));
        std::ifstream changedInput(changed, std::ios::binary);
        const std::string changedBytes((std::istreambuf_iterator<char>(changedInput)),
                                       std::istreambuf_iterator<char>());
        CHECK(changedBytes == external);
        // Inspect raw committed files because an unresolved intent blocks ordinary loads.
        std::ifstream primaryInput(path, std::ios::binary);
        const std::string primaryBytes((std::istreambuf_iterator<char>(primaryInput)),
                                       std::istreambuf_iterator<char>());
        CHECK(primaryBytes.find(boundary == 3 ? "value=new\n" : "value=old\n") != std::string::npos);
        if (boundary != 1) {
            std::ifstream backupInput(backup, std::ios::binary);
            const std::string backupBytes((std::istreambuf_iterator<char>(backupInput)),
                                          std::istreambuf_iterator<char>());
            CHECK(backupBytes.find("value=older\n") != std::string::npos);
            CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kBlocked);
        }
    }
    const auto path = tmp / "restore.ini";
    auto backup = path;
    backup += ".previous";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "new");
    CHECK(!file.saveRecoverable());
    CHECK(!file.loadBackup(path));
    const auto result = file.restoreBackupDetailed(path, {}, {}, true, [&](ConfigSavePoint point) {
        if (point == ConfigSavePoint::kReplaceDestination)
            std::ofstream(backup, std::ios::binary | std::ios::trunc) << "[test]\nvalue=external\n";
        return false;
    });
    CHECK(result.state == ConfigSaveState::kFailed);
    CHECK(result.preservation == ConfigPreservationState::kVerified);
    CHECK(std::filesystem::exists(result.preservedPath));
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "new");
    CHECK(!file.loadBackup(path));
    CHECK(file.get("test", "value") == "external");
}

void testExtendedMetadataRefusal(const std::filesystem::path &tmp) {
#if defined(__linux__) || defined(__APPLE__)
    const auto path = tmp / "metadata.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    constexpr char kAttribute[] = "user.reluva-test";
    const auto setAttribute = [&]() {
#if defined(__APPLE__)
        return ::setxattr(path.c_str(), kAttribute, "retain", 6, 0, 0);
#else
        return ::setxattr(path.c_str(), kAttribute, "retain", 6, 0);
#endif
    };
    const auto getAttribute = [&](char *value, size_t size) {
#if defined(__APPLE__)
        return ::getxattr(path.c_str(), kAttribute, value, size, 0, 0);
#else
        return ::getxattr(path.c_str(), kAttribute, value, size);
#endif
    };
    const auto removeAttribute = [&]() {
#if defined(__APPLE__)
        return ::removexattr(path.c_str(), kAttribute, 0);
#else
        return ::removexattr(path.c_str(), kAttribute);
#endif
    };
    if (setAttribute() != 0) {
        if (errno == ENOTSUP || errno == EOPNOTSUPP) {
            std::fprintf(stderr, "SKIP extended metadata: filesystem lacks xattrs\n");
            return;
        }
        CHECK(false);
        return;
    }
    file.set("test", "value", "new");
    CHECK(file.saveRecoverableDetailed().state == ConfigSaveState::kFailed);
    char value[6]{};
    CHECK(getAttribute(value, sizeof(value)) == 6);
    CHECK(std::string(value, sizeof(value)) == "retain");
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "old");
    CHECK(removeAttribute() == 0);
    file.set("test", "value", "new");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "proposed");
    unsigned replacements = 0;
    const auto result = file.saveRecoverableDetailed([&](ConfigSavePoint point) {
        if (point == ConfigSavePoint::kReplaceDestination && ++replacements == 2)
            CHECK(setAttribute() == 0);
        return false;
    });
    CHECK(result.state == ConfigSaveState::kRecoveryRequired);
    CHECK(getAttribute(value, sizeof(value)) == 6);
    CHECK(std::string(value, sizeof(value)) == "retain");
    CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kAbandoned);
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "new");
#else
    (void)tmp;
#endif
}

// The launcher writes reluva.ini with Config::save before any managed save
// takes it over, so the first managed save replaces an ordinary file.
void testManagedSaveOfPlainFile(const std::filesystem::path &tmp) {
    const auto path = tmp / "plain.ini";
    std::ofstream(path) << "[test]\nvalue=old\n";
#if defined(_WIN32)
    const auto sddl = [](const std::filesystem::path &file) {
        PSECURITY_DESCRIPTOR descriptor = nullptr;
        constexpr SECURITY_INFORMATION information =
            OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION;
        std::wstring out;
        if (GetNamedSecurityInfoW(file.c_str(), SE_FILE_OBJECT, information, nullptr, nullptr, nullptr, nullptr,
                                  &descriptor) == ERROR_SUCCESS) {
            LPWSTR text = nullptr;
            if (ConvertSecurityDescriptorToStringSecurityDescriptorW(descriptor, SDDL_REVISION_1, information, &text,
                                                                     nullptr))
                out = text;
            if (text)
                LocalFree(text);
            LocalFree(descriptor);
        }
        return out;
    };
    const std::wstring before = sddl(path);
#endif
    Config file;
    CHECK(!file.loadStrict(path, true));
    CHECK(file.get("test", "value") == "old");
    file.set("test", "value", "new");
    const auto result = file.saveRecoverableDetailed();
    CHECK(!result.error);
    if (result.error) {
        std::cerr << "  error: " << result.error.message << "\n";
#if defined(_WIN32)
        std::wcerr << L"  plain file security: " << before << L"\n"
                   << L"  after replacement:   " << sddl(path) << L"\n";
#endif
    }
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "new");
}

void testWindowsManagedAccessSecurity(const std::filesystem::path &tmp) {
#if defined(_WIN32)
    const auto snapshot = [](const std::filesystem::path &path, std::wstring &out, bool &protectedDacl) {
        const HANDLE handle =
            CreateFileW(path.c_str(), READ_CONTROL, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                        OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (handle == INVALID_HANDLE_VALUE)
            return false;
        PSECURITY_DESCRIPTOR descriptor = nullptr;
        constexpr SECURITY_INFORMATION information =
            OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION;
        const DWORD status =
            GetSecurityInfo(handle, SE_FILE_OBJECT, information, nullptr, nullptr, nullptr, nullptr, &descriptor);
        CloseHandle(handle);
        if (status != ERROR_SUCCESS)
            return false;
        SECURITY_DESCRIPTOR_CONTROL control = 0;
        DWORD revision = 0;
        LPWSTR text = nullptr;
        const bool ok = GetSecurityDescriptorControl(descriptor, &control, &revision) &&
                        ConvertSecurityDescriptorToStringSecurityDescriptorW(descriptor, SDDL_REVISION_1, information,
                                                                             &text, nullptr);
        if (ok) {
            out = text;
            protectedDacl = (control & SE_DACL_PROTECTED) != 0;
            // ReplaceFileW can change automatic inheritance bookkeeping
            // without changing owner, group, protection or ordered ACEs.
            const auto dacl = out.find(L"D:");
            if (dacl != std::wstring::npos) {
                for (const auto *flag : {L"AI", L"AR"}) {
                    const auto position = out.find(flag, dacl + 2);
                    const auto firstAce = out.find(L'(', dacl + 2);
                    if (position != std::wstring::npos && position < firstAce)
                        out.erase(position, 2);
                }
            }
        }
        if (text)
            LocalFree(text);
        LocalFree(descriptor);
        return ok;
    };
    // Change the DACL without denying the current owner access.
    const auto customize = [](const std::filesystem::path &path) {
        // Preserve the existing explicit current-user ACEs instead of
        // relying on OWNER RIGHTS to grant all necessary permissions.
        PSECURITY_DESCRIPTOR existing = nullptr;
        PACL oldAcl = nullptr;
        DWORD status = GetNamedSecurityInfoW(path.c_str(), SE_FILE_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr,
                                             &oldAcl, nullptr, &existing);
        PACL merged = nullptr;
        BYTE sidBuffer[SECURITY_MAX_SID_SIZE]{};
        DWORD sidSize = sizeof(sidBuffer);
        if (status == ERROR_SUCCESS && oldAcl &&
            CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, sidBuffer, &sidSize)) {
            EXPLICIT_ACCESS_W entry{};
            entry.grfAccessPermissions = FILE_GENERIC_READ;
            entry.grfAccessMode = GRANT_ACCESS;
            entry.grfInheritance = NO_INHERITANCE;
            BuildTrusteeWithSidW(&entry.Trustee, sidBuffer);
            status = SetEntriesInAclW(1, &entry, oldAcl, &merged);
            if (status == ERROR_SUCCESS)
                status = SetNamedSecurityInfoW(const_cast<wchar_t *>(path.c_str()), SE_FILE_OBJECT,
                                               DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, nullptr,
                                               nullptr, merged, nullptr);
        } else {
            status = ERROR_INVALID_DATA;
        }
        if (merged)
            LocalFree(merged);
        if (existing)
            LocalFree(existing);
        return status == ERROR_SUCCESS;
    };
    const auto path = tmp / "security.ini";
    const auto backup = tmp / "security.ini.previous";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    std::wstring original;
    bool protectedDacl = false;
    CHECK(snapshot(path, original, protectedDacl));
    CHECK(protectedDacl);
    file.set("test", "value", "new");
    CHECK(!file.saveRecoverable());
    std::wstring current;
    CHECK(snapshot(path, current, protectedDacl));
    CHECK(protectedDacl);
    if (current != original) {
        std::wcerr << L"Original managed security: " << original << L"\n"
                   << L"Replacement managed security: " << current << L"\n";
    }
    CHECK(current == original);
    CHECK(snapshot(backup, current, protectedDacl));
    CHECK(protectedDacl);
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "new");
    CHECK(!file.loadBackup(path));
    CHECK(file.get("test", "value") == "old");
    CHECK(customize(path));
    std::wstring custom;
    CHECK(snapshot(path, custom, protectedDacl));
    CHECK(protectedDacl);
    CHECK(custom != original);
    CHECK(!file.loadStrict(path));
    file.set("test", "value", "custom");
    CHECK(!file.saveRecoverable());
    CHECK(snapshot(path, current, protectedDacl));
    CHECK(current == custom);

    // A late permission mutation must not be silently overwritten.
    const auto late = tmp / "late-security.ini";
    CHECK(!file.loadStrict(late, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    CHECK(snapshot(late, original, protectedDacl));
    file.set("test", "value", "new");
    unsigned publications = 0;
    bool changed = false;
    const auto result = file.saveRecoverableDetailed([&](ConfigSavePoint point) {
        if (point == ConfigSavePoint::kReplaceDestination && ++publications == 2)
            changed = customize(late);
        return false;
    });
    CHECK(changed);
    CHECK(result.state == ConfigSaveState::kRecoveryRequired);
    CHECK(snapshot(late, current, protectedDacl));
    CHECK(current != original);
    CHECK(Config::reconcileSaveTransactionDetailed(late).state == ConfigReconcileState::kAbandoned);
    CHECK(!file.loadStrict(late));
    CHECK(file.get("test", "value") == "old");
#else
    (void)tmp;
#endif
}

void testPersistenceAudit(const std::filesystem::path &tmp) {
    const auto path = tmp / "audit.ini";
    Config file;
    CHECK(!file.loadStrict(path, true, 96, IniValueEncoding::kManaged));
    file.set("test", "value", "small");
    CHECK(file.saveRecoverable());
    CHECK(!std::filesystem::exists(path));
    CHECK(!file.loadStrict(path, true, 128, IniValueEncoding::kManaged));
    file.set("test", "value", "small");
    CHECK(!file.saveRecoverable());
    const auto legacy = tmp / "legacy.ini";
    CHECK(!file.load(legacy));
    file.set("test", "value", std::string(256, 'x'));
    CHECK(!file.saveStrictAtomic());
    Config read;
    CHECK(!read.loadStrict(legacy));
    CHECK(read.get("test", "value").size() == 256);
    // A zero-byte damaged primary is still an existing file and must
    // be preserved as such, not treated as an absent generation.
    const auto recovery = tmp / "empty-primary.ini";
    CHECK(!file.loadStrict(recovery, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "new");
    CHECK(!file.saveRecoverable());
    std::ofstream(recovery, std::ios::trunc).close();
    CHECK(!read.loadBackup(recovery));
    const auto result = read.restoreBackupDetailed(recovery, {}, {}, true);
    CHECK(result.state == ConfigSaveState::kCommitted);
    CHECK(result.preservation == ConfigPreservationState::kVerified);
    CHECK(std::filesystem::file_size(result.preservedPath) == 0);
}

void testUnexpectedTransactionChanges(const std::filesystem::path &tmp) {
    const ConfigSavePoint points[] = {ConfigSavePoint::kIntent, ConfigSavePoint::kPrimary, ConfigSavePoint::kBackup,
                                      ConfigSavePoint::kFinalize};
    unsigned index = 0;
    for (const auto point : points) {
        const auto path = tmp / ("external-" + std::to_string(index++) + ".ini");
        auto backup = path;
        backup += ".previous";
        auto journal = path;
        journal += ".transaction";
        Config file;
        CHECK(!file.loadStrict(path, true));
        file.set("test", "value", "older");
        CHECK(!file.saveRecoverable());
        file.set("test", "value", "old");
        CHECK(!file.saveRecoverable());
        file.set("test", "value", "new");
        const auto changed = point == ConfigSavePoint::kIntent    ? path
                             : point == ConfigSavePoint::kPrimary ? path
                             : point == ConfigSavePoint::kBackup  ? backup
                                                                  : journal;
        const std::string external = "[test]\nvalue=external\n";
        const auto result = file.saveRecoverableDetailed([&](ConfigSavePoint current) {
            if (current == point)
                std::ofstream(changed, std::ios::binary | std::ios::trunc) << external;
            return false;
        });
        CHECK(result.error);
        CHECK(result.state ==
              (point == ConfigSavePoint::kFinalize ? ConfigSaveState::kUncertain : ConfigSaveState::kRecoveryRequired));
        std::ifstream stream(changed, std::ios::binary);
        const std::string actual((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        CHECK(actual == external);
        stream.close();
        CHECK(std::filesystem::exists(journal) == (point != ConfigSavePoint::kIntent));
        if (point != ConfigSavePoint::kIntent)
            CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kBlocked);
    }
}

void testLatePublicationChanges(const std::filesystem::path &tmp) {
    for (const bool existing : {false, true}) {
        const auto path = tmp / (existing ? "late-existing.ini" : "late-new.ini");
        auto journal = path;
        journal += ".transaction";
        Config file;
        CHECK(!file.loadStrict(path, true));
        if (existing) {
            file.set("test", "value", "old");
            CHECK(!file.saveRecoverable());
        }
        file.set("test", "value", "proposed");
        unsigned replacements = 0;
        const auto changed = existing ? path : journal;
        const std::string external = "[test]\nvalue=external\n";
        const auto result = file.saveRecoverableDetailed([&](ConfigSavePoint point) {
            if (point == ConfigSavePoint::kReplaceDestination && ++replacements == (existing ? 2u : 1u))
                std::ofstream(changed, std::ios::binary | std::ios::trunc) << external;
            return false;
        });
        CHECK(result.error);
        CHECK(result.state == (existing ? ConfigSaveState::kRecoveryRequired : ConfigSaveState::kFailed));
        std::ifstream stream(changed, std::ios::binary);
        const std::string actual((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
        CHECK(actual == external);
        stream.close();
        CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kBlocked);
    }
}

void testSnapshotDirectoryReplacement(const std::filesystem::path &tmp) {
    const auto dir = tmp / "managed";
    const auto original = tmp / "original";
    std::filesystem::create_directory(dir);
    const auto path = dir / "profile.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "new");
    CHECK(!file.saveRecoverable());
    Config backup;
    CHECK(!backup.loadBackup(path));
    std::filesystem::rename(dir, original);
    std::filesystem::copy(original, dir, std::filesystem::copy_options::recursive);
    CHECK(file.checkRecoverableSnapshot());
    file.set("test", "value", "edited");
    CHECK(file.saveRecoverable());
    CHECK(backup.restoreBackup(path));
    Config read;
    CHECK(!read.loadStrict(path));
    CHECK(read.get("test", "value") == "new");
    std::filesystem::remove_all(dir);
    std::filesystem::rename(original, dir);
    CHECK(!file.checkRecoverableSnapshot());
    CHECK(!backup.restoreBackup(path));
}

void testUnifiedDomainRevision(const std::filesystem::path &tmp) {
    const auto path = tmp / "revision.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("profile", "value", "first");
    CHECK(file.saveRecoverableDetailed({}, {}, "profile").state == ConfigSaveState::kCommitted);
    const auto first = file.generation();
    CHECK(file.get("profile", "revision") == first);
    file.set("profile", "value", "second");
    CHECK(file.saveRecoverableDetailed({}, {}, "profile").state == ConfigSaveState::kCommitted);
    const auto second = file.generation();
    CHECK(second != first);
    CHECK(file.get("profile", "revision") == second);
    const auto failure = file.saveRecoverableDetailed(
        [](ConfigSavePoint point) { return point == ConfigSavePoint::kPrimary; }, {}, "profile");
    CHECK(failure.state == ConfigSaveState::kRecoveryRequired);
    CHECK(file.get("profile", "revision") == second);
    CHECK(file.generation() == second);
    CHECK(!Config::reconcileSaveTransaction(path));
    Config backup;
    CHECK(!backup.loadBackup(path));
    CHECK(backup.restoreBackupDetailed(path, "profile", first, false).error);
    CHECK(backup.restoreBackupDetailed(path, "profile", second, false).error);
    CHECK(backup.restoreBackupDetailed(path, "profile", {}, false).state == ConfigSaveState::kCommitted);
    CHECK(backup.generation() != first && backup.generation() != second);
    CHECK(backup.get("profile", "revision") == backup.generation());
}

void testRecoveryLimitsAndLateQuarantine(const std::filesystem::path &tmp) {
    const auto path = tmp / "limited-recovery.ini";
    Config file;
    CHECK(!file.loadStrict(path, true, 128));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "new");
    CHECK(!file.saveRecoverable());
    Config inspection;
    CHECK(!inspection.loadBackup(path, 128));
    std::ofstream(path, std::ios::binary | std::ios::trunc) << std::string(129, 'x');
    CHECK(inspection.restoreBackupDetailed(path, {}, {}, true).error);
    ConfigQuarantine quarantine;
    CHECK(!Config::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, quarantine, 128));
    CHECK(quarantine.oversized());
    const auto result = Config::confirmQuarantineDetailed(quarantine, [&](ConfigSavePoint point) {
        if (point == ConfigSavePoint::kReplaceDestination)
            std::ofstream(path, std::ios::binary | std::ios::app) << 'y';
        return false;
    });
    CHECK(result.state == ConfigSaveState::kFailed);
    CHECK(std::filesystem::file_size(path) == 130);
    CHECK(!Config::inspectQuarantine(path, ConfigRecoveryFile::kPrimary, quarantine, 128));
    const auto moved = Config::confirmQuarantineDetailed(quarantine);
    CHECK(moved.state == ConfigSaveState::kCommitted);
#if defined(_WIN32)
    CHECK(std::filesystem::file_size(contentWindowsPath(moved.preservedPath)) == 130);
#else
    CHECK(std::filesystem::file_size(moved.preservedPath) == 130);
#endif
    CHECK(!inspection.loadBackup(path, 128));
    CHECK(!inspection.restoreBackup(path));
}

void testOversizedPreviousGeneration(const std::filesystem::path &tmp) {
    const auto path = tmp / "oversized-previous.ini";
    auto previous = path;
    previous += ".previous";
    Config file;
    CHECK(!file.loadStrict(path, true, 128));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "new");
    CHECK(!file.saveRecoverable());
    std::ofstream(previous, std::ios::binary | std::ios::trunc) << std::string(129, 'x');
    file.set("test", "value", "proposed");
    CHECK(file.saveRecoverableDetailed().state == ConfigSaveState::kRecoveryRequired);
    CHECK(std::filesystem::file_size(previous) == 129);
    CHECK(!std::filesystem::exists(tmp / "oversized-previous.ini.transaction"));
    Config read;
    CHECK(!read.loadStrict(path, false, 128));
    CHECK(read.get("test", "value") == "new");
    ConfigQuarantine inspection;
    CHECK(!Config::inspectQuarantine(path, ConfigRecoveryFile::kPrevious, inspection, 128));
    CHECK(inspection.oversized());
    CHECK(inspection.size() == 129);
    const auto quarantined = Config::confirmQuarantineDetailed(inspection);
    CHECK(quarantined.state == ConfigSaveState::kCommitted);
    CHECK(!std::filesystem::exists(previous));
#if defined(_WIN32)
    std::ifstream evidence(contentWindowsPath(quarantined.preservedPath), std::ios::binary);
#else
    std::ifstream evidence(quarantined.preservedPath, std::ios::binary);
#endif
    const std::string bytes((std::istreambuf_iterator<char>(evidence)), std::istreambuf_iterator<char>());
    CHECK(bytes == std::string(129, 'x'));
    CHECK(!read.loadStrict(path, false, 128));
    CHECK(read.get("test", "value") == "new");
}

void testManagedWriteInterfaces(const std::filesystem::path &tmp) {
    const auto path = tmp / "managed-interfaces.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "first");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "second");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "proposed");
    CHECK(file.save());
    CHECK(file.saveAtomic());
    CHECK(file.saveStrictAtomic());
    Config legacy;
    CHECK(!legacy.load(path));
    legacy.set("test", "value", "legacy bypass");
    CHECK(legacy.saveStrictAtomic());
    Config backup;
    CHECK(!backup.loadBackup(path));
    CHECK(backup.save());
    CHECK(backup.saveAtomic());
    CHECK(backup.saveStrictAtomic());
    CHECK(
        file.saveRecoverableDetailed([](ConfigSavePoint point) { return point == ConfigSavePoint::kPrimary; }).state ==
        ConfigSaveState::kRecoveryRequired);
    CHECK(Config::checkNoPendingTransaction(path));
    CHECK(file.saveStrictAtomic());
    CHECK(!Config::reconcileSaveTransaction(path));
    CHECK(!Config::checkNoPendingTransaction(path));
    Config read;
    CHECK(!read.loadStrict(path));
    CHECK(read.get("test", "value") == "second");
}

void testRecoveryDomainValidation(const std::filesystem::path &tmp) {
    const auto path = tmp / "domain-validation.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("profile", "name", "old");
    CHECK(file.saveRecoverableDetailed({}, {}, "profile").state == ConfigSaveState::kCommitted);
    file.set("profile", "name", "new");
    CHECK(file.saveRecoverableDetailed({}, {}, "profile").state == ConfigSaveState::kCommitted);
    Config backup;
    CHECK(!backup.loadBackup(path));
    const auto originalRevision = backup.get("profile", "revision");
    // Reject only the newly generated candidate, not the inspected backup.
    const auto rejected = backup.restoreBackupDetailed(path, "profile", {}, true, {}, [&](const Config &candidate) {
        return candidate.get("profile", "revision") == originalRevision ? Error::success()
                                                                        : Error::fail("Synthetic domain refusal");
    });
    CHECK(rejected.state == ConfigSaveState::kFailed);
    CHECK(rejected.preservedPath.empty());
    CHECK(backup.get("profile", "name") == "old");
    CHECK(backup.get("profile", "revision") == originalRevision);
    Config read;
    CHECK(!read.loadStrict(path));
    CHECK(read.get("profile", "name") == "new");
    bool permitted = true;
    const auto late = backup.restoreBackupDetailed(
        path, "profile", {}, true,
        [&](ConfigSavePoint point) {
            if (point == ConfigSavePoint::kPreserveDirectorySync)
                permitted = false;
            return false;
        },
        [&](const Config &) { return permitted ? Error::success() : Error::fail("Synthetic domain change"); });
    CHECK(late.state == ConfigSaveState::kFailed);
    CHECK(late.preservation == ConfigPreservationState::kVerified);
    CHECK(backup.get("profile", "name") == "old");
    CHECK(backup.get("profile", "revision") == originalRevision);
    CHECK(!read.loadStrict(path));
    CHECK(read.get("profile", "name") == "new");
    CHECK(!backup.restoreBackup(path, "profile", {}));
    CHECK(backup.get("profile", "name") == "old");
}

void testManagedPermissions(const std::filesystem::path &tmp) {
#if !defined(_WIN32)
    const auto path = tmp / "permissions.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    struct stat before {};
    CHECK(::stat(path.c_str(), &before) == 0);
    CHECK((before.st_mode & 0777) == 0600);
    CHECK(::chmod(path.c_str(), 0640) == 0);
    CHECK(!file.loadStrict(path));
    file.set("test", "value", "new");
    CHECK(!file.saveRecoverable());
    struct stat after {};
    CHECK(::stat(path.c_str(), &after) == 0);
    CHECK((after.st_mode & 0777) == 0640);
    CHECK(after.st_uid == before.st_uid && after.st_gid == before.st_gid);
    file.set("test", "value", "proposed");
    unsigned replacements = 0;
    const auto result = file.saveRecoverableDetailed([&](ConfigSavePoint point) {
        if (point == ConfigSavePoint::kReplaceDestination && ++replacements == 2)
            CHECK(::chmod(path.c_str(), 0600) == 0);
        return false;
    });
    CHECK(result.state == ConfigSaveState::kRecoveryRequired);
    CHECK(::stat(path.c_str(), &after) == 0);
    CHECK((after.st_mode & 0777) == 0600);
    CHECK(Config::reconcileSaveTransactionDetailed(path).state == ConfigReconcileState::kAbandoned);
    CHECK(!file.loadStrict(path));
    CHECK(file.get("test", "value") == "new");
#else
    // POSIX mode assertions do not establish Windows ACL behavior.
    (void)tmp;
#endif
}

void testPreparationOwnership(const std::filesystem::path &tmp) {
    const auto path = tmp / "ownership.ini";
    Config file;
    CHECK(!file.loadStrict(path, true));
    file.set("test", "value", "older");
    CHECK(!file.saveRecoverable());
    file.set("test", "value", "old");
    CHECK(!file.saveRecoverable());
    const auto stages = [&]() {
        std::vector<std::filesystem::path> found;
        for (const auto &entry : std::filesystem::directory_iterator(tmp))
            if (entry.path().filename().string().starts_with(".reluva-config-") &&
                !entry.path().filename().string().ends_with(".receipt"))
                found.push_back(entry.path());
        return found;
    };
    CHECK(stages().empty());
    file.set("test", "value", "proposed");
    unsigned readbacks = 0;
    const auto failed = file.saveRecoverableDetailed(
        [&](ConfigSavePoint point) { return point == ConfigSavePoint::kReadbackTemporary && ++readbacks == 3; });
    CHECK(failed.state == ConfigSaveState::kFailed);
    CHECK(stages().empty());
    CHECK(!std::filesystem::exists(tmp / "ownership.ini.transaction"));
    std::filesystem::path substituted;
    const auto rejected = file.saveRecoverableDetailed([&](ConfigSavePoint point) {
        if (point != ConfigSavePoint::kReadbackTemporary || !substituted.empty())
            return false;
        const auto found = stages();
        CHECK(found.size() == 1);
        if (found.size() != 1)
            return true;
        substituted = found.front();
        // Preserve the original object so its physical ID cannot be reused.
        std::filesystem::rename(substituted, tmp / "displaced-stage");
        std::ofstream(substituted, std::ios::binary) << "unrelated";
        return true;
    });
    CHECK(rejected.state == ConfigSaveState::kFailed);
    CHECK(!substituted.empty());
    std::ifstream in(substituted, std::ios::binary);
    const std::string bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(bytes == "unrelated");
    in.close();
    std::vector<ConfigStageObservation> observations;
    CHECK(!Config::inspectStages(path, observations));
    bool foundUnverified = false;
    for (const auto &item : observations)
        if (item.path == substituted && item.state == ConfigStageState::kUnverified)
            foundUnverified = true;
    CHECK(foundUnverified);
    CHECK(std::filesystem::exists(substituted));
    // Observe a sealed stage after intentionally invalidating its path.
    // A different destination must never report a matching receipt.
    std::filesystem::path sealed;
    unsigned preparedCount = 0;
    const auto stopped = file.saveRecoverableDetailed([&](ConfigSavePoint point) {
        if (point != ConfigSavePoint::kCreateTemporary || ++preparedCount != 2)
            return false;
        for (const auto &stage : stages()) {
            auto receipt = stage;
            receipt += ".receipt";
            if (std::filesystem::exists(receipt)) {
                sealed = stage;
                // Change its metadata so ordinary cleanup retains the evidence.
                std::ofstream(stage, std::ios::binary | std::ios::app) << "changed";
                break;
            }
        }
        return true;
    });
    CHECK(stopped.state == ConfigSaveState::kFailed);
    CHECK(!sealed.empty());
    CHECK(!Config::inspectStages(path, observations));
    bool foundChanged = false;
    for (const auto &item : observations)
        if (item.path == sealed && item.state == ConfigStageState::kChanged)
            foundChanged = true;
    CHECK(foundChanged);
    CHECK(!Config::inspectStages(tmp / "other.ini", observations));
    for (const auto &item : observations)
        CHECK(item.state != ConfigStageState::kMatchingReceipt);
    CHECK(!std::filesystem::exists(tmp / "ownership.ini.transaction"));
    Config read;
    CHECK(!read.loadStrict(path));
    CHECK(read.get("test", "value") == "old");
    CHECK(!read.loadBackup(path));
    CHECK(read.get("test", "value") == "older");
}

void testRecovery(const std::filesystem::path &tmp) {
    const auto path = tmp / "recoverable.ini";
    Config first;
    CHECK(!first.loadStrict(path, true));
    first.set("profile", "name", "first");
    CHECK(!first.saveRecoverable());
    Config stale;
    CHECK(!stale.loadStrict(path));
    first.set("profile", "name", "second");
    CHECK(!first.saveRecoverable());
    stale.set("profile", "name", "stale");
    CHECK(stale.saveRecoverable());
    Config backup;
    CHECK(!backup.loadBackup(path));
    CHECK(backup.get("profile", "name") == "first");
    first.set("profile", "name", "bad\nvalue");
    CHECK(first.saveRecoverable());
    CHECK(!backup.loadBackup(path));
    CHECK(backup.get("profile", "name") == "first");
    first.set("profile", "name", "second");
    const auto lock = tmp / "recoverable.ini.lock";
    CHECK(std::filesystem::is_regular_file(lock));
    first.set("profile", "name", "third");
#if defined(_WIN32)
    const HANDLE held = CreateFileW(lock.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    CHECK(held != INVALID_HANDLE_VALUE);
    OVERLAPPED range{};
    CHECK(LockFileEx(held, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &range));
    CHECK(first.saveRecoverable());
    CHECK(CloseHandle(held));
#else
    const int held = ::open(lock.c_str(), O_RDWR | O_CLOEXEC);
    CHECK(held >= 0);
    CHECK(::flock(held, LOCK_EX | LOCK_NB) == 0);
    CHECK(first.saveRecoverable());
    CHECK(::close(held) == 0);
#endif
    CHECK(!first.checkRecoverableSnapshot());
    std::ofstream(path) << "damaged\n";
    CHECK(first.saveRecoverable());
    CHECK(backup.restoreBackup(path));
    CHECK(!backup.loadBackup(path));
    CHECK(backup.saveRecoverable());
    CHECK(!backup.restoreBackup(path));
    Config restored;
    CHECK(!restored.loadStrict(path));
    CHECK(restored.get("profile", "name") == "first");
    CHECK(!backup.loadBackup(path));
    CHECK(backup.get("profile", "name") == "first");
    std::filesystem::remove(path);
    CHECK(!restored.loadStrict(path, true));
    restored.set("profile", "name", "new");
    CHECK(restored.saveRecoverable());
    CHECK(backup.restoreBackup(path));
    CHECK(!backup.loadBackup(path));
    CHECK(!backup.restoreBackup(path));
}

void testCheckedProfileActivation(const std::filesystem::path &tmp) {
    const std::string targetId(32, 'a');
    std::filesystem::create_directories(tmp / ("target-" + targetId));
    Config config;
    CHECK(!config.loadStrict(tmp / "main.ini", true));
    config.set("game", "content.target_id", targetId);
    CHECK(!config.saveRecoverable());
    StoredContentProfile profile;
    CHECK(!createStoredContentProfile(tmp, targetId, "Saved", {}, profile));
    CHECK(activateStoredContentProfile(config, "game", tmp, profile.profileId, ""));
    CHECK(!config.has("game", "content.active_profile"));
    CHECK(!activateStoredContentProfile(config, "game", tmp, profile.profileId, profile.revision));
    CHECK(config.get("game", "content.active_profile") == profile.profileId);
    const auto oldRevision = profile.revision;
    profile.name = "Changed";
    CHECK(!writeStoredContentProfile(tmp, profile));
    CHECK(activateStoredContentProfile(config, "game", tmp, profile.profileId, oldRevision));
    {
        ConfigOperationLock held;
        CHECK(!acquireContentTargetLock(tmp, targetId, held));
        CHECK(activateStoredContentProfile(config, "game", tmp, "", ""));
        CHECK(config.get("game", "content.active_profile") == profile.profileId);
        CHECK(reconcileStoredProfile(tmp, targetId, profile.profileId).state == ConfigReconcileState::kBlocked);
        StoredContentProfile copy;
        CHECK(duplicateStoredContentProfile(tmp, profile, "Blocked copy", copy));
    }
    CHECK(!activateStoredContentProfile(config, "game", tmp, "", ""));
    CHECK(config.has("game", "content.active_profile"));
    CHECK(config.get("game", "content.active_profile").empty());
    CHECK(retireTargetContentProfile(config, "game", tmp, profile, [](ConfigSavePoint point) {
              return point == ConfigSavePoint::kSerialize;
          }).error);
    CHECK(!config.has("game", "content.retired." + profile.profileId));
    CHECK(!retireTargetContentProfile(config, "game", tmp, profile).error);
    CHECK(activateStoredContentProfile(config, "game", tmp, profile.profileId, profile.revision));
    StoredContentProfile retainedProfile;
    CHECK(!readStoredContentProfile(tmp, targetId, profile.profileId, retainedProfile));
    CHECK(retainedProfile.revision == profile.revision);
    std::vector<ContentProfileInventoryEntry> retiredInventory;
    CHECK(!inspectContentProfileInventory(config, "game", tmp, retiredInventory));
    CHECK(retiredInventory.size() == 1 && retiredInventory.front().state == ContentProfileLifecycle::kRetired);
    CHECK(!reopenRetiredContentProfile(config, "game", tmp, profile).error);
    CHECK(!config.has("game", "content.retired." + profile.profileId));
    Config reloaded;
    CHECK(!reloaded.loadStrict(tmp / "main.ini"));
    CHECK(inspectContentSelection(reloaded, "game", tmp).state == ContentSelectionState::kExplicitVanilla);
}

void testStorageBoundary(const std::filesystem::path &tmp) {
    const auto root = std::filesystem::canonical(tmp);
    const auto source = root / "source";
    const auto other = root / "writable";
    std::filesystem::create_directory(source);
    const std::vector<ProtectedContentRoot> sources{{source, ProtectedContentKind::kBaseGame},
                                                    {root / "missing-mod", ProtectedContentKind::kRegisteredMod}};
    CHECK(!validateContentWriteBoundary(other / "new", sources));
    CHECK(validateContentWriteBoundary(source, sources));
    CHECK(validateContentWriteBoundary(source / "new", sources));
    CHECK(validateContentWriteBoundary(root, sources));
    CHECK(validateContentWriteBoundary(root / "missing-mod" / "new", sources));
    CHECK(!std::filesystem::exists(other));
    std::error_code ec;
    std::filesystem::create_directory_symlink(source, root / "alias", ec);
    if (!ec)
        CHECK(validateContentWriteBoundary(root / "alias" / "new", sources));
    std::ofstream(root / "file") << "not a directory";
    CHECK(validateContentWriteBoundary(root / "file" / "new", sources));
}

void testStoragePreparation(const std::filesystem::path &tmp) {
    const auto root = std::filesystem::canonical(tmp);
    ContentStorageRoots roots{root / "data", root / "config", root / "cache", root / "state"};
    const std::string target(32, 'a');
    const std::string profile(32, 'b');
    const std::string session(32, 'c');
    const auto source = root / "source";
    std::filesystem::create_directory(source);
    const std::vector<ProtectedContentRoot> sources{{source, ProtectedContentKind::kBaseGame}};
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, target, profile, "release", session, false, paths));
    auto invalid = paths;
    invalid.cache = invalid.saves;
    CHECK(prepareContentWritablePaths(invalid, false, sources));
    CHECK(!std::filesystem::exists(roots.data));
    invalid = paths;
    invalid.settings = source / "settings";
    CHECK(prepareContentWritablePaths(invalid, false, sources));
    CHECK(!std::filesystem::exists(roots.data));
    auto missingSources = sources;
    missingSources.push_back({roots.state / "unavailable-mod", ProtectedContentKind::kRegisteredMod});
    CHECK(prepareContentWritablePaths(paths, false, missingSources));
    CHECK(!std::filesystem::exists(roots.state));
    CHECK(!std::filesystem::exists(roots.data));
    CHECK(!std::filesystem::exists(roots.state / "unavailable-mod"));
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    CHECK(std::filesystem::is_directory(paths.saves));
    std::ofstream(paths.saves / "save.dat") << "keep";
    CHECK(!prepareContentWritablePaths(paths, false, sources));
    CHECK(std::filesystem::exists(paths.saves / "save.dat"));
    ContentWritablePaths temporary;
    CHECK(!contentWritablePaths(roots, target, profile, "release", std::string(32, 'd'), true, temporary));
    auto swapped = temporary;
    std::swap(swapped.saves, swapped.cache);
    CHECK(prepareContentWritablePaths(swapped, true, sources));
    CHECK(!std::filesystem::exists(temporary.session));
    CHECK(!prepareContentWritablePaths(temporary, true, sources));
    CHECK(temporary.saves != paths.saves);
    CHECK(!validContentStorageRoot(root / "trailing" / ""));
    CHECK(validateContentWriteBoundary(source / "", sources));
    CHECK(contentStorageLifetime(ContentStoragePurpose::kSaves, false) == ContentStorageLifetime::kPersistent);
    CHECK(contentStorageLifetime(ContentStoragePurpose::kCache, false) == ContentStorageLifetime::kRebuildable);
    CHECK(contentStorageLifetime(ContentStoragePurpose::kSaves, true) == ContentStorageLifetime::kSession);
}

void testStorageRetention(const std::filesystem::path &tmp) {
    const auto root = std::filesystem::canonical(tmp);
    ContentStorageRoots roots{root / "data", root / "config", root / "cache", root / "state"};
    ContentStorageRoots platform;
    CHECK(!contentStorageRootsFromPreference(root / "preferences" / "", platform));
    CHECK(platform.data == root / "preferences");
    CHECK(platform.config == platform.data && platform.cache == platform.data && platform.state == platform.data);
    CHECK(contentStorageRootsFromPreference(".", platform));
    CHECK(platform.data == root / "preferences");
    ContentManagementPaths management;
    CHECK(!contentManagementPaths(platform, management));
    CHECK(management.registry == platform.config / "rms" / "registry.ini");
    CHECK(management.official == platform.data / "rms" / "official");
    CHECK(!std::filesystem::exists(platform.data));
    ContentWritablePaths paths;
    CHECK(!contentWritablePaths(roots, std::string(32, 'a'), std::string(32, 'b'), "release", std::string(32, 'c'),
                                false, paths));
    CHECK(!prepareContentWritablePaths(paths, false, {}));
    std::ofstream(paths.saves / "save.dat") << "preserve";
    ContentRetentionObservation retention;
    CHECK(!inspectContentRetention(roots, std::string(32, 'a'), std::string(32, 'b'), "release", {}, retention));
    CHECK(retention.entries.size() == 3 && retention.entries[0].exists);
    CHECK(!confirmContentRetention(roots, retention, {}));
    ContentRetentionEntry deletion{};
    CHECK(inspectContentSaveDeletion(roots, retention, false, true, {}, deletion));
    CHECK(inspectContentSaveDeletion(roots, retention, true, false, {}, deletion));
    CHECK(!inspectContentSaveDeletion(roots, retention, true, true, {}, deletion));
    CHECK(deletion.path == paths.saves && deletion.exists);
    CHECK(std::filesystem::exists(paths.saves / "save.dat"));
    ContentManagementPaths retainedManagement;
    CHECK(!contentManagementPaths(roots, retainedManagement));
    std::filesystem::create_directories(retainedManagement.profiles / ("target-" + retention.targetId));
    Config authority;
    CHECK(!authority.loadStrict(roots.config / "retention-main.ini", true));
    authority.set("game", "content.target_id", retention.targetId);
    CHECK(!authority.saveRecoverable());
    StoredContentProfile retained{retention.targetId, retention.profileId, "Retained", {}, {}};
    CHECK(!writeStoredContentProfile(retainedManagement.profiles, retained));
    CHECK(inspectRetiredProfileSaveDeletion(authority, "game", roots, retention, true, true, {}, deletion));
    CHECK(!retireTargetContentProfile(authority, "game", retainedManagement.profiles, retained).error);
    CHECK(!inspectRetiredProfileSaveDeletion(authority, "game", roots, retention, true, true, {}, deletion));
    CHECK(deletion.path == paths.saves);
    CHECK(!reopenRetiredContentProfile(authority, "game", retainedManagement.profiles, retained).error);
    CHECK(inspectRetiredProfileSaveDeletion(authority, "game", roots, retention, true, true, {}, deletion));
    CHECK(std::filesystem::exists(paths.saves / "save.dat"));
    CHECK(confirmContentRetention(roots, retention, {{paths.saves, ProtectedContentKind::kBaseGame}}));
    auto altered = retention;
    altered.entries[0].path = paths.cache;
    CHECK(confirmContentRetention(roots, altered, {}));
    CHECK(std::filesystem::exists(paths.saves / "save.dat"));
    std::filesystem::path cleanup;
    CHECK(validateContentCleanup(paths, ContentStoragePurpose::kSaves, false, true, {}, cleanup));
    CHECK(validateContentCleanup(paths, ContentStoragePurpose::kCache, false, false, {}, cleanup));
    CHECK(!validateContentCleanup(paths, ContentStoragePurpose::kCache, false, true, {}, cleanup));
    CHECK(cleanup == paths.cache);
    CHECK(!validateContentSaveCopy(paths.saves, root / "copy", {}));
    CHECK(validateContentSaveCopy(paths.saves, paths.saves / "copy", {}));
    CHECK(validateContentSaveCopy(paths.saves, paths.settings, {}));
    CHECK(!std::filesystem::exists(root / "copy"));
    CHECK(std::filesystem::exists(paths.saves / "save.dat"));
    std::vector<ContentSaveCopyEntry> observation;
    CHECK(!inspectContentSaveCopy(paths.saves, root / "copy", {}, {"save.dat"}, 64, observation));
    CHECK(observation.size() == 1);
    CHECK(observation[0].bytes.size() == 8);
    CHECK(validContentSaveRelativePath("nested/save.dat"));
    CHECK(content_storage_detail::prefix("nested", "nested/save.dat"));
    CHECK(!content_storage_detail::prefix("nested", "nested-other/save.dat"));
#if defined(_WIN32) || defined(__APPLE__)
    CHECK(content_storage_detail::prefix("Nested", "nested/save.dat"));
    CHECK(validateContentWriteBoundary(root / "Missing" / "save",
                                       {{root / "missing", ProtectedContentKind::kRegisteredMod}}));
#endif
    CHECK(!validContentSaveRelativePath("../save.dat"));
    CHECK(!validContentSaveRelativePath("nested/CON.dat"));
    CHECK(!validContentSaveRelativePath("nested/"));
    CHECK(!validContentSaveRelativePath(std::string(256, 'x')));
    std::filesystem::path deep;
    for (unsigned i = 0; i < 33; ++i)
        deep /= "nested";
    CHECK(!validContentSaveRelativePath(deep));
    content_storage_detail::SavePathIndex index;
    CHECK(!index.add("Folder/one.dat"));
    CHECK(!index.add("Folder/two.dat"));
    CHECK(index.add("folder/three.dat"));
    CHECK(index.add("Folder/ONE.dat"));
    CHECK(index.add("Folder"));
    CHECK(index.add("Folder/one.dat/child"));
    content_storage_detail::SavePathIndex reverseIndex;
    CHECK(!reverseIndex.add("parent"));
    CHECK(reverseIndex.add("parent/child"));
#if !defined(_WIN32)
    CHECK(!validContentSaveRelativePath("nested\\save.dat"));
#endif
    std::ofstream(paths.saves / "empty.dat");
    std::vector<ContentSaveCopyEntry> exactBudget;
    CHECK(!inspectContentSaveCopy(paths.saves, root / "copy", {}, {"save.dat", "empty.dat"}, 8, exactBudget));
    CHECK(exactBudget.size() == 2);
    const auto emptyOutput =
        publishContentSaveMigration(paths.saves, root / "empty-output", {}, exactBudget, exactBudget, 8);
    CHECK(emptyOutput.state == ContentSavePublicationState::kPublished);
    CHECK(std::filesystem::file_size(root / "empty-output" / "empty.dat") == 0);
    CHECK(!recheckContentSaveCopy(paths.saves, root / "copy", {}, observation, 64));
    std::vector<ContentSaveCopyEntry> prepared;
    CHECK(!prepareContentSaveMigration(
        paths.saves, root / "copy", {}, observation, 64,
        [](const auto &input, auto &output) {
            output = input;
            output[0].relative = "converted.dat";
            return Error::success();
        },
        prepared));
    CHECK(prepared.size() == 1 && prepared[0].relative == "converted.dat");
    CHECK(prepareContentSaveMigration(
        paths.saves, root / "copy", {}, observation, 64,
        [](const auto &input, auto &output) {
            output = input;
            output[0].relative = "../escape.dat";
            return Error::success();
        },
        prepared));
    CHECK(prepared.size() == 1 && prepared[0].relative == "converted.dat");
    CHECK(prepareContentSaveMigration(
        paths.saves, root / "copy", {}, observation, 64,
        [](const auto &input, auto &output) {
            output = input;
            output[0].bytes.resize(65);
            return Error::success();
        },
        prepared));
    CHECK(!std::filesystem::exists(root / "copy"));
    auto colliding = prepared;
    colliding.push_back({"CONVERTED.dat", {1}});
    CHECK(publishContentSaveMigration(paths.saves, root / "case-collision", {}, observation, colliding, 64).state ==
          ContentSavePublicationState::kRefused);
    CHECK(!std::filesystem::exists(root / "case-collision"));
    CHECK(inspectContentSaveCopy(paths.saves, root / "copy", {}, {"save.dat", "SAVE.dat"}, 64, observation));
    CHECK(observation.size() == 1 && observation[0].bytes.size() == 8);
    const auto published = publishContentSaveMigration(paths.saves, root / "published", {}, observation, prepared, 64);
    CHECK(published.state == ContentSavePublicationState::kPublished);
    CHECK(std::filesystem::exists(root / "published" / "converted.dat"));
#if defined(_WIN32)
    PrivateContentSecurity security;
    CHECK(security.initialize());
    CHECK(content_storage_detail::privateSaveEntryMatches(root / "published", true, security));
    CHECK(content_storage_detail::privateSaveEntryMatches(root / "published" / "converted.dat", false, security));
    auto nestedOutput = prepared;
    nestedOutput[0].relative = "nested/deeper/converted.dat";
    const auto privateNested =
        publishContentSaveMigration(paths.saves, root / "private-nested", {}, observation, nestedOutput, 64);
    CHECK(privateNested.state == ContentSavePublicationState::kPublished);
    CHECK(content_storage_detail::privateSaveEntryMatches(root / "private-nested" / "nested", true, security));
    CHECK(
        content_storage_detail::privateSaveEntryMatches(root / "private-nested" / "nested" / "deeper", true, security));
    CHECK(content_storage_detail::privateSaveEntryMatches(
        root / "private-nested" / "nested" / "deeper" / "converted.dat", false, security));
#else
    const auto privateMask = std::filesystem::perms::group_all | std::filesystem::perms::others_all;
    CHECK((std::filesystem::status(root / "published").permissions() & privateMask) == std::filesystem::perms::none);
    CHECK((std::filesystem::status(root / "published" / "converted.dat").permissions() & privateMask) ==
          std::filesystem::perms::none);
    auto nestedOutput = prepared;
    nestedOutput[0].relative = "nested/deeper/converted.dat";
    const auto privateNested =
        publishContentSaveMigration(paths.saves, root / "private-nested", {}, observation, nestedOutput, 64);
    CHECK(privateNested.state == ContentSavePublicationState::kPublished);
    CHECK((std::filesystem::status(root / "private-nested" / "nested").permissions() & privateMask) ==
          std::filesystem::perms::none);
    CHECK((std::filesystem::status(root / "private-nested" / "nested" / "deeper").permissions() & privateMask) ==
          std::filesystem::perms::none);
    CHECK(!inspectPublishedSaveMigration(root / "private-nested", {}, nestedOutput, 64));
#endif
    CHECK(!inspectPublishedSaveMigration(root / "published", {}, prepared, 64));
    auto sameSizeEvidence = prepared;
    sameSizeEvidence[0].bytes[0] ^= 1;
    CHECK(inspectPublishedSaveMigration(root / "published", {}, sameSizeEvidence, 64));
    CHECK(!inspectPublishedSaveMigration(root / "published", {}, prepared, 64));
    ContentSaveInspection evidence;
    CHECK(!inspectSaveMigrationEvidence(root / "not-published", {}, prepared, 64, evidence));
    CHECK(evidence.state == ContentSaveInspectionState::kAbsent);
    CHECK(evidence.missing.size() == 1);
    CHECK(!inspectSaveMigrationEvidence(root / "published", {}, prepared, 64, evidence));
    CHECK(evidence.state == ContentSaveInspectionState::kMatching);
    CHECK(evidence.matching.size() == 1 && evidence.missing.empty());
    std::ofstream(root / "published" / "unexpected.dat") << "extra";
    CHECK(!inspectSaveMigrationEvidence(root / "published", {}, prepared, 64, evidence));
    CHECK(evidence.state == ContentSaveInspectionState::kDivergent);
    CHECK(evidence.unexpected.size() == 1 && evidence.matching.size() == 1);
    CHECK(inspectPublishedSaveMigration(root / "published", {}, prepared, 64));
    std::filesystem::remove(root / "published" / "unexpected.dat");
    std::filesystem::create_directory(root / "published" / "unexpected-dir");
    CHECK(inspectPublishedSaveMigration(root / "published", {}, prepared, 64));
    std::filesystem::remove(root / "published" / "unexpected-dir");
    CHECK(!inspectPublishedSaveMigration(root / "published", {}, prepared, 64));
    std::ofstream(root / "published" / "converted.dat") << "changed";
    CHECK(inspectPublishedSaveMigration(root / "published", {}, prepared, 64));
    CHECK(!inspectSaveMigrationEvidence(root / "published", {}, prepared, 64, evidence));
    CHECK(evidence.state == ContentSaveInspectionState::kDivergent);
    CHECK(evidence.changed.size() == 1);
    CHECK(inspectSaveMigrationEvidence(root / "published", {}, prepared, 1, evidence));
    CHECK(evidence.state == ContentSaveInspectionState::kDivergent);
    const auto interrupted = publishContentSaveMigration(
        paths.saves, root / "interrupted", {}, observation, prepared, 64,
        [](ContentSavePublicationPoint point) { return point == ContentSavePublicationPoint::kAfterFile; });
    CHECK(interrupted.state == ContentSavePublicationState::kIncomplete);
    CHECK(std::filesystem::exists(root / "interrupted" / "converted.dat"));
    CHECK(publishContentSaveMigration(paths.saves, root / "interrupted", {}, observation, prepared, 64).state ==
          ContentSavePublicationState::kRefused);
    const auto reservedOnly = publishContentSaveMigration(
        paths.saves, root / "reserved", {}, observation, prepared, 64,
        [](ContentSavePublicationPoint point) { return point == ContentSavePublicationPoint::kReserved; });
    CHECK(reservedOnly.state == ContentSavePublicationState::kIncomplete);
    CHECK(std::filesystem::is_empty(root / "reserved"));
    CHECK(inspectPublishedSaveMigration(root / "reserved", {}, prepared, 64));
    CHECK(!inspectSaveMigrationEvidence(root / "reserved", {}, prepared, 64, evidence));
    CHECK(evidence.state == ContentSaveInspectionState::kPartial);
    CHECK(evidence.missing.size() == 1 && evidence.matching.empty());
    auto lostOutput = prepared;
    lostOutput[0].relative = "nested/converted.dat";
    const auto lostReservation = publishContentSaveMigration(
        paths.saves, root / "lost-reservation", {}, observation, lostOutput, 64,
        [&](ContentSavePublicationPoint point) {
            if (point == ContentSavePublicationPoint::kReserved)
                std::filesystem::rename(root / "lost-reservation", root / "retained-reservation");
            return false;
        });
    CHECK(lostReservation.state == ContentSavePublicationState::kIncomplete);
    CHECK(!std::filesystem::exists(root / "lost-reservation"));
    CHECK(std::filesystem::is_empty(root / "retained-reservation"));
    const auto substituted = publishContentSaveMigration(
        paths.saves, root / "substituted", {}, observation, lostOutput, 64, [&](ContentSavePublicationPoint point) {
            if (point == ContentSavePublicationPoint::kReserved) {
                std::filesystem::rename(root / "substituted", root / "original-reservation");
                std::filesystem::create_directory(root / "substituted");
            }
            return false;
        });
    CHECK(substituted.state == ContentSavePublicationState::kIncomplete);
    CHECK(std::filesystem::is_empty(root / "substituted"));
    CHECK(std::filesystem::is_empty(root / "original-reservation"));
    const auto lateSubstitution = publishContentSaveMigration(
        paths.saves, root / "late-substitution", {}, observation, prepared, 64, [&](ContentSavePublicationPoint point) {
            if (point == ContentSavePublicationPoint::kBeforeCompletion) {
                std::filesystem::rename(root / "late-substitution", root / "original-output");
                std::filesystem::copy(root / "original-output", root / "late-substitution",
                                      std::filesystem::copy_options::recursive);
            }
            return false;
        });
    CHECK(lateSubstitution.state == ContentSavePublicationState::kIncomplete);
    CHECK(!inspectPublishedSaveMigration(root / "original-output", {}, prepared, 64));
    CHECK(!inspectPublishedSaveMigration(root / "late-substitution", {}, prepared, 64));
    auto sharedParentOutput = lostOutput;
    sharedParentOutput.push_back({"nested/second.dat", {1, 2}});
    const auto sharedParent =
        publishContentSaveMigration(paths.saves, root / "shared-parent", {}, observation, sharedParentOutput, 64);
    CHECK(sharedParent.state == ContentSavePublicationState::kPublished);
    CHECK(!inspectPublishedSaveMigration(root / "shared-parent", {}, sharedParentOutput, 64));
    const auto foreignParent = publishContentSaveMigration(
        paths.saves, root / "foreign-parent", {}, observation, lostOutput, 64, [&](ContentSavePublicationPoint point) {
            if (point == ContentSavePublicationPoint::kReserved)
                std::filesystem::create_directory(root / "foreign-parent" / "nested");
            return false;
        });
    CHECK(foreignParent.state == ContentSavePublicationState::kIncomplete);
    CHECK(std::filesystem::is_empty(root / "foreign-parent" / "nested"));
    const auto changedParent = publishContentSaveMigration(
        paths.saves, root / "changed-parent", {}, observation, sharedParentOutput, 64,
        [&](ContentSavePublicationPoint point) {
            if (point == ContentSavePublicationPoint::kAfterFile &&
                !std::filesystem::exists(root / "retained-parent")) {
                std::filesystem::rename(root / "changed-parent" / "nested", root / "retained-parent");
                std::filesystem::create_directory(root / "changed-parent" / "nested");
            }
            return false;
        });
    CHECK(changedParent.state == ContentSavePublicationState::kIncomplete);
    CHECK(std::filesystem::is_empty(root / "changed-parent" / "nested"));
    CHECK(std::filesystem::exists(root / "retained-parent" / "converted.dat"));
    std::filesystem::create_directory(root / "receipts");
    const ContentSaveReceipt receipt{root / "receipts" / (std::string(32, 'd') + ".ini"), std::string(32, 'd')};
    const auto recorded =
        publishContentSaveMigration(paths.saves, root / "recorded", {}, observation, prepared, 64, {}, &receipt);
    CHECK(recorded.state == ContentSavePublicationState::kPublished);
    CHECK(!inspectSaveCompletionReceipt(receipt, paths.saves, root / "recorded", {}, prepared, 64));
    CHECK(inspectSaveCompletionReceipt(receipt, paths.saves, root / "published", {}, prepared, 64));
    auto differentEvidence = prepared;
    differentEvidence[0].bytes[0] ^= 1;
    CHECK(inspectSaveCompletionReceipt(receipt, paths.saves, root / "recorded", {}, differentEvidence, 64));
    CHECK(inspectSaveCompletionReceipt(receipt, paths.saves, root / "recorded", {}, prepared, 7));
    CHECK(inspectSaveCompletionReceipt(receipt, root / "other-source", root / "recorded", {}, prepared, 64));
    CHECK(!inspectSaveCompletionReceipt(receipt, paths.saves, root / "recorded", {}, prepared, 64));
    CHECK(publishContentSaveMigration(paths.saves, root / "receipt-reuse", {}, observation, prepared, 64, {}, &receipt)
              .state == ContentSavePublicationState::kRefused);
    CHECK(!std::filesystem::exists(root / "receipt-reuse"));
    const ContentSaveReceipt interruptedReceipt{root / "receipts" / (std::string(32, 'e') + ".ini"),
                                                std::string(32, 'e')};
    const auto unrecorded = publishContentSaveMigration(
        paths.saves, root / "unrecorded", {}, observation, prepared, 64,
        [](ContentSavePublicationPoint point) { return point == ContentSavePublicationPoint::kBeforeCompletion; },
        &interruptedReceipt);
    CHECK(unrecorded.state == ContentSavePublicationState::kIncomplete);
    CHECK(!std::filesystem::exists(interruptedReceipt.path));
    CHECK(inspectSaveCompletionReceipt(interruptedReceipt, paths.saves, root / "unrecorded", {}, prepared, 64));
    CHECK(
        reconcileSaveCompletionReceipt(interruptedReceipt, paths.saves, root / "unrecorded", {}, prepared, 64).state ==
        ConfigReconcileState::kNoTransaction);
    CHECK(!std::filesystem::exists(interruptedReceipt.path));
    const ContentSaveReceipt pendingReceipt{root / "receipts" / (std::string(32, 'f') + ".ini"), std::string(32, 'f')};
    const auto pendingPublication = publishContentSaveMigration(
        paths.saves, root / "pending-receipt", {}, observation, prepared, 64, {}, &pendingReceipt,
        [](ConfigSavePoint point) { return point == ConfigSavePoint::kFinalize; });
    CHECK(pendingPublication.state == ContentSavePublicationState::kIncomplete);
    CHECK(inspectSaveCompletionReceipt(pendingReceipt, paths.saves, root / "pending-receipt", {}, prepared, 64));
    CHECK(
        reconcileSaveCompletionReceipt(pendingReceipt, paths.saves, root / "pending-receipt", {}, differentEvidence, 64)
            .state == ConfigReconcileState::kBlocked);
    CHECK(publishContentSaveMigration(paths.saves, root / "pending-reuse", {}, observation, prepared, 64, {},
                                      &pendingReceipt)
              .state == ContentSavePublicationState::kRefused);
    CHECK(!std::filesystem::exists(root / "pending-reuse"));
    CHECK(
        reconcileSaveCompletionReceipt(pendingReceipt, paths.saves, root / "pending-receipt", {}, prepared, 64).state ==
        ConfigReconcileState::kCompleted);
    CHECK(!inspectSaveCompletionReceipt(pendingReceipt, paths.saves, root / "pending-receipt", {}, prepared, 64));
    CHECK(
        reconcileSaveCompletionReceipt(pendingReceipt, paths.saves, root / "pending-receipt", {}, prepared, 64).state ==
        ConfigReconcileState::kNoTransaction);
    // The exact-evidence format accepts output beyond the former 1 MiB cap.
    const ContentSaveReceipt largeReceipt{root / "receipts" / (std::string(32, 'a') + ".ini"), std::string(32, 'a')};
    auto largeOutput = prepared;
    largeOutput[0].bytes.resize(1024 * 1024 + 1, 0x5a);
    const uint64_t largeBudget = 2 * 1024 * 1024;
    CHECK(publishContentSaveMigration(paths.saves, root / "large-receipt", {}, observation, largeOutput, largeBudget,
                                      {}, &largeReceipt)
              .state == ContentSavePublicationState::kPublished);
    CHECK(
        !inspectSaveCompletionReceipt(largeReceipt, paths.saves, root / "large-receipt", {}, largeOutput, largeBudget));
    largeOutput[0].bytes.back() ^= 1;
    CHECK(
        inspectSaveCompletionReceipt(largeReceipt, paths.saves, root / "large-receipt", {}, largeOutput, largeBudget));
    const auto beforeCompletion = publishContentSaveMigration(
        paths.saves, root / "before-completion", {}, observation, prepared, 64,
        [](ContentSavePublicationPoint point) { return point == ContentSavePublicationPoint::kBeforeCompletion; });
    CHECK(beforeCompletion.state == ContentSavePublicationState::kIncomplete);
    CHECK(std::filesystem::exists(root / "before-completion" / "converted.dat"));
    const auto lateMutation = publishContentSaveMigration(
        paths.saves, root / "late-mutation", {}, observation, prepared, 64, [&](ContentSavePublicationPoint point) {
            if (point == ContentSavePublicationPoint::kBeforeCompletion)
                std::ofstream(root / "late-mutation" / "unexpected.dat") << "late";
            return false;
        });
    CHECK(lateMutation.state == ContentSavePublicationState::kIncomplete);
    CHECK(std::filesystem::exists(root / "late-mutation" / "unexpected.dat"));
    CHECK(std::filesystem::exists(paths.saves / "save.dat"));
    CHECK(publishContentSaveMigration(paths.saves, root / "before-completion", {}, observation, prepared, 64).state ==
          ContentSavePublicationState::kRefused);
    CHECK(publishContentSaveMigration(paths.saves, root / "published", {}, observation, prepared, 64).state ==
          ContentSavePublicationState::kRefused);
    CHECK(inspectContentSaveCopy(paths.saves, root / "copy", {}, {"save.dat"}, 4, observation));
    CHECK(observation.size() == 1 && observation[0].bytes.size() == 8);
    CHECK(inspectContentSaveCopy(paths.saves, root / "copy", {}, {"../save.dat"}, 64, observation));
    CHECK(inspectContentSaveCopy(paths.saves, root / "copy", {}, {"save.dat", "save.dat"}, 64, observation));
    const auto changedSource = publishContentSaveMigration(
        paths.saves, root / "changed-source", {}, observation, prepared, 64, [&](ContentSavePublicationPoint point) {
            if (point == ContentSavePublicationPoint::kBeforeCompletion)
                std::ofstream(paths.saves / "save.dat") << "modified";
            return false;
        });
    CHECK(changedSource.state == ContentSavePublicationState::kIncomplete);
    CHECK(std::filesystem::exists(root / "changed-source" / "converted.dat"));
    CHECK(recheckContentSaveCopy(paths.saves, root / "copy", {}, observation, 64));
    CHECK(!std::filesystem::exists(root / "copy"));
}

void testStorageLayout(const std::filesystem::path &tmp) {
    ContentStorageRoots roots{tmp / "data", tmp / "config", tmp / "cache", tmp / "state"};
    ContentManagementPaths management;
    CHECK(!contentManagementPaths(roots, management));
    const std::string target(32, 'a');
    const std::string profile(32, 'b');
    const std::string session(32, 'c');
    ContentWritablePaths saved;
    ContentWritablePaths vanilla;
    ContentWritablePaths temporary;
    ContentWritablePaths other;
    CHECK(!contentWritablePaths(roots, target, profile, "release-1", session, false, saved));
    CHECK(!contentWritablePaths(roots, target, "", "release-1", session, false, vanilla));
    CHECK(!contentWritablePaths(roots, target, profile, "release-1", session, true, temporary));
    CHECK(!contentWritablePaths(roots, target, profile, "release-2", session, false, other));
    CHECK(saved.saves != vanilla.saves);
    CHECK(saved.saves != temporary.saves);
    CHECK(saved.saves != other.saves);
    CHECK(temporary.saves.parent_path() == temporary.session);
    CHECK(contentWritablePaths(roots, target, profile, "../escape", session, false, other));
    CHECK(!std::filesystem::exists(roots.data));
    CHECK(!std::filesystem::exists(roots.config));
}

void testProfileLifecycle(const std::filesystem::path &tmp) {
    const std::string targetId(32, 'a');
    std::filesystem::create_directories(tmp / ("target-" + targetId));
    StoredContentProfile first;
    ContentProfile choices;
    choices.enabledMods = {std::string(32, 'b')};
    choices.nativeMod = choices.enabledMods.front();
    choices.officialContent = {"patch"};
    CHECK(!createStoredContentProfile(tmp, targetId, "First", choices, first));
    StoredContentProfile duplicate;
    CHECK(!duplicateStoredContentProfile(tmp, first, "Copy", duplicate));
    CHECK(first.profileId != duplicate.profileId);
    CHECK(duplicate.choices.enabledMods == choices.enabledMods);
    std::vector<StoredContentProfile> profiles;
    CHECK(!listStoredContentProfiles(tmp, targetId, profiles));
    CHECK(profiles.size() == 2);
    std::vector<StoredModReference> references;
    CHECK(!inspectStoredModReferences(tmp, choices.enabledMods.front(), references));
    CHECK(references.size() == 2);
    CHECK(!inspectStoredModReferences(tmp, std::string(32, 'd'), references));
    CHECK(references.empty());
    auto stale = first;
    first.name = "Renamed";
    CHECK(!writeStoredContentProfile(tmp, first));
    CHECK(!inspectStoredModReferences(tmp, choices.enabledMods.front(), references));
    CHECK(references.size() == 3);
    std::filesystem::path previous;
    CHECK(!contentProfilePath(std::filesystem::absolute(tmp), targetId, first.profileId, previous));
    previous += ".previous";
    const auto savedPrevious = tmp / "saved-profile-previous.ini";
    std::filesystem::copy_file(previous, savedPrevious);
    std::filesystem::resize_file(previous, kProfileIniLimit + 1);
    CHECK(inspectStoredModReferences(tmp, std::string(32, 'd'), references));
    CHECK(references.size() == 3);
    CHECK(std::filesystem::file_size(previous) == kProfileIniLimit + 1);
    std::filesystem::copy_file(savedPrevious, previous, std::filesystem::copy_options::overwrite_existing);
    std::filesystem::remove(savedPrevious);
    CHECK(!inspectStoredModReferences(tmp, choices.enabledMods.front(), references));
    CHECK(references.size() == 3);
    CHECK(duplicateStoredContentProfile(tmp, stale, "Stale", duplicate));
    Config config;
    config.set("game", "content.target_id", targetId);
    CHECK(inspectContentSelection(config, "game", tmp).state == ContentSelectionState::kFirstRun);
    config.set("game", "content.active_profile", "");
    CHECK(inspectContentSelection(config, "game", tmp).state == ContentSelectionState::kExplicitVanilla);
    config.set("game", "content.active_profile", first.profileId);
    const auto temporary = inspectContentSelection(config, "game", tmp, true);
    CHECK(temporary.state == ContentSelectionState::kTemporaryVanilla);
    CHECK(temporary.profile.choices.enabledMods.empty());
    CHECK(temporary.profile.choices.nativeMod.empty());
    CHECK(temporary.profile.choices.officialContent == choices.officialContent);
    CHECK(config.get("game", "content.active_profile") == first.profileId);
    CHECK(inspectContentSelection(config, "game", tmp).state == ContentSelectionState::kSelected);
    config.set("game", "content.active_profile", std::string(32, 'c'));
    CHECK(inspectContentSelection(config, "game", tmp, true).state == ContentSelectionState::kUnavailable);
}

void testStoredProfiles(const std::filesystem::path &tmp) {
    const auto root = std::filesystem::absolute(tmp);
    StoredContentProfile profile{"11111111111111111111111111111111",
                                 "33333333333333333333333333333333",
                                 "Enhanced",
                                 {{"44444444444444444444444444444444"}, {}, {}},
                                 {}};
    std::filesystem::path path;
    CHECK(!contentProfilePath(root, profile.targetId, profile.profileId, path));
    std::filesystem::create_directories(path.parent_path());
    CHECK(!writeStoredContentProfile(root, profile));
    auto collision = profile;
    collision.revision.clear();
    CHECK(writeStoredContentProfile(root, collision));
    StoredContentProfile loaded;
    CHECK(!readStoredContentProfile(root, profile.targetId, profile.profileId, loaded));
    CHECK(loaded.name == "Enhanced" && loaded.choices.enabledMods == profile.choices.enabledMods);
    auto stale = loaded;
    profile.name = "Enhanced Graphics";
    CHECK(!writeStoredContentProfile(root, profile));
    CHECK(!readStoredContentProfile(root, profile.targetId, profile.profileId, loaded));
    CHECK(loaded.name == "Enhanced Graphics" && loaded.profileId == "33333333333333333333333333333333");
    CHECK(!loaded.revision.empty() && loaded.revision != stale.revision);
    stale.name = "Stale edit";
    CHECK(writeStoredContentProfile(root, stale));
    CHECK(
        readStoredContentProfile(root, "22222222222222222222222222222222", "33333333333333333333333333333333", loaded));
    CHECK(loaded.name == "Enhanced Graphics");
    CHECK(contentProfilePath(root, "human-readable", profile.profileId, path));
    CHECK(contentProfilePath(root, "../bad", "33333333333333333333333333333333", path));
    Config config;
    config.set("game", "engine", "test");
    config.set(Config::kGlobalSection, "content.active_profile", "missing");
    CHECK(!readSelectedContentProfile(config, "game", root, loaded));
    CHECK(loaded.profileId.empty());
    config.set("game", "content.target_id", "11111111111111111111111111111111");
    config.set("game", "content.active_profile", "33333333333333333333333333333333");
    CHECK(!readSelectedContentProfile(config, "game", root, loaded));
    CHECK(loaded.name == "Enhanced Graphics");
    config.set("other", "content.target_id", "11111111111111111111111111111111");
    CHECK(readSelectedContentProfile(config, "game", root, loaded));
    config.removeSection("other");
    config.set("game", "content.active_profile", "missing");
    CHECK(readSelectedContentProfile(config, "game", root, loaded));
    CHECK(loaded.name == "Enhanced Graphics");
    config.set("game", "content.active_profile", "");
    CHECK(!readSelectedContentProfile(config, "game", root, loaded) && loaded.profileId.empty());
    config.unset("game", "content.active_profile");
    config.set("game", "content.old.schema", "1");
    CHECK(readSelectedContentProfile(config, "game", root, loaded));
    std::ofstream(path) << "[profile]\nschema=1\ntarget=wrong\nid=profile-1\n";
    CHECK(
        readStoredContentProfile(root, "11111111111111111111111111111111", "33333333333333333333333333333333", loaded));
    CHECK(writeStoredContentProfile(root, profile));
    CHECK(!readStoredContentProfileBackup(root, "11111111111111111111111111111111", "33333333333333333333333333333333",
                                          loaded));
    CHECK(loaded.name == "Enhanced");
    ContentProfileRecovery inspection;
    CHECK(!inspectContentProfileRecovery(root, profile.targetId, profile.profileId, inspection));
    CHECK(inspection.profile().name == "Enhanced");
    std::ofstream(path, std::ios::app) << "; changed after inspection\n";
    CHECK(confirmContentProfileRecovery(inspection, loaded));
    CHECK(!inspectContentProfileRecovery(root, profile.targetId, profile.profileId, inspection));
    CHECK(!confirmContentProfileRecovery(inspection, loaded));
    CHECK(confirmContentProfileRecovery(inspection, loaded));
    CHECK(loaded.name == "Enhanced" && loaded.revision != stale.revision);
    CHECK(writeStoredContentProfile(root, stale));
    CHECK(!readStoredContentProfile(root, "11111111111111111111111111111111", "33333333333333333333333333333333",
                                    loaded));
    CHECK(loaded.name == "Enhanced");
}

void testMigration(const std::filesystem::path &tmp) {
    const auto root = std::filesystem::canonical(tmp);
    const auto main = root / "main.ini";
    Config config;
    CHECK(!config.loadStrict(main, true));
    config.set("game", "engine", "test");
    config.set("game", "unrelated", "preserve");
    CHECK(!storeContentProfile(config, "game", "old", {{"folder.old"}, {"patch"}, "folder.old"}));
    CHECK(!config.saveRecoverable());
    StoredContentProfile migrated;
    const std::string localId = "0123456789abcdef0123456789abcdef";
    const std::map<std::string, std::string> mapping{{"folder.old", localId}};
    CHECK(migrateContentProfile(config, "game", "old", root, "Migrated", mapping, migrated));
    std::string targetId;
    CHECK(!ensureContentTargetIdentity(config, "game", targetId));
    std::filesystem::create_directory(root / ("target-" + targetId));
    CHECK(migrateContentProfile(config, "game", "missing", root, "Missing", mapping, migrated));
    CHECK(migrateContentProfile(config, "game", "old", root, "Migrated", {}, migrated));
    CHECK(!config.has("game", "content.active_profile"));
    const auto beforeActivation = migrated;
    CHECK(migrateContentProfile(config, "game", "old", root, "Migrated", mapping, migrated,
                                [](ConfigSavePoint point) { return point == ConfigSavePoint::kSerialize; }));
    CHECK(migrated.profileId == beforeActivation.profileId);
    CHECK(migrated.revision == beforeActivation.revision);
    CHECK(migrated.name == beforeActivation.name);
    CHECK(!config.has("game", "content.active_profile"));
    CHECK(config.get("game", "content.migration.old.state") == "reserved");
    Config retry;
    CHECK(!retry.loadStrict(main));
    const auto reserved = retry.get("game", "content.migration.old.id");
    CHECK(!reserved.empty());
    CHECK(retry.get("game", "content.migration.old.state") == "reserved");
    CHECK(!retry.has("game", "content.active_profile"));
    const auto operation = inspectContentMigration(retry, "game", "old", root);
    CHECK(operation.state == ContentMigrationState::kProfileReady);
    CHECK(operation.profileId == reserved);
    StoredContentProfile ordinary;
    CHECK(!createStoredContentProfile(root, targetId, "Inactive", {}, ordinary));
    std::vector<ContentProfileInventoryEntry> inventory;
    CHECK(!inspectContentProfileInventory(retry, "game", root, inventory));
    CHECK(inventory.size() == 2);
    const auto stateOf = [&](const std::string &id) {
        for (const auto &entry : inventory)
            if (entry.profile.profileId == id)
                return entry.state;
        return ContentProfileLifecycle::kBlocked;
    };
    CHECK(stateOf(ordinary.profileId) == ContentProfileLifecycle::kInactive);
    CHECK(stateOf(reserved) == ContentProfileLifecycle::kIncompleteMigration);
    StoredContentProfile unfinished;
    CHECK(!readStoredContentProfile(root, targetId, reserved, unfinished));
    StoredContentProfile edited = ordinary;
    CHECK(renameTargetContentProfile(retry, "game", root, unfinished, "Forbidden", edited).error);
    CHECK(duplicateTargetContentProfile(retry, "game", root, unfinished, "Forbidden", edited));
    CHECK(edited.profileId == ordinary.profileId && edited.name == ordinary.name);
    const auto originalOrdinary = ordinary;
    CHECK(renameTargetContentProfile(retry, "game", root, ordinary, "Renamed", edited, [](ConfigSavePoint point) {
              return point == ConfigSavePoint::kSerialize;
          }).error);
    CHECK(edited.revision == ordinary.revision);
    CHECK(!renameTargetContentProfile(retry, "game", root, ordinary, "Renamed", edited).error);
    CHECK(edited.profileId == ordinary.profileId && edited.revision != ordinary.revision);
    CHECK(edited.choices.enabledMods == ordinary.choices.enabledMods);
    ordinary = edited;
    CHECK(renameTargetContentProfile(retry, "game", root, originalOrdinary, "Stale", edited).error);
    CHECK(duplicateTargetContentProfile(retry, "game", root, originalOrdinary, "Stale", edited));
    CHECK(!retry.has("game", "content.active_profile"));
    auto ambiguous = retry;
    ambiguous.set("game", "content.migration.other.id", reserved);
    ambiguous.set("game", "content.migration.other.state", "reserved");
    ambiguous.set("game", "content.migration.other.evidence", operation.evidence);
    CHECK(inspectContentProfileInventory(ambiguous, "game", root, inventory));
    CHECK(inventory.size() == 2);
    CHECK(stateOf(reserved) == ContentProfileLifecycle::kIncompleteMigration);
    CHECK(activateStoredContentProfile(retry, "game", root, reserved, operation.revision));
    CHECK(abandonEmptyContentMigration(retry, "game", root, operation));
    CHECK(!retainContentMigration(retry, "game", root, operation));
    const auto retained = inspectContentMigration(retry, "game", "old", root);
    CHECK(retained.state == ContentMigrationState::kRetained);
    CHECK(retained.profileId == reserved);
    CHECK(retained.revision == operation.revision);
    CHECK(!inspectContentProfileInventory(retry, "game", root, inventory));
    CHECK(stateOf(reserved) == ContentProfileLifecycle::kRetainedMigration);
    CHECK(stateOf(ordinary.profileId) == ContentProfileLifecycle::kInactive);
    CHECK(renameTargetContentProfile(retry, "game", root, unfinished, "Retained", edited).error);
    CHECK(duplicateTargetContentProfile(retry, "game", root, unfinished, "Retained", edited));
    CHECK(migrateContentProfile(retry, "game", "old", root, "Migrated", mapping, migrated));
    CHECK(!reopenContentMigration(retry, "game", root, retained));
    CHECK(inspectContentMigration(retry, "game", "old", root).state == ContentMigrationState::kProfileReady);
    CHECK(migrateContentProfile(retry, "game", "old", root, "Changed", mapping, migrated));
    CHECK(!migrateContentProfile(retry, "game", "old", root, "Migrated", mapping, migrated));
    CHECK(migrated.profileId == reserved);
    config = retry;
    CHECK(inspectContentMigration(config, "game", "old", root).state == ContentMigrationState::kComplete);
    CHECK(!inspectContentProfileInventory(config, "game", root, inventory));
    CHECK(stateOf(reserved) == ContentProfileLifecycle::kSelected);
    CHECK(stateOf(ordinary.profileId) == ContentProfileLifecycle::kInactive);
    auto extra = config;
    const std::string emptyId(32, 'e');
    extra.set("game", "content.migration.empty.id", emptyId);
    extra.set("game", "content.migration.empty.state", "reserved");
    extra.set("game", "content.migration.empty.evidence", operation.evidence);
    CHECK(!inspectContentProfileInventory(extra, "game", root, inventory));
    CHECK(stateOf(emptyId) == ContentProfileLifecycle::kReserved);
    extra.set("game", "content.migration.empty.state", "abandoned");
    CHECK(!inspectContentProfileInventory(extra, "game", root, inventory));
    CHECK(stateOf(emptyId) == ContentProfileLifecycle::kAbandoned);
    const std::string missingId(32, 'f');
    extra.set("game", "content.active_profile", missingId);
    CHECK(!inspectContentProfileInventory(extra, "game", root, inventory));
    CHECK(inventory.size() == 4);
    CHECK(stateOf(missingId) == ContentProfileLifecycle::kBlocked);
    for (const auto &entry : inventory)
        if (entry.profile.profileId == missingId || entry.profile.profileId == emptyId)
            CHECK(!entry.primaryUsable);
    std::filesystem::path damagedPath;
    CHECK(!contentProfilePath(root, targetId, ordinary.profileId, damagedPath));
    std::ofstream(damagedPath) << "invalid profile";
    CHECK(!inspectContentProfileInventory(extra, "game", root, inventory));
    CHECK(stateOf(ordinary.profileId) == ContentProfileLifecycle::kBlocked);
    CHECK(retainContentMigration(config, "game", root, operation));
    CHECK(!migrateContentProfile(config, "game", "old", root, "Migrated", mapping, migrated));
    CHECK(migrated.profileId == reserved);
    CHECK(migrated.choices.enabledMods == std::vector<std::string>{localId});
    CHECK(migrated.choices.nativeMod == localId);
    CHECK(config.get("game", "unrelated") == "preserve");
    CHECK(config.has("game", "content.old.schema"));
    Config restored;
    CHECK(!restored.loadStrict(main));
    StoredContentProfile loaded;
    CHECK(!readSelectedContentProfile(restored, "game", root, loaded));
    CHECK(loaded.profileId == migrated.profileId);
    CHECK(loaded.choices.officialContent == std::vector<std::string>{"patch"});
    Config stale = restored;
    restored.set("game", "unrelated", "newer");
    CHECK(!restored.saveRecoverable());
    const auto previousId = migrated.profileId;
    const auto count = std::distance(std::filesystem::directory_iterator(root / ("target-" + targetId)),
                                     std::filesystem::directory_iterator());
    CHECK(migrateContentProfile(stale, "game", "old", root, "Stale", mapping, migrated));
    CHECK(migrated.profileId == previousId);
    CHECK(count == std::distance(std::filesystem::directory_iterator(root / ("target-" + targetId)),
                                 std::filesystem::directory_iterator()));
    CHECK(!restored.loadStrict(main));
    CHECK(restored.get("game", "unrelated") == "newer");
    CHECK(renameTargetContentProfile(stale, "game", root, migrated, "Stale main", edited).error);
    CHECK(!renameTargetContentProfile(restored, "game", root, migrated, "Selected rename", edited).error);
    CHECK(edited.profileId == migrated.profileId);
    CHECK(restored.get("game", "content.active_profile") == migrated.profileId);
    StoredContentProfile copied;
    CHECK(!duplicateTargetContentProfile(restored, "game", root, edited, "Selected copy", copied));
    CHECK(copied.profileId != edited.profileId);
    CHECK(copied.choices.enabledMods == edited.choices.enabledMods);
    CHECK(restored.get("game", "content.active_profile") == migrated.profileId);
    CHECK(!migrateContentProfile(restored, "game", "old", root, "Migrated", mapping, migrated));
    CHECK(migrated.name == "Selected rename");
    Config duplicateOwner = restored;
    duplicateOwner.set("game", "content.migration.second.id", reserved);
    duplicateOwner.set("game", "content.migration.second.state", "complete");
    duplicateOwner.set("game", "content.migration.second.evidence", operation.evidence);
    CHECK(readSelectedContentProfile(duplicateOwner, "game", root, loaded));
}

void testResolution() {
    OfficialContent patch;
    patch.id = "patch";
    patch.sourceRelease = "1.0";
    patch.resultRelease = "1.2";
    OfficialContent expansion;
    expansion.id = "expansion";
    expansion.kind = ContentKind::kOfficialExpansion;
    expansion.sourceRelease = "1.2";
    expansion.resultRelease = "exp";
    expansion.required = {"patch"};
    ModInfo first;
    first.id = "first";
    first.kind = ContentKind::kNativeMod;
    first.conflicts = {"second"};
    ModInfo second;
    second.id = "second";
    second.kind = ContentKind::kNativeMod;
    ModInfo overlay;
    overlay.id = "overlay";
    const std::vector<OfficialContent> official{patch, expansion};
    const std::vector<ModInfo> mods{first, second, overlay};
    ContentProfile profile{{"first", "second", "overlay"}, {"patch", "expansion"}, "first"};
    profile.resourceChoices = {{"maps/a.map", "overlay"}, {"b.wav", ""}};
    ContentLaunchPlan plan;
    CHECK(!plan.valid());
    CHECK(!resolveContent(profile, official, mods, "1.0", "test", "game", plan));
    CHECK(plan.valid() && plan.resourceChoices() == profile.resourceChoices);
    // A choice of a mod the profile doesn't enable is refused.
    auto unenabled = profile;
    unenabled.resourceChoices = {{"c", "missing"}};
    ContentLaunchPlan refused;
    CHECK(resolveContent(unenabled, official, mods, "1.0", "test", "game", refused) && !refused.valid());
    profile.resourceChoices.clear();
    auto invalidOfficial = official;
    invalidOfficial[0].deletions = {"../escape"};
    CHECK(resolveContent(profile, invalidOfficial, mods, "1.0", "test", "game", plan));
    invalidOfficial[0].deletions = {"DATA/A", "data/a"};
    CHECK(resolveContent(profile, invalidOfficial, mods, "1.0", "test", "game", plan));
    // Renames happen together, so one onto a name twice, or of a name the
    // layer also deletes, has no one meaning.
    invalidOfficial = official;
    invalidOfficial[0].deletions = {"maps/"};
    invalidOfficial[0].renames = {{"a.bsp", "b.bsp"}, {"b.bsp", "a.bsp"}};
    invalidOfficial[0].executables = {{"game", "game.exe"}};
    CHECK(!validateOfficialChanges(invalidOfficial[0]));
    for (const auto &renames : std::vector<std::map<std::string, std::string>>{{{"a.bsp", "c.bsp"}, {"b.bsp", "C.BSP"}},
                                                                               {{"a.bsp", "A.BSP"}},
                                                                               {{"maps/a.bsp", "a.bsp"}},
                                                                               {{"a.bsp", "Maps/a.bsp"}},
                                                                               {{"a.bsp", "../a.bsp"}},
                                                                               {{"../a.bsp", "a.bsp"}}}) {
        invalidOfficial[0].renames = renames;
        CHECK(validateOfficialChanges(invalidOfficial[0]));
        CHECK(resolveContent(profile, invalidOfficial, mods, "1.0", "test", "game", plan));
    }
    invalidOfficial[0].renames.clear();
    invalidOfficial[0].executables = {{"bad role", "game.exe"}};
    CHECK(validateOfficialChanges(invalidOfficial[0]));
    invalidOfficial[0].executables = {{"game", "../game.exe"}};
    CHECK(validateOfficialChanges(invalidOfficial[0]));
    invalidOfficial = official;
    invalidOfficial[0].conflicts = {"bad/id"};
    CHECK(resolveContent(profile, invalidOfficial, mods, "1.0", "test", "game", plan));
    CHECK(plan.nativeMod() == "first");
    CHECK(plan.effectiveRelease() == "exp" && plan.availableNativeMods().size() == 2);
    CHECK(plan.mountedMods().size() == 2 && plan.nativeMod() == "first");
    CHECK(plan.allowsNative("first"));
    CHECK(plan.allowsNative("second"));
    CHECK(plan.allowsNative(""));
    CHECK(!plan.allowsNative("overlay"));
    CHECK(!plan.allowsNative("missing"));
    ContentLaunchPlan restart;
    CHECK(!resolveNativeSelection(plan, profile, official, mods, "1.0", "test", "game", "second", restart));
    CHECK(restart.nativeMod() == "second" && profile.nativeMod == "first");
    CHECK(resolveNativeSelection(plan, profile, official, mods, "1.0", "test", "game", "missing", restart));
    CHECK(restart.nativeMod() == "second");
    auto changedProfile = profile;
    changedProfile.enabledMods.pop_back();
    CHECK(resolveNativeSelection(plan, changedProfile, official, mods, "1.0", "test", "game", "", restart));
    changedProfile = profile;
    changedProfile.enabledMods = {"first", "overlay", "second"};
    CHECK(resolveNativeSelection(plan, changedProfile, official, mods, "1.0", "test", "game", "second", restart));
    auto changedMods = mods;
    changedMods[1].folder = "replacement";
    CHECK(resolveNativeSelection(plan, profile, official, changedMods, "1.0", "test", "game", "second", restart));
    auto changedOfficial = official;
    changedOfficial[0].deletions.insert("obsolete");
    CHECK(resolveNativeSelection(plan, profile, changedOfficial, mods, "1.0", "test", "game", "second", restart));
    CHECK(resolveNativeSelection(plan, profile, official, mods, "1.0", "test", "other", "second", restart));
    CHECK(restart.nativeMod() == "second");
    CHECK(!resolveNativeSelection(plan, profile, official, mods, "1.0", "test", "game", "", restart));
    CHECK(restart.nativeMod().empty() && restart.mountedMods().size() == 1);
    ContentLaunchPlan frozenRestart;
    CHECK(selectNativeContent(ContentLaunchPlan{}, "", frozenRestart));
    CHECK(!frozenRestart.valid());
    CHECK(!selectNativeContent(plan, "second", frozenRestart));
    CHECK(frozenRestart.nativeMod() == "second");
    CHECK(frozenRestart.enabledMods() == plan.enabledMods());
    CHECK(frozenRestart.officialContent() == plan.officialContent());
    CHECK(selectNativeContent(frozenRestart, "missing", frozenRestart));
    CHECK(frozenRestart.nativeMod() == "second");
    CHECK(!selectNativeContent(frozenRestart, "", frozenRestart));
    CHECK(frozenRestart.nativeMod().empty());
    CHECK(frozenRestart.mountedMods().size() == 1);
    // An overlay requiring the selected native mod prevents deactivation.
    auto dependent = mods;
    dependent.back().required = {"first"};
    ContentLaunchPlan dependentPlan;
    CHECK(!resolveContent(profile, official, dependent, "1.0", "test", "game", dependentPlan));
    CHECK(!dependentPlan.allowsNative(""));
    CHECK(!dependentPlan.allowsNative("second"));
    CHECK(dependentPlan.nativeEligibilityFailures().count("") == 1);
    CHECK(dependentPlan.nativeEligibilityFailures().count("second") == 1);
    CHECK(selectNativeContent(dependentPlan, "", dependentPlan));
    CHECK(dependentPlan.nativeMod() == "first");
    auto incompatible = mods;
    incompatible[1].releases = {"unavailable"};
    ContentLaunchPlan independent;
    CHECK(!resolveContent(profile, official, incompatible, "1.0", "test", "game", independent));
    CHECK(independent.enabledMods().size() == 3);
    CHECK(independent.availableNativeMods().size() == 1);
    CHECK(!independent.allowsNative("second"));
    CHECK(independent.allowsNative(""));
    CHECK(independent.nativeEligibilityFailures().count("second") == 1);
    CHECK(selectNativeContent(independent, "second", independent));
    CHECK(independent.nativeMod() == "first");
    const auto snapshot = plan;
    profile.nativeMod = "second";
    CHECK(!resolveContent(profile, official, mods, "1.0", "test", "game", plan));
    CHECK(plan.nativeMod() == "second" && plan.mountedMods().size() == 2);
    CHECK(snapshot.nativeMod() == "first");
    profile.nativeMod = "overlay";
    CHECK(resolveContent(profile, official, mods, "1.0", "test", "game", plan));
    CHECK(plan.nativeMod() == "second");
    profile.nativeMod.clear();
    profile.officialContent = {"expansion"};
    CHECK(resolveContent(profile, official, mods, "1.0", "test", "game", plan));
    profile.officialContent.clear();
    CHECK(!resolveContent(profile, official, mods, "1.0", "test", "game", plan));
    CHECK(plan.effectiveRelease() == "1.0" && plan.mountedMods().size() == 1);
    auto restricted = mods;
    restricted.back().releases = {"exp"};
    CHECK(resolveContent(profile, official, restricted, "1.0", "test", "game", plan));
    profile.officialContent = {"patch", "expansion"};
    CHECK(!resolveContent(profile, official, restricted, "1.0", "test", "game", plan));
    profile.enabledMods = {"overlay"};
    profile.nativeMod = "first";
    CHECK(resolveContent(profile, official, mods, "1.0", "test", "game", plan));
}

void testStructuredCompatibility(const std::filesystem::path &) {
    EffectiveGameCompatibility effective{"engine", "game", {"release", "standard", "en", {"base"}}, {"render"}};
    ContentCompatibilityRequirements requirements;
    requirements.engine = "engine";
    requirements.game = "game";
    requirements.releases = {"release", "other"};
    requirements.editions = {"standard"};
    requirements.languages = {"en"};
    requirements.components = {"base"};
    requirements.capabilities = {"render"};
    std::vector<ContentCompatibilityDiagnostic> diagnostics;
    CHECK(!inspectContentCompatibility(effective, requirements, diagnostics));
    CHECK(diagnostics.empty());
    requirements.engine = "other";
    requirements.game = "other";
    requirements.releases = {"other"};
    requirements.editions = {"deluxe"};
    requirements.languages = {"fr"};
    requirements.components.push_back("expansion");
    requirements.capabilities.push_back("audio");
    CHECK(!inspectContentCompatibility(effective, requirements, diagnostics));
    CHECK(diagnostics.size() == 7);
    const auto previous = diagnostics;
    requirements.capabilities.push_back("audio");
    CHECK(inspectContentCompatibility(effective, requirements, diagnostics));
    CHECK(diagnostics == previous);
    requirements = {};
    CHECK(!inspectContentCompatibility(effective, requirements, diagnostics));
    CHECK(diagnostics.empty());
    ModInfo mod;
    mod.editions = {"standard"};
    mod.languages = {"en"};
    mod.components = {"base"};
    mod.capabilities = {"render"};
    CHECK(!inspectModCompatibility(effective, mod, diagnostics));
    CHECK(diagnostics.empty());
    mod.capabilities = {"missing"};
    CHECK(!inspectModCompatibility(effective, mod, diagnostics));
    CHECK(diagnostics.size() == 1);
    ContentProfile profile;
    mod.id = "example";
    profile.enabledMods = {mod.id};
    ContentLaunchPlan plan;
    CHECK(resolveContent(profile, {}, {mod}, "release", "engine", "game", plan));
    mod.capabilities = {"render"};
    mod.editions = {"deluxe"};
    ModCompatibilityReview review;
    CHECK(!prepareModCompatibilityReview(effective, mod, review));
    CHECK(!acceptModCompatibilityReview(effective, mod, review));
    auto changedMod = mod;
    changedMod.version = "2";
    CHECK(acceptModCompatibilityReview(effective, changedMod, review));
    auto changedEffective = effective;
    changedEffective.release.id = "other";
    CHECK(acceptModCompatibilityReview(changedEffective, mod, review));
    auto incomplete = review;
    incomplete.diagnostics.clear();
    CHECK(acceptModCompatibilityReview(effective, mod, incomplete));
    mod.capabilities = {"missing"};
    CHECK(!prepareModCompatibilityReview(effective, mod, review));
    CHECK(acceptModCompatibilityReview(effective, mod, review));
    RegisteredGroupReview group;
    CHECK(!prepareRegisteredGroupReview(effective, {}, {}, group));
    CHECK(!acceptRegisteredGroupReview(effective, {}, {}, {}, group));
    CHECK(acceptRegisteredGroupReview(effective, {}, {}, {"unexpected"}, group));
    auto alteredGroup = group;
    alteredGroup.advice.softConflicts.push_back({"a", "b", "package"});
    CHECK(acceptRegisteredGroupReview(effective, {}, {}, {}, alteredGroup));
    CHECK(acceptRegisteredGroupReview(changedEffective, {}, {}, {}, group));
    effective.release.language.clear();
    requirements.languages = {"en"};
    CHECK(!inspectContentCompatibility(effective, requirements, diagnostics));
    CHECK(diagnostics.size() == 1);
}

void testOfficialGraph(const std::filesystem::path &) {
    OfficialReleaseGraph graph;
    graph.releases = {{"base", "", "", {}},
                      {"patch", "", "", {}},
                      {"final", "", "", {}},
                      {"branch", "", "", {}},
                      {"isolated", "", "", {}}};
    OfficialContent first;
    first.id = "first";
    first.sourceRelease = "base";
    first.resultRelease = "patch";
    auto second = first;
    second.id = "second";
    second.sourceRelease = "patch";
    second.resultRelease = "final";
    auto cumulative = first;
    cumulative.id = "cumulative";
    cumulative.resultRelease = "final";
    auto branch = first;
    branch.id = "branch";
    branch.resultRelease = "branch";
    graph.transitions = {first, second, cumulative, branch};
    CHECK(!validateOfficialReleaseGraph(graph));
    std::vector<std::string> reachable;
    CHECK(!reachableOfficialReleases(graph, "base", reachable));
    CHECK((reachable == std::vector<std::string>{"base", "branch", "final", "patch"}));
    const auto previous = reachable;
    CHECK(reachableOfficialReleases(graph, "missing", reachable));
    CHECK(reachable == previous);
    std::vector<OfficialContent> configuration;
    CHECK(!reconstructOfficialRelease(graph, "base", "final", {"first", "second", "cumulative"}, configuration));
    CHECK(configuration == std::vector<OfficialContent>{cumulative});
    CHECK(!reconstructOfficialRelease(graph, "base", "final", {"first", "second"}, configuration));
    CHECK((configuration == std::vector<OfficialContent>{first, second}));
    const auto saved = configuration;
    CHECK(reconstructOfficialRelease(graph, "base", "final", {"second"}, configuration));
    CHECK(configuration == saved);
    CHECK(reconstructOfficialRelease(graph, "base", "isolated", {"first"}, configuration));
    CHECK(configuration == saved);
    // A layer whose own changes can't be made is no part of a graph.
    auto badChanges = graph;
    badChanges.transitions[0].renames = {{"a.bsp", "a.bsp"}};
    CHECK(validateOfficialReleaseGraph(badChanges));
    graph.transitions[1].required = {"first"};
    graph.transitions[0].conflicts = {"second"};
    CHECK(reconstructOfficialRelease(graph, "base", "final", {"first", "second"}, configuration));
    CHECK(!reconstructOfficialRelease(graph, "base", "final", {"first", "second", "cumulative"}, configuration));
    CHECK(configuration == std::vector<OfficialContent>{cumulative});
    CHECK(!reconstructOfficialRelease(graph, "base", "base", {}, configuration));
    CHECK(configuration.empty());
    std::vector<OfficialReleaseConfiguration> configurations;
    CHECK(!enumerateOfficialConfigurations(graph, "base", {"first", "second", "branch"}, configurations));
    CHECK(configurations.size() == 3);
    if (configurations.size() == 3) {
        CHECK(configurations[0].release.id == "base");
        CHECK(configurations[0].layers.empty());
        CHECK(configurations[1].release.id == "branch");
        CHECK(configurations[2].release.id == "patch");
    }
    const auto previousConfigurations = configurations;
    CHECK(enumerateOfficialConfigurations(graph, "base", {"unknown"}, configurations));
    CHECK(configurations == previousConfigurations);
    CHECK(!enumerateOfficialConfigurations(graph, "base", {"cumulative"}, configurations));
    CHECK(configurations.size() == 2);
    if (configurations.size() == 2) {
        CHECK(configurations[1].release.id == "final");
        CHECK(configurations[1].layers == std::vector<OfficialContent>{cumulative});
    }
    OfficialInstallationEvidence evidence;
    evidence.baseRelease = "base";
    evidence.installationToken = "installation-a";
    evidence.layerTokens = {{"cumulative", "layer-a"}};
    OfficialConfigurationProposal proposal;
    CHECK(!proposeOfficialConfiguration(graph, evidence, "final", proposal));
    CHECK(!recheckOfficialConfiguration(graph, evidence, proposal));
    auto changed = evidence;
    changed.layerTokens["cumulative"] = "layer-b";
    CHECK(recheckOfficialConfiguration(graph, changed, proposal));
    changed = evidence;
    changed.installationToken = "installation-b";
    CHECK(recheckOfficialConfiguration(graph, changed, proposal));
    changed = evidence;
    changed.layerTokens["cumulative"].clear();
    CHECK(proposeOfficialConfiguration(graph, changed, "final", proposal));
    CHECK(proposal.evidence == evidence);
    auto changedGraph = graph;
    changedGraph.transitions[2].folder = "different";
    CHECK(recheckOfficialConfiguration(changedGraph, evidence, proposal));
    CHECK(!recheckOfficialConfiguration(graph, evidence, proposal));
    ContentProfile choice;
    choice.officialContent = {"cumulative"};
    CHECK(!validateOfficialConfigurationChoice(graph, evidence, proposal, choice));
    choice.officialContent = {"first", "second"};
    CHECK(validateOfficialConfigurationChoice(graph, evidence, proposal, choice));
    choice.officialContent.clear();
    CHECK(validateOfficialConfigurationChoice(graph, evidence, proposal, choice));
    choice.officialContent = {"cumulative"};
    CHECK(validateOfficialConfigurationChoice(graph, changed, proposal, choice));
    ContentLaunchPlan officialPlan;
    CHECK(!resolveProposedContent(choice, graph, evidence, proposal, {}, "test", "game", officialPlan));
    CHECK(officialPlan.effectiveRelease() == "final");
    CHECK(officialPlan.officialContent() == proposal.configuration.layers);
    CHECK(resolveProposedContent(choice, graph, changed, proposal, {}, "test", "game", officialPlan));
    CHECK(officialPlan.effectiveRelease() == "final");
    choice.officialContent.clear();
    CHECK(resolveProposedContent(choice, graph, evidence, proposal, {}, "test", "game", officialPlan));
    CHECK(officialPlan.effectiveRelease() == "final");
    auto cycle = first;
    cycle.id = "cycle";
    cycle.sourceRelease = "final";
    cycle.resultRelease = "base";
    graph.transitions.push_back(cycle);
    CHECK(reachableOfficialReleases(graph, "base", reachable));
    CHECK(reachable == previous);
}

} // namespace

// Per-resource choices in a profile's own file (P6.1): kept, refused when
// damaged, and named as a required feature so a Reluva without them
// refuses the profile.
void testResourceChoiceFile(const std::filesystem::path &tmp) {
    const auto root = std::filesystem::absolute(tmp);
    const std::string mod(32, 'c');
    StoredContentProfile profile{std::string(32, 'a'), std::string(32, 'b'), "Chosen", {}, {}};
    profile.choices.enabledMods = {mod};
    profile.choices.resourceChoices = {{"maps/a.map", mod}, {"sound/b.wav", ""}};
    std::filesystem::path path;
    CHECK(!contentProfilePath(root, profile.targetId, profile.profileId, path));
    std::filesystem::create_directories(path.parent_path());
    CHECK(!writeStoredContentProfile(root, profile));
    StoredContentProfile read;
    CHECK(!readStoredContentProfile(root, profile.targetId, profile.profileId, read));
    CHECK(read.choices == profile.choices);
    Config file;
    CHECK(!file.loadStrict(path, false, kProfileIniLimit, IniValueEncoding::kManaged));
    CHECK(file.get("resources", "required_features") == "resource-choices");
    CHECK(file.get("resources", "1") == mod + ":maps/a.map" && file.get("resources", "2") == "release:sound/b.wav");
    // As a Reluva without choices reads it.
    CHECK(file.checkRequiredFeatures());

    // Damaged choices refuse the profile rather than play without them.
    std::string original;
    {
        std::ifstream in(path, std::ios::binary);
        original.assign(std::istreambuf_iterator<char>(in), {});
    }
    // The file with the line for `key` in [resources] set to `value`, or
    // taken out when empty.
    const auto damaged = [&](const std::string &key, const std::string &value) {
        std::string text = original;
        const auto section = text.find("[resources]");
        CHECK(section != std::string::npos);
        auto line = text.find("\n" + key + "=", section);
        if (line == std::string::npos)
            line = text.find("\n" + key + " =", section);
        const std::string replacement = value.empty() ? "" : "\n" + key + "=" + value;
        if (line == std::string::npos)
            text.insert(text.find('\n', section), replacement);
        else
            text.replace(line, text.find('\n', line + 1) - line, replacement);
        std::ofstream(path, std::ios::binary | std::ios::trunc) << text;
        StoredContentProfile out;
        return bool(readStoredContentProfile(root, profile.targetId, profile.profileId, out));
    };
    CHECK(damaged("required_features", "resource-choices,other"));
    CHECK(damaged("required_features", ""));
    CHECK(damaged("2", "release"));
    CHECK(damaged("2", "nobody:sound/b.wav"));
    CHECK(damaged("2", std::string(32, 'd') + ":sound/b.wav"));
    CHECK(damaged("2", mod + ":MAPS/A.MAP"));
    CHECK(damaged("2", mod + ":maps/a.map"));
    CHECK(damaged("2", "release:../b.wav"));
    CHECK(damaged("4", "release:c.wav"));
    CHECK(!damaged("2", "release:c.wav"));
    std::ofstream(path, std::ios::binary | std::ios::trunc) << original;

    // Choices of a mod not enabled, or of a name not normalized, aren't saved.
    CHECK(!readStoredContentProfile(root, profile.targetId, profile.profileId, read));
    read.choices.resourceChoices = {{"x", std::string(32, 'd')}};
    CHECK(writeStoredContentProfile(root, read));
    read.choices.resourceChoices = {{"Maps/A.map", mod}};
    CHECK(writeStoredContentProfile(root, read));
    read.choices.resourceChoices = {{"reluva.mod.ini", ""}};
    CHECK(writeStoredContentProfile(root, read));
    // Nor in the old embedded keys, which can't hold them.
    Config main;
    main.set("Game", "engine", "e");
    CHECK(storeContentProfile(main, "Game", "p1", profile.choices));
    // Clearing them leaves no section behind.
    read.choices.resourceChoices.clear();
    CHECK(!writeStoredContentProfile(root, read));
    Config cleared;
    CHECK(!cleared.loadStrict(path, false, kProfileIniLimit, IniValueEncoding::kManaged));
    CHECK(!cleared.hasSection("resources"));
}

static const reluva::test::Suite
    kSuite("common.unit.content_profile",
           {
               {"profile persistence", testProfiles},
               {"resource choice file", testResourceChoiceFile},
               {"atomic profile persistence", testAtomic},
               {"dedicated profile persistence", testStoredProfiles},
               {"profile lifecycle", testProfileLifecycle},
               {"content storage layout", testStorageLayout},
               {"content storage boundary", testStorageBoundary},
               {"content storage preparation", testStoragePreparation},
               {"content storage retention", testStorageRetention},
               {"checked profile activation", testCheckedProfileActivation},
               {"explicit embedded profile migration", testMigration},
               {"strict managed INI", testStrictConfig},
               {"managed value encoding", testManagedEncoding},
               {"managed file limits", testManagedLimits},
               {"interrupted save transaction", testSaveTransaction},
               {"malformed transaction generations", testMalformedTransactionGenerations},
               {"transaction directory replacement", testTransactionDirectoryReplacement},
               {"exact configuration snapshot", testExactSnapshot},
               {"configuration save checkpoint failures", testSaveFaults},
               {"per-generation configuration failures", testGenerationFaults},
               {"configuration generation identities", testGenerationIdentity},
               {"recovery primary preservation", testRecoveryPreservation},
               {"exceptional configuration recovery", testExceptionalRecovery},
               {"detailed recovery outcomes", testDetailedRecovery},
               {"partial writes and preservation failures", testPartialWritesAndPreservation},
               {"process interruption and writer lock release", testProcessInterruption},
               {"explicit orphan stage preservation", testStageRecovery},
               {"stage preserve faults", testStageRecoveryFailures},
               {"stage preserve exit", testStageRecoveryInterruption},
               {"receipt-only evidence remains non-destructive", testReceiptOnlyEvidence},
               {"changed receipt permissions retain evidence", testReceiptPermissionMutation},
               {"bounded recovery directory inventory", testRecoveryDirectoryInventory},
               {"writer lock entry replacement", testLockEntryReplacement},
               {"quarantine destination verification", testQuarantineDestinationVerification},
               {"cross-generation publication recheck", testCrossGenerationPublication},
               {"recovery security boundaries", testRecoverySecurityBoundaries},
               {"published security boundary", testPublishedSecurityBoundary},
               {"extended metadata refusal", testExtendedMetadataRefusal},
               {"Windows managed access security", testWindowsManagedAccessSecurity},
               {"managed save of a plain file", testManagedSaveOfPlainFile},
               {"persistence audit regressions", testPersistenceAudit},
               {"unexpected transaction changes", testUnexpectedTransactionChanges},
               {"late publication destination changes", testLatePublicationChanges},
               {"snapshot directory replacement", testSnapshotDirectoryReplacement},
               {"unified domain revision", testUnifiedDomainRevision},
               {"recovery limits and late quarantine", testRecoveryLimitsAndLateQuarantine},
               {"oversized previous generation", testOversizedPreviousGeneration},
               {"managed write interface isolation", testManagedWriteInterfaces},
               {"recovery domain validation", testRecoveryDomainValidation},
               {"managed POSIX permissions", testManagedPermissions},
               {"prepared file ownership", testPreparationOwnership},
               {"profile domain quarantine and outcomes", testProfileDomainRecovery},
               {"recoverable managed INI", testRecovery},
               {"structured compatibility", testStructuredCompatibility},
               {"official release graph", testOfficialGraph},
               {"official and native selection", [](const std::filesystem::path &) { testResolution(); }},
           });
