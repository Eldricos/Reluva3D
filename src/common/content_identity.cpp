// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_identity.h"

#include "common/config.h"
#include "common/content_names.h"
#include "common/content_path_checks.h"
#include "common/crypto.h"

#include <algorithm>
#include <set>
#include <map>
#include <utility>

#if !defined(_WIN32)
#include <sys/stat.h>
#endif

namespace reluva {

namespace {

Error folderPath(const std::filesystem::path &folder, std::filesystem::path &out) {
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(folder, ec);
    if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(folder, status))
        return Error::fail("Invalid local mod folder");
    auto path = std::filesystem::canonical(folder, ec);
    if (ec || path == path.root_path())
        return Error::fail("Cannot resolve local mod folder");
    out = std::move(path);
    return Error::success();
}

std::string pathText(const std::filesystem::path &path) {
    const auto text = path.generic_u8string();
    return std::string(text.begin(), text.end());
}

constexpr size_t kMaxAssociatedGames = 256;

bool validRecord(const LocalModRecord &record) {
    if (record.associatedGames.size() > kMaxAssociatedGames || !validContentIds(record.associatedGames) ||
        std::find(record.associatedGames.begin(), record.associatedGames.end(), record.game) !=
            record.associatedGames.end())
        return false;
    if (!validLocalContentId(record.id) || !validContentId(record.game) ||
        (!record.packageId.empty() && !validContentId(record.packageId)) || !record.folder.is_absolute() ||
        record.folder == record.folder.root_path())
        return false;
    for (const auto &part : record.folder.relative_path())
        if (part == "." || part == "..")
            return false;
    const auto text = pathText(record.folder);
    return text.find_first_of("\r\n") == std::string::npos && text.find('\0') == std::string::npos;
}

using PhysicalFolderKey = std::pair<uint64_t, uint64_t>;

LocalModFolderState observeFolder(const std::filesystem::path &path, PhysicalFolderKey &key) {
    std::error_code ec;
    auto ancestor = path.root_path();
    for (const auto &part : path.relative_path()) {
        ancestor /= part;
        const auto ancestorStatus = std::filesystem::symlink_status(ancestor, ec);
        if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(ancestorStatus)))
            return LocalModFolderState::kMissing;
        if (ec)
            return LocalModFolderState::kUnknown;
        if (!std::filesystem::is_directory(ancestorStatus) || !plainContentEntry(ancestor, ancestorStatus))
            return LocalModFolderState::kUnsafe;
    }
    const auto status = std::filesystem::symlink_status(path, ec);
    if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status)))
        return LocalModFolderState::kMissing;
    if (ec)
        return LocalModFolderState::kUnknown;
    if (!std::filesystem::is_directory(status) || !plainContentEntry(path, status))
        return LocalModFolderState::kUnsafe;
#if defined(_WIN32)
    const HANDLE handle =
        CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                    OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (handle == INVALID_HANDLE_VALUE)
        return LocalModFolderState::kUnknown;
    BY_HANDLE_FILE_INFORMATION info{};
    const bool ok = GetFileInformationByHandle(handle, &info) != 0;
    CloseHandle(handle);
    if (!ok)
        return LocalModFolderState::kUnknown;
    if (!(info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
        return LocalModFolderState::kUnsafe;
    const uint64_t index = (static_cast<uint64_t>(info.nFileIndexHigh) << 32) | info.nFileIndexLow;
    if (index == 0)
        return LocalModFolderState::kUnknown;
    key = {info.dwVolumeSerialNumber, index};
#else
    struct stat info {};
    if (::lstat(path.c_str(), &info) != 0)
        return LocalModFolderState::kUnknown;
    if (!S_ISDIR(info.st_mode))
        return LocalModFolderState::kUnsafe;
    if (info.st_ino == 0)
        return LocalModFolderState::kUnknown;
    key = {static_cast<uint64_t>(info.st_dev), static_cast<uint64_t>(info.st_ino)};
#endif
    return LocalModFolderState::kAvailable;
}

Error occupied(const std::vector<LocalModRecord> &records, const std::filesystem::path &folder, std::string_view except,
               const LocalModRecord *&out) {
    out = nullptr;
    for (const auto &record : records) {
        if (record.id == except)
            continue;
        bool match = record.folder == folder;
        if (!match) {
            std::error_code ec;
            const auto status = std::filesystem::symlink_status(record.folder, ec);
            if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status)))
                continue;
            if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(record.folder, status))
                return Error::fail("Cannot verify registered mod folder");
            match = std::filesystem::equivalent(record.folder, folder, ec);
            if (ec)
                return Error::fail("Cannot compare registered mod folders");
        }
        if (match) {
            if (out)
                return Error::fail("Ambiguous registered mod folder");
            out = &record;
        }
    }
    return Error::success();
}

} // namespace

bool LocalModRecord::associatedWith(std::string_view gameId) const {
    return game == gameId || std::find(associatedGames.begin(), associatedGames.end(), gameId) != associatedGames.end();
}

Error newContentIdentity(std::string &out) {
    constexpr char kHex[] = "0123456789abcdef";
    try {
        const auto bytes = crypto::randomKey();
        std::string id;
        for (size_t i = 0; i < 16; ++i) {
            id += kHex[bytes[i] >> 4];
            id += kHex[bytes[i] & 15];
        }
        out = std::move(id);
    } catch (const std::exception &) {
        return Error::fail("Cannot allocate random content identity");
    }
    return Error::success();
}

Error allocateContentIdentity(std::string &out, const std::function<Error(std::string_view, bool &)> &occupied,
                              const std::function<Error(std::string &)> &generate) {
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        std::string candidate;
        if (Error e = generate ? generate(candidate) : newContentIdentity(candidate))
            return e;
        if (!validLocalContentId(candidate))
            return Error::fail("Invalid generated content identity");
        bool exists = false;
        if (Error e = occupied(candidate, exists))
            return e;
        if (!exists) {
            out = std::move(candidate);
            return Error::success();
        }
    }
    return Error::fail("Content identity collision limit reached");
}

Error ensureContentTargetIdentity(Config &config, const std::string &target, std::string &out) {
    if (target.empty() || target == Config::kGlobalSection || Config::isEngineSection(target) ||
        !config.hasSection(target))
        return Error::fail("Invalid content target");
    std::set<std::string> used;
    for (const auto &name : config.targets()) {
        if (!config.has(name, "content.target_id"))
            continue;
        const auto id = config.get(name, "content.target_id");
        if (!validLocalContentId(id) || !used.insert(id).second)
            return Error::fail("Invalid or duplicate target identity");
    }
    auto id = config.get(target, "content.target_id");
    if (id.empty()) {
        if (Error e = allocateContentIdentity(id, [&](std::string_view candidate, bool &exists) {
                exists = used.contains(std::string(candidate));
                return Error::success();
            }))
            return e;
        config.set(target, "content.target_id", id);
    }
    out = std::move(id);
    return Error::success();
}

namespace {

Error decodeRegistry(const Config &config, std::vector<LocalModRecord> &records) {
    std::set<std::filesystem::path> folders;
    std::map<PhysicalFolderKey, std::string> physical;
    std::vector<std::filesystem::path> unresolved;
    if (config.loadedFile()) {
        if (Error e = config.checkRequiredFeatures())
            return e;
        const auto schema = config.get("registry", "schema");
        if ((schema != "1" && schema != "2") ||
            (config.has("registry", "revision") && !validLocalContentId(config.get("registry", "revision"))))
            return Error::fail("Unsupported or damaged local mod registry");
        for (const auto &section : config.sections()) {
            if (section == "registry")
                continue;
            if (!section.starts_with("mod:") || !config.has(section, "package"))
                return Error::fail("Invalid local registry section");
            LocalModRecord record;
            record.id = section.substr(4);
            record.game = config.get(section, "game");
            record.packageId = config.get(section, "package");
            if (schema == "2") {
                if (!config.has(section, "associated_games"))
                    return Error::fail("Missing registry game associations");
                const auto encoded = config.get(section, "associated_games");
                std::string_view remaining(encoded);
                while (!remaining.empty()) {
                    const auto end = remaining.find(',');
                    const auto item = remaining.substr(0, end);
                    if (!validContentId(item) || record.associatedGames.size() == kMaxAssociatedGames)
                        return Error::fail("Invalid registry game association");
                    record.associatedGames.emplace_back(item);
                    if (end == std::string_view::npos)
                        break;
                    remaining.remove_prefix(end + 1);
                    if (remaining.empty())
                        return Error::fail("Invalid registry game association");
                }
            }
            record.metadata.displayName = config.get(section, "last_display_name");
            record.metadata.version = config.get(section, "last_version");
            record.metadata.folderName = config.get(section, "last_folder_name");
            record.metadata.nativeName = config.get(section, "last_native_name");
            try {
                const auto folder = config.get(section, "folder");
                record.folder = std::filesystem::path(std::u8string(folder.begin(), folder.end()));
            } catch (const std::filesystem::filesystem_error &) {
                return Error::fail("Invalid local registry folder encoding");
            }
            if (!validRecord(record) || !folders.insert(record.folder).second)
                return Error::fail("Invalid or duplicate local registry record");
            PhysicalFolderKey key{};
            const auto state = observeFolder(record.folder, key);
            if (state == LocalModFolderState::kAvailable) {
                if (!physical.emplace(key, record.id).second)
                    return Error::fail("Duplicate physical mod folder in registry");
                // Unknown or unsafe observations may still be aliases.
                for (const auto &other : unresolved) {
                    std::error_code ec;
                    if (std::filesystem::equivalent(other, record.folder, ec) && !ec)
                        return Error::fail("Duplicate physical mod folder in registry");
                }
            } else if (state != LocalModFolderState::kMissing) {
                for (const auto &other : records) {
                    std::error_code ec;
                    if (std::filesystem::equivalent(other.folder, record.folder, ec) && !ec)
                        return Error::fail("Duplicate physical mod folder in registry");
                }
                unresolved.push_back(record.folder);
            }
            records.push_back(std::move(record));
        }
    }
    return Error::success();
}

} // namespace

Error LocalModRegistry::load(const std::filesystem::path &path) {
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(path, ec);
    if (path.empty() || ec)
        return Error::fail("Invalid local registry path");
    Config config;
    if (Error e = config.loadStrict(absolute, true, kRegistryIniLimit, IniValueEncoding::kManaged))
        return e;
    const bool missing = !config.loadedFile();
    if (missing) {
        auto backup = absolute;
        backup += ".previous";
        const auto status = std::filesystem::symlink_status(backup, ec);
        if ((ec && ec != std::errc::no_such_file_or_directory) || (!ec && std::filesystem::exists(status)))
            return Error::fail("Local registry missing; explicit recovery required");
    }
    std::vector<LocalModRecord> records;
    if (Error e = decodeRegistry(config, records))
        return e;
    _path = absolute;
    _snapshot = std::move(config);
    _records = std::move(records);
    return Error::success();
}

Error LocalModRegistry::inspectRecovery(const std::filesystem::path &path, LocalModRecovery &out) {
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(path, ec);
    if (path.empty() || ec)
        return Error::fail("Invalid local registry path");
    LocalModRecovery next;
    next._path = absolute;
    if (Error e = next._snapshot.loadBackup(absolute, kRegistryIniLimit, IniValueEncoding::kManaged))
        return e;
    if (Error e = decodeRegistry(next._snapshot, next._records))
        return e;
    out = std::move(next);
    return Error::success();
}

Error LocalModRegistry::confirmRecovery(LocalModRecovery &inspection) {
    std::filesystem::path preserved;
    return confirmRecovery(inspection, false, preserved);
}

Error LocalModRegistry::confirmRecovery(LocalModRecovery &inspection, bool preservePrimary,
                                        std::filesystem::path &preservedPath) {
    auto result = confirmRecoveryDetailed(inspection, preservePrimary);
    preservedPath = std::move(result.preservedPath);
    return result.error;
}

ConfigRecoveryResult LocalModRegistry::confirmRecoveryDetailed(LocalModRecovery &inspection, bool preservePrimary,
                                                               const ConfigSaveFault &fault) {
    if (inspection._path.empty())
        return {ConfigSaveState::kFailed, Error::fail("Registry recovery requires a current inspection"), {}};
    std::vector<LocalModRecord> validated;
    auto result = inspection._snapshot.restoreBackupDetailed(inspection._path, "registry", {}, preservePrimary, fault,
                                                             [&](const Config &file) {
                                                                 std::vector<LocalModRecord> records;
                                                                 if (Error e = decodeRegistry(file, records))
                                                                     return e;
                                                                 validated = std::move(records);
                                                                 return Error::success();
                                                             });
    if (result.error)
        return result;
    _path = std::move(inspection._path);
    _snapshot = std::move(inspection._snapshot);
    _records = std::move(validated);
    inspection = {};
    return result;
}

Error LocalModRegistry::recover(const std::filesystem::path &path) {
    LocalModRecovery inspection;
    if (Error e = inspectRecovery(path, inspection))
        return e;
    return confirmRecovery(inspection);
}

Error LocalModRegistry::save() {
    return saveDetailed().error;
}

ConfigSaveResult LocalModRegistry::saveDetailed(const ConfigSaveFault &fault) {
    if (_path.empty())
        return {ConfigSaveState::kFailed, Error::fail("Local registry has no destination")};
    Config config = _snapshot;
    // Keep ordinary metadata on retained records. Remove only records
    // explicitly absent from the staged registry, not unknown keys.
    std::set<std::string> retained;
    for (const auto &record : _records)
        retained.insert("mod:" + record.id);
    for (const auto &section : config.sections())
        if (section.starts_with("mod:") && !retained.contains(section))
            config.removeSection(section);
    // A schema-1 ordinary extension may already use the new reserved key.
    // Refuse that migration rather than silently discard its value.
    if (config.get("registry", "schema") == "1") {
        for (const auto &record : _records)
            for (const auto *key :
                 {"associated_games", "last_display_name", "last_version", "last_folder_name", "last_native_name"})
                if (config.has("mod:" + record.id, key))
                    return {ConfigSaveState::kFailed, Error::fail("Registry field conflicts with migration")};
    }
    config.set("registry", "schema", "2");
    for (const auto &record : _records) {
        const auto section = "mod:" + record.id;
        config.set(section, "game", record.game);
        config.set(section, "package", record.packageId);
        config.set(section, "folder", pathText(record.folder));
        std::string associations;
        for (const auto &game : record.associatedGames) {
            if (!associations.empty())
                associations += ',';
            associations += game;
        }
        config.set(section, "associated_games", associations);
        const auto writeMetadata = [&](const char *key, const std::string &value) {
            if (!value.empty() || config.has(section, key))
                config.set(section, key, value);
        };
        writeMetadata("last_display_name", record.metadata.displayName);
        writeMetadata("last_version", record.metadata.version);
        writeMetadata("last_folder_name", record.metadata.folderName);
        writeMetadata("last_native_name", record.metadata.nativeName);
    }
    auto result = config.saveRecoverableDetailed(
        fault,
        [](const Config &generation) {
            std::vector<LocalModRecord> ignored;
            return decodeRegistry(generation, ignored);
        },
        "registry");
    if (result.state == ConfigSaveState::kCommitted)
        _snapshot = std::move(config);
    return result;
}

ConfigReconcileResult LocalModRegistry::reconcile(const std::filesystem::path &path) {
    return Config::reconcileSaveTransactionDetailed(path, kRegistryIniLimit, IniValueEncoding::kManaged,
                                                    [](const Config &file) {
                                                        std::vector<LocalModRecord> ignored;
                                                        return decodeRegistry(file, ignored);
                                                    });
}

Error LocalModRegistry::inspectQuarantine(const std::filesystem::path &path, ConfigRecoveryFile which,
                                          ConfigQuarantine &out) {
    return Config::inspectDomainQuarantine(path, which, out, kRegistryIniLimit, IniValueEncoding::kManaged,
                                           [](const Config &file) {
                                               std::vector<LocalModRecord> ignored;
                                               return decodeRegistry(file, ignored);
                                           });
}

std::vector<LocalModFolderDiagnostic> LocalModRegistry::folderDiagnostics() const {
    std::vector<LocalModFolderDiagnostic> result;
    result.reserve(_records.size());
    for (const auto &record : _records) {
        PhysicalFolderKey key{};
        const auto state = observeFolder(record.folder, key);
        std::string message;
        switch (state) {
        case LocalModFolderState::kAvailable:
            break;
        case LocalModFolderState::kMissing:
            message = "Registered folder is missing";
            break;
        case LocalModFolderState::kUnsafe:
            message = "Registered folder is not a plain directory";
            break;
        case LocalModFolderState::kUnknown:
            message = "Cannot establish registered folder identity";
            break;
        }
        result.push_back({record.id, state, std::move(message), key.first, key.second});
    }
    return result;
}

Error LocalModRegistry::registerFolder(std::string_view game, const std::filesystem::path &folder,
                                       std::string_view packageId, std::string &out) {
    if (_path.empty() || !validContentId(game) || (!packageId.empty() && !validContentId(packageId)))
        return Error::fail("Invalid registry or mod identity");
    std::filesystem::path path;
    if (Error e = folderPath(folder, path))
        return e;
    const LocalModRecord *existing = nullptr;
    if (Error e = occupied(_records, path, {}, existing))
        return e;
    if (existing) {
        if (!existing->associatedWith(game) || existing->packageId != packageId)
            return Error::fail("Registered folder identity changed; reconciliation required");
        out = existing->id;
        return Error::success();
    }
    LocalModRecord record;
    record.game = game;
    record.packageId = packageId;
    record.folder = std::move(path);
    if (Error e = allocateContentIdentity(record.id, [&](std::string_view candidate, bool &exists) {
            exists = std::any_of(_records.begin(), _records.end(),
                                 [&](const LocalModRecord &other) { return other.id == candidate; });
            return Error::success();
        }))
        return e;
    if (!validRecord(record))
        return Error::fail("Invalid local registry record");
    out = record.id;
    _records.push_back(std::move(record));
    return Error::success();
}

Error LocalModRegistry::associateGame(std::string_view id, std::string_view game) {
    if (_path.empty() || !validContentId(game))
        return Error::fail("Invalid registry or game identity");
    const auto it =
        std::find_if(_records.begin(), _records.end(), [id](const LocalModRecord &record) { return record.id == id; });
    if (it == _records.end())
        return Error::fail("Unknown local mod identity");
    if (it->associatedWith(game))
        return Error::success();
    if (it->associatedGames.size() >= kMaxAssociatedGames)
        return Error::fail("Registry game association limit reached");
    it->associatedGames.emplace_back(game);
    return Error::success();
}

Error LocalModRegistry::reconcileMetadata(const LocalModRecord &expected, std::string_view packageId,
                                          const LocalModMetadata &metadata, bool confirmPackageChange) {
    if (_path.empty() || (!packageId.empty() && !validContentId(packageId)))
        return Error::fail("Invalid registry or package identity");
    const auto it = std::find_if(_records.begin(), _records.end(),
                                 [&](const LocalModRecord &record) { return record.id == expected.id; });
    if (it == _records.end() || *it != expected)
        return Error::fail("Registry record changed since inspection");
    if (it->packageId != packageId && !confirmPackageChange)
        return Error::fail("Package identity change requires confirmation");
    for (const auto *value : {&metadata.displayName, &metadata.version, &metadata.folderName, &metadata.nativeName})
        if (value->find('\0') != std::string::npos || value->size() > 65536)
            return Error::fail("Invalid registry metadata");
    auto next = *it;
    next.packageId = packageId;
    next.metadata = metadata;
    *it = std::move(next);
    return Error::success();
}

Error LocalModRegistry::removeRecord(const LocalModRecord &expected,
                                     const std::function<Error(std::string_view, bool &)> &checkReferences) {
    if (_path.empty() || !checkReferences)
        return Error::fail("Registry removal requires a reference check");
    const auto it = std::find_if(_records.begin(), _records.end(),
                                 [&](const LocalModRecord &record) { return record.id == expected.id; });
    if (it == _records.end() || *it != expected)
        return Error::fail("Registry record changed since inspection");
    bool referenced = true;
    if (Error e = checkReferences(expected.id, referenced))
        return e;
    if (referenced)
        return Error::fail("Registry record is still referenced by a profile or draft");
    _records.erase(it);
    return Error::success();
}

Error LocalModRegistry::inspectRelocation(std::string_view id, const std::filesystem::path &folder,
                                          std::string_view packageId, const LocalModMetadata &metadata,
                                          LocalModRelocation &out) const {
    if (_path.empty() || (!packageId.empty() && !validContentId(packageId)))
        return Error::fail("Invalid registry or package identity");
    const auto it =
        std::find_if(_records.begin(), _records.end(), [id](const LocalModRecord &record) { return record.id == id; });
    if (it == _records.end())
        return Error::fail("Unknown local mod identity");
    PhysicalFolderKey key{};
    if (observeFolder(it->folder, key) != LocalModFolderState::kMissing)
        return Error::fail("Original mod folder is not missing");
    LocalModRelocation next;
    if (Error e = folderPath(folder, next._destination))
        return e;
    const LocalModRecord *existing = nullptr;
    if (Error e = occupied(_records, next._destination, id, existing))
        return e;
    if (existing)
        return Error::fail("Replacement folder already registered");
    if (observeFolder(next._destination, key) != LocalModFolderState::kAvailable)
        return Error::fail("Cannot establish replacement directory identity");
    for (const auto *value : {&metadata.displayName, &metadata.version, &metadata.folderName, &metadata.nativeName})
        if (value->find('\0') != std::string::npos || value->size() > 65536)
            return Error::fail("Invalid registry metadata");
    next._registry = _path;
    next._original = *it;
    next._volume = key.first;
    next._object = key.second;
    next._package = packageId;
    next._metadata = metadata;
    next._metadataDiffers = it->packageId != packageId || it->metadata != metadata;
    out = std::move(next);
    return Error::success();
}

Error LocalModRegistry::confirmRelocation(LocalModRelocation &inspection, bool confirmDifferences) {
    if (_path.empty() || inspection._registry != _path)
        return Error::fail("Relocation requires a current inspection");
    LocalModRelocation current;
    if (Error e = inspectRelocation(inspection._original.id, inspection._destination, inspection._package,
                                    inspection._metadata, current))
        return e;
    if (current._original != inspection._original || current._destination != inspection._destination ||
        current._volume != inspection._volume || current._object != inspection._object)
        return Error::fail("Relocation observation changed");
    if (current._metadataDiffers && !confirmDifferences)
        return Error::fail("Relocation metadata differs; confirmation required");
    const auto it = std::find_if(_records.begin(), _records.end(),
                                 [&](const LocalModRecord &record) { return record.id == current._original.id; });
    auto next = *it;
    next.folder = current._destination;
    next.packageId = current._package;
    next.metadata = current._metadata;
    if (!validRecord(next))
        return Error::fail("Invalid replacement mod record");
    *it = std::move(next);
    inspection = {};
    return Error::success();
}

Error LocalModRegistry::relocate(std::string_view id, const std::filesystem::path &folder) {
    const auto it =
        std::find_if(_records.begin(), _records.end(), [id](const LocalModRecord &record) { return record.id == id; });
    if (it == _records.end())
        return Error::fail("Unknown local mod identity");
    LocalModRelocation inspection;
    if (Error e = inspectRelocation(id, folder, it->packageId, it->metadata, inspection))
        return e;
    return confirmRelocation(inspection, false);
}

} // namespace reluva
