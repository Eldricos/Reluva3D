// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/mod_catalog.h"

#include "common/content_names.h"
#include "common/content_path_checks.h"
#include "common/content_read.h"
#include "common/content_limits.h"
#include "common/fs.h"

#include <algorithm>
#include <map>
#include <set>
#include <sstream>
#include <utility>

namespace reluva {

namespace {

std::string trim(std::string_view value) {
    const auto first = value.find_first_not_of(" \t\r");
    if (first == std::string_view::npos)
        return {};
    return std::string(value.substr(first, value.find_last_not_of(" \t\r") - first + 1));
}

std::string utf8Path(const std::filesystem::path &path) {
    const auto name = path.u8string();
    return std::string(name.begin(), name.end());
}

std::string folderId(std::string_view name) {
    // Encode bytes rather than collapsing different folder names to one ID.
    const std::string lower = fs::toLower(name);
    std::string id = "folder.";
    for (unsigned char c : lower) {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.')
            id += static_cast<char>(c);
        else {
            constexpr char kHex[] = "0123456789abcdef";
            id += '_';
            id += kHex[c >> 4];
            id += kHex[c & 15];
        }
    }
    return id;
}

Error parseIds(std::string_view text, std::vector<std::string> &out) {
    if (text.empty())
        return Error::success();
    std::set<std::string> seen;
    while (true) {
        const auto comma = text.find(',');
        auto id = fs::toLower(trim(text.substr(0, comma)));
        if (!validContentId(id) || !seen.insert(id).second)
            return Error::fail("Invalid or duplicate dependency ID: " + id);
        out.push_back(std::move(id));
        if (comma == std::string_view::npos)
            return Error::success();
        text.remove_prefix(comma + 1);
    }
}

// Reject overlong encodings, surrogate code points and truncated sequences.
bool validManifestUtf8(std::string_view text) {
    size_t i = 0;
    while (i < text.size()) {
        const auto lead = static_cast<unsigned char>(text[i++]);
        if (lead < 0x80)
            continue;
        unsigned count = 0;
        uint32_t code = 0;
        uint32_t minimum = 0;
        if (lead >= 0xc2 && lead <= 0xdf) {
            count = 1;
            code = lead & 0x1f;
            minimum = 0x80;
        } else if (lead >= 0xe0 && lead <= 0xef) {
            count = 2;
            code = lead & 0x0f;
            minimum = 0x800;
        } else if (lead >= 0xf0 && lead <= 0xf4) {
            count = 3;
            code = lead & 0x07;
            minimum = 0x10000;
        } else {
            return false;
        }
        if (text.size() - i < count)
            return false;
        while (count--) {
            const auto byte = static_cast<unsigned char>(text[i++]);
            if ((byte & 0xc0) != 0x80)
                return false;
            code = (code << 6) | (byte & 0x3f);
        }
        if (code < minimum || code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff))
            return false;
    }
    return true;
}

Error readManifest(const std::filesystem::path &path, ModInfo &mod) {
    std::error_code ec;
    const auto absolute = std::filesystem::absolute(path, ec);
    if (ec)
        return Error::fail("Cannot resolve manifest path");
    std::vector<uint8_t> bytes;
    if (Error e = readContentFile(absolute, kManifestIniLimit, bytes))
        return e;
    std::string contents(bytes.begin(), bytes.end());
    if (contents.starts_with("\xef\xbb\xbf"))
        contents.erase(0, 3);
    if (!validManifestUtf8(contents))
        return Error::fail("Invalid UTF-8 manifest");
    std::istringstream in(contents);
    std::map<std::pair<std::string, std::string>, std::string> fields;
    std::string section;
    std::set<std::string> sections;
    std::string line;
    while (std::getline(in, line)) {
        if (line.find('\0') != std::string::npos)
            return Error::fail("NUL in manifest");
        line = trim(line);
        if (line.empty() || line.front() == '#' || line.front() == ';')
            continue;
        if (line.front() == '[' && line.back() == ']') {
            section = fs::toLower(trim(std::string_view(line).substr(1, line.size() - 2)));
            if (section.empty() || !sections.insert(section).second)
                return Error::fail("Empty or duplicate manifest section");
            continue;
        }
        const auto eq = line.find('=');
        if (eq == std::string::npos || section.empty())
            return Error::fail("Invalid manifest line");
        const auto key = fs::toLower(trim(std::string_view(line).substr(0, eq)));
        if (key.empty() ||
            !fields.emplace(std::make_pair(section, key), trim(std::string_view(line).substr(eq + 1))).second)
            return Error::fail("Empty or duplicate manifest key");
    }
    if (!in.eof() || in.bad())
        return Error::fail("Cannot read manifest");
    for (const auto &[field, value] : fields)
        if (field.second == "required_features" && !value.empty())
            return Error::fail("Unsupported required manifest features");
    if (fields[{"mod", "schema"}] != "1")
        return Error::fail("Unsupported manifest schema");
    if (fields.count({"mod", "id"})) {
        mod.id = fs::toLower(fields[{"mod", "id"}]);
        if (!validContentId(mod.id) || mod.id.starts_with("folder."))
            return Error::fail("Invalid or reserved mod ID");
    }
    if (!fields[{"mod", "name"}].empty())
        mod.name = fields[{"mod", "name"}];
    mod.version = fields[{"mod", "version"}];
    mod.author = fields[{"mod", "author"}];
    mod.description = fields[{"mod", "description"}];
    mod.engine = fields[{"compatibility", "engine"}];
    mod.game = fields[{"compatibility", "game"}];
    if ((!mod.engine.empty() && !validContentId(mod.engine)) || (!mod.game.empty() && !validContentId(mod.game)))
        return Error::fail("Invalid manifest compatibility identity");
    const auto type = fields[{"mod", "type"}];
    if (type == "native")
        mod.kind = ContentKind::kNativeMod;
    else if (type == "patch")
        mod.kind = ContentKind::kCompatibilityPatch;
    else if (!type.empty() && type != "assets")
        return Error::fail("Unsupported community mod type: " + type);
    if (Error e = parseIds(fields[{"dependencies", "required"}], mod.required))
        return e;
    if (Error e = parseIds(fields[{"dependencies", "optional"}], mod.optional))
        return e;
    if (Error e = parseIds(fields[{"ordering", "before"}], mod.before))
        return e;
    if (Error e = parseIds(fields[{"ordering", "after"}], mod.after))
        return e;
    if (Error e = parseIds(fields[{"conflicts", "mods"}], mod.conflicts))
        return e;
    if (Error e = parseIds(fields[{"conflicts", "soft"}], mod.softConflicts))
        return e;
    for (const auto &[field, value] : fields) {
        if (field.first != "versions")
            continue;
        const auto &package = field.second;
        if (std::find(mod.required.begin(), mod.required.end(), package) == mod.required.end())
            return Error::fail("Version constraint has no required dependency: " + package);
        auto op = ModVersionOperator::kExact;
        std::string_view label = value;
        if (label.starts_with(">=")) {
            op = ModVersionOperator::kAtLeast;
            label.remove_prefix(2);
        } else if (label.starts_with("<=")) {
            op = ModVersionOperator::kAtMost;
            label.remove_prefix(2);
        } else if (label.starts_with(">")) {
            op = ModVersionOperator::kGreater;
            label.remove_prefix(1);
        } else if (label.starts_with("<")) {
            op = ModVersionOperator::kLess;
            label.remove_prefix(1);
        } else if (label.starts_with("=")) {
            label.remove_prefix(1);
        }
        const auto version = trim(label);
        if (matchModVersion("", op, version) == ModVersionMatch::kInvalidConstraint)
            return Error::fail("Invalid version constraint: " + package);
        mod.versions.push_back({package, op, version});
    }
    if (Error e = parseIds(fields[{"compatibility", "game_versions"}], mod.releases))
        return e;
    if (Error e = parseIds(fields[{"compatibility", "editions"}], mod.editions))
        return e;
    if (Error e = parseIds(fields[{"compatibility", "languages"}], mod.languages))
        return e;
    if (Error e = parseIds(fields[{"compatibility", "components"}], mod.components))
        return e;
    return parseIds(fields[{"compatibility", "capabilities"}], mod.capabilities);
}

Error inspectFolder(ModInfo &mod, size_t &remaining, int maxDepth, bool &exhausted, bool &manifestPresent) {
    std::error_code ec;
    std::filesystem::path manifest;
    std::set<std::string> names;
    std::filesystem::recursive_directory_iterator it(mod.folder, ec);
    const std::filesystem::recursive_directory_iterator end;
    for (; !ec && it != end; it.increment(ec)) {
        if (remaining == 0) {
            exhausted = true;
            return Error::fail("Mod discovery entry limit exceeded");
        }
        --remaining;
        if (it.depth() >= maxDepth)
            return Error::fail("Mod discovery depth limit exceeded");
        const auto status = it->symlink_status(ec);
        if (ec)
            break;
        if (!plainContentEntry(it->path(), status) ||
            (!std::filesystem::is_directory(status) && !std::filesystem::is_regular_file(status)))
            return Error::fail("Unsupported entry: " + utf8Path(it->path()));
        if (std::filesystem::is_regular_file(status) && !plainContentFile(it->path(), status))
            return Error::fail("Unsafe linked mod file: " + utf8Path(it->path()));
        const auto relativeBytes = it->path().lexically_relative(mod.folder).generic_u8string();
        const std::string relative(relativeBytes.begin(), relativeBytes.end());
        if (!validManifestUtf8(relative) || !validContentName(relative) || relative.find('\\') != std::string::npos)
            return Error::fail("Unsafe mod entry: " + relative);
        const auto name = normalizeArchiveName(relative);
        if (!names.insert(name).second)
            return Error::fail("Case collision: " + name);
        if (isContentManifestName(name)) {
            if (!std::filesystem::is_regular_file(status))
                return Error::fail("Manifest is not a file");
            manifest = it->path();
        }
    }
    if (ec)
        return Error::fail("Cannot inspect mod: " + ec.message());
    if (!manifest.empty()) {
        manifestPresent = true;
        return readManifest(manifest, mod);
    }
    return Error::success();
}

} // namespace

Error discoverMods(const std::filesystem::path &root, std::vector<ModInfo> &out) {
    return discoverMods(root, out, {});
}

Error discoverMods(const std::filesystem::path &root, std::vector<ModInfo> &out, const ModDiscoveryLimits &limits) {
    const ModDiscoveryLimits maximum;
    if (limits.entries == 0 || limits.entries > maximum.entries || limits.depth <= 0 || limits.depth > maximum.depth)
        return Error::fail("Invalid mod discovery limits");
    std::error_code ec;
    const auto status = std::filesystem::symlink_status(root, ec);
    if (ec == std::errc::no_such_file_or_directory || (!ec && !std::filesystem::exists(status))) {
        out.clear();
        return Error::success();
    }
    if (ec || !std::filesystem::is_directory(status) || !plainContentEntry(root, status))
        return Error::fail("Invalid mod root: " + utf8Path(root));
    const auto absolute = std::filesystem::canonical(root, ec);
    if (ec)
        return Error::fail("Cannot resolve mod root: " + utf8Path(root));
    std::vector<ModInfo> mods;
    std::set<std::string> ids;
    std::set<std::string> folders;
    size_t remaining = limits.entries;
    std::filesystem::directory_iterator it(absolute, ec);
    const std::filesystem::directory_iterator end;
    for (; !ec && it != end; it.increment(ec)) {
        if (remaining == 0)
            return Error::fail("Mod discovery entry limit exceeded");
        --remaining;
        const auto entry = it->symlink_status(ec);
        if (ec)
            break;
        if (!plainContentEntry(it->path(), entry))
            return Error::fail("Symlink in mod root: " + utf8Path(it->path()));
        if (!std::filesystem::is_directory(entry))
            continue;
        ModInfo mod;
        mod.folder = it->path();
        mod.name = utf8Path(mod.folder.filename());
        if (mod.name.starts_with("."))
            continue;
        if (!validManifestUtf8(mod.name) || !validContentName(mod.name) || mod.name.find('\\') != std::string::npos)
            return Error::fail("Unsafe mod folder name: " + mod.name);
        if (!folders.insert(fs::toLower(mod.name)).second)
            return Error::fail("Case collision in mod folders: " + mod.name);
        mod.id = folderId(mod.name);
        bool exhausted = false;
        bool manifestPresent = false;
        if (Error e = inspectFolder(mod, remaining, limits.depth, exhausted, manifestPresent))
            return Error::fail(utf8Path(mod.folder) + ": " + e.message);
        if (!validContentId(mod.id))
            return Error::fail("Invalid discovered mod ID: " + mod.id);
        if (!ids.insert(mod.id).second)
            return Error::fail("Duplicate mod ID: " + mod.id);
        mods.push_back(std::move(mod));
    }
    if (ec)
        return Error::fail("Cannot list mods: " + ec.message());
    std::sort(mods.begin(), mods.end(), [](const ModInfo &a, const ModInfo &b) { return a.id < b.id; });
    out = std::move(mods);
    return Error::success();
}

Error inspectRegisteredMods(const LocalModRegistry &registry, std::vector<RegisteredModObservation> &out,
                            const ModDiscoveryLimits &limits, const NativeModClassifier &classify) {
    const ModDiscoveryLimits maximum;
    if (limits.entries == 0 || limits.entries > maximum.entries || limits.depth <= 0 || limits.depth > maximum.depth)
        return Error::fail("Invalid mod discovery limits");
    if (registry.records().size() > limits.entries)
        return Error::fail("Registered mod discovery entry limit exceeded");
    const auto records = registry.records();
    const auto diagnostics = registry.folderDiagnostics();
    if (diagnostics.size() != records.size())
        return Error::fail("Incomplete registered folder diagnostics");
    size_t remaining = limits.entries - records.size();
    std::vector<RegisteredModObservation> next;
    for (size_t i = 0; i < records.size(); ++i) {
        const auto &record = records[i];
        const auto &diagnostic = diagnostics[i];
        if (record.id != diagnostic.id)
            return Error::fail("Mismatched registered folder diagnostic");
        RegisteredModObservation row;
        row.record = record;
        row.folderState = diagnostic.state;
        row.folderVolume = diagnostic.volume;
        row.folderObject = diagnostic.object;
        row.diagnostic = diagnostic.message;
        if (row.folderState == LocalModFolderState::kAvailable) {
            ModInfo observed;
            observed.folder = record.folder;
            observed.name = utf8Path(record.folder.filename());
            if (!validManifestUtf8(observed.name) || !validContentName(observed.name) ||
                observed.name.find('\\') != std::string::npos) {
                row.diagnostic = "Unsafe registered mod folder name";
                next.push_back(std::move(row));
                continue;
            }
            bool exhausted = false;
            if (Error e = inspectFolder(observed, remaining, limits.depth, exhausted, row.manifestPresent)) {
                if (exhausted)
                    return e;
                row.diagnostic = e.message;
            } else {
                row.packageId = observed.id;
                row.packageMismatch = row.packageId != record.packageId;
                observed.id = record.id;
                observed.requireRegisteredAuthorization();
                row.observed = std::move(observed);
                row.metadataUsable = true;
                if (!row.manifestPresent && classify) {
                    std::string hint;
                    if (Error e = classify(record, hint)) {
                        row.metadataUsable = false;
                        row.diagnostic = e.message;
                    } else if (hint.size() > 65536 || hint.find('\0') != std::string::npos ||
                               !validManifestUtf8(hint)) {
                        row.metadataUsable = false;
                        row.diagnostic = "Invalid native classification hint";
                    } else if (!hint.empty()) {
                        row.nativeName = std::move(hint);
                        row.observed.kind = ContentKind::kNativeMod;
                    }
                }
            }
        }
        next.push_back(std::move(row));
    }
    if (registry.records() != records || registry.folderDiagnostics() != diagnostics)
        return Error::fail("Registered folder identity changed during discovery");
    std::sort(next.begin(), next.end(), [](const RegisteredModObservation &a, const RegisteredModObservation &b) {
        return a.record.id < b.record.id;
    });
    out = std::move(next);
    return Error::success();
}

Error registeredModsForGame(const std::vector<RegisteredModObservation> &observations, std::string_view game,
                            std::vector<RegisteredModObservation> &out) {
    if (!validContentId(game) || observations.size() > ModDiscoveryLimits{}.entries)
        return Error::fail("Invalid registered game inventory");
    std::set<std::string> ids;
    std::vector<RegisteredModObservation> next;
    for (const auto &row : observations) {
        if (!validLocalContentId(row.record.id) || !ids.insert(row.record.id).second)
            return Error::fail("Invalid or duplicate registered installation identity");
        if (row.record.associatedWith(game))
            next.push_back(row);
    }
    std::sort(next.begin(), next.end(), [](const RegisteredModObservation &a, const RegisteredModObservation &b) {
        return a.record.id < b.record.id;
    });
    out = std::move(next);
    return Error::success();
}

Error refreshRegisteredModMetadata(LocalModRegistry &registry, const RegisteredModObservation &expected,
                                   bool confirmPackageChange, const NativeModClassifier &classify) {
    if (!expected.metadataUsable || expected.folderState != LocalModFolderState::kAvailable)
        return Error::fail("Registered mod metadata is unavailable");
    std::vector<RegisteredModObservation> current;
    if (Error e = inspectRegisteredMods(registry, current, {}, classify))
        return e;
    const auto it = std::find_if(current.begin(), current.end(), [&](const RegisteredModObservation &row) {
        return row.record.id == expected.record.id;
    });
    if (it == current.end() || *it != expected)
        return Error::fail("Registered mod observation changed");
    auto metadata = expected.record.metadata;
    metadata.displayName = expected.observed.name;
    metadata.version = expected.observed.version;
    metadata.folderName = utf8Path(expected.record.folder.filename());
    if (!expected.nativeName.empty())
        metadata.nativeName = expected.nativeName;
    return registry.reconcileMetadata(expected.record, expected.packageId, metadata, confirmPackageChange);
}

Error collectRegisteredProtectedRoots(const LocalModRegistry &registry, std::vector<std::filesystem::path> &out) {
    if (registry.records().size() > ModDiscoveryLimits{}.entries)
        return Error::fail("Registered protected inventory limit exceeded");
    auto next = out;
    std::set<std::filesystem::path> seen(next.begin(), next.end());
    for (const auto &record : registry.records()) {
        if (!record.folder.is_absolute() || record.folder == record.folder.root_path())
            return Error::fail("Invalid registered protected root");
        if (seen.insert(record.folder).second)
            next.push_back(record.folder);
    }
    out = std::move(next);
    return Error::success();
}

namespace {

Error registeredFailure(RegisteredFailure *failure, RegisteredFailureCode code, const std::string &message,
                        const std::string &localId = {}, const std::string &packageId = {},
                        const std::string &relatedLocalId = {}) {
    if (failure)
        *failure = {code, localId, packageId, relatedLocalId};
    return Error::fail(message);
}

} // namespace

Error selectRegisteredModCopies(const std::vector<RegisteredModObservation> &observations,
                                const std::vector<std::string> &selected, std::string_view game,
                                std::vector<RegisteredModObservation> &out, RegisteredFailure *failure) {
    if (failure)
        *failure = {};
    std::vector<RegisteredModObservation> gameRows;
    if (Error e = registeredModsForGame(observations, game, gameRows))
        return registeredFailure(failure, RegisteredFailureCode::kInvalidInventory, e.message);
    if (selected.size() > ModDiscoveryLimits{}.entries || !validContentIds(selected))
        return registeredFailure(failure, RegisteredFailureCode::kInvalidSelection, "Invalid selected mod identities");
    std::map<std::string, const RegisteredModObservation *> byId;
    for (const auto &row : gameRows)
        byId.emplace(row.record.id, &row);
    std::map<std::string, std::string> packages;
    std::vector<RegisteredModObservation> next;
    for (const auto &id : selected) {
        const auto it = byId.find(id);
        if (it == byId.end())
            return registeredFailure(failure, RegisteredFailureCode::kMissingCopy,
                                     "Selected mod is not associated with game: " + id, id);
        const auto &row = *it->second;
        if (!row.metadataUsable || row.folderState != LocalModFolderState::kAvailable || row.packageMismatch ||
            row.packageId != row.record.packageId || row.observed.id != id || row.observed.folder != row.record.folder)
            return registeredFailure(failure, RegisteredFailureCode::kUnusableCopy,
                                     "Selected mod observation is unusable: " + id, id, row.packageId);
        if (!row.packageId.empty()) {
            if (!validContentId(row.packageId))
                return registeredFailure(failure, RegisteredFailureCode::kInvalidPackageReference,
                                         "Invalid selected package: " + row.packageId, id, row.packageId);
            const auto [provider, inserted] = packages.emplace(row.packageId, id);
            if (!inserted)
                return registeredFailure(failure, RegisteredFailureCode::kAmbiguousPackage,
                                         "Ambiguous selected package: " + row.packageId, id, row.packageId,
                                         provider->second);
        }
        next.push_back(row);
    }
    out = std::move(next);
    return Error::success();
}

ModVersionMatch matchModVersion(std::string_view installed, ModVersionOperator op, std::string_view required) {
    if (required.empty() || required.size() > 65536 || required.find('\0') != std::string_view::npos ||
        !validManifestUtf8(required))
        return ModVersionMatch::kInvalidConstraint;
    if (op == ModVersionOperator::kExact) {
        if (installed.empty())
            return ModVersionMatch::kUnknown;
        return installed == required ? ModVersionMatch::kMatch : ModVersionMatch::kMismatch;
    }
    if (op != ModVersionOperator::kAtLeast && op != ModVersionOperator::kAtMost && op != ModVersionOperator::kGreater &&
        op != ModVersionOperator::kLess)
        return ModVersionMatch::kInvalidConstraint;
    const auto parse = [](std::string_view value, std::vector<std::string_view> &parts) {
        if (value.empty() || value.size() > 65536)
            return false;
        while (true) {
            const auto dot = value.find('.');
            auto part = value.substr(0, dot);
            if (part.empty() || part.find_first_not_of("0123456789") != std::string_view::npos)
                return false;
            const auto nonzero = part.find_first_not_of('0');
            part = nonzero == std::string_view::npos ? part.substr(0, 1) : part.substr(nonzero);
            parts.push_back(part);
            if (dot == std::string_view::npos)
                return true;
            value.remove_prefix(dot + 1);
        }
    };
    std::vector<std::string_view> expected;
    std::vector<std::string_view> actual;
    if (!parse(required, expected))
        return ModVersionMatch::kInvalidConstraint;
    if (!parse(installed, actual))
        return ModVersionMatch::kUnknown;
    int comparison = 0;
    for (size_t i = 0; i < std::max(actual.size(), expected.size()); ++i) {
        const auto a = i < actual.size() ? actual[i] : std::string_view("0");
        const auto b = i < expected.size() ? expected[i] : std::string_view("0");
        if (a == b)
            continue;
        comparison = a.size() == b.size() ? (a < b ? -1 : 1) : (a.size() < b.size() ? -1 : 1);
        break;
    }
    bool matches = false;
    switch (op) {
    case ModVersionOperator::kAtLeast:
        matches = comparison >= 0;
        break;
    case ModVersionOperator::kAtMost:
        matches = comparison <= 0;
        break;
    case ModVersionOperator::kGreater:
        matches = comparison > 0;
        break;
    case ModVersionOperator::kLess:
        matches = comparison < 0;
        break;
    default:
        return ModVersionMatch::kInvalidConstraint;
    }
    return matches ? ModVersionMatch::kMatch : ModVersionMatch::kMismatch;
}

Error inspectRegisteredModVersions(const std::vector<RegisteredModObservation> &observations,
                                   const std::vector<std::string> &selected, std::string_view game,
                                   const std::vector<ModVersionRequirement> &requirements,
                                   std::vector<ModVersionDiagnostic> &out, RegisteredFailure *failure) {
    std::vector<RegisteredModObservation> rows;
    if (Error e = selectRegisteredModCopies(observations, selected, game, rows, failure))
        return e;
    if (requirements.size() > ModDiscoveryLimits{}.entries)
        return registeredFailure(failure, RegisteredFailureCode::kInvalidVersionRequirement,
                                 "Version requirement limit exceeded");
    std::map<std::string, const RegisteredModObservation *> packages;
    std::map<std::string, const RegisteredModObservation *> copies;
    for (const auto &row : rows) {
        copies.emplace(row.record.id, &row);
        if (!row.packageId.empty())
            packages.emplace(row.packageId, &row);
    }
    std::vector<ModVersionDiagnostic> next;
    for (const auto &requirement : requirements) {
        const auto dependent = copies.find(requirement.dependentId);
        const auto provider = packages.find(requirement.packageId);
        if (dependent == copies.end() || provider == packages.end())
            return registeredFailure(failure, RegisteredFailureCode::kInvalidVersionRequirement,
                                     "Version requirement references an unselected copy or package",
                                     requirement.dependentId, requirement.packageId);
        const auto &required = dependent->second->observed.required;
        if (std::find(required.begin(), required.end(), requirement.packageId) == required.end())
            return registeredFailure(failure, RegisteredFailureCode::kInvalidVersionRequirement,
                                     "Version requirement has no declared dependency", requirement.dependentId,
                                     requirement.packageId);
        const auto &row = *provider->second;
        const auto match = matchModVersion(row.observed.version, requirement.op, requirement.version);
        if (match == ModVersionMatch::kInvalidConstraint)
            return registeredFailure(failure, RegisteredFailureCode::kInvalidVersionConstraint,
                                     "Invalid package version constraint", requirement.dependentId,
                                     requirement.packageId, row.record.id);
        next.push_back({requirement, row.record.id, row.observed.version, match});
    }
    out = std::move(next);
    return Error::success();
}

Error inspectRegisteredModAdvice(const std::vector<RegisteredModObservation> &observations,
                                 const std::vector<std::string> &selected, std::string_view game,
                                 RegisteredModAdvice &out, RegisteredFailure *failure) {
    std::vector<RegisteredModObservation> rows;
    if (Error e = selectRegisteredModCopies(observations, selected, game, rows, failure))
        return e;
    std::map<std::string, std::string> packages;
    for (const auto &row : rows)
        if (!row.packageId.empty())
            packages.emplace(row.packageId, row.record.id);
    RegisteredModAdvice next;
    std::vector<ModVersionRequirement> requirements;
    for (const auto &row : rows) {
        if (!validContentIds(row.observed.softConflicts))
            return registeredFailure(failure, RegisteredFailureCode::kInvalidPackageReference,
                                     "Invalid soft conflict references", row.record.id);
        for (const auto &constraint : row.observed.versions)
            requirements.push_back({row.record.id, constraint.packageId, constraint.op, constraint.version});
        for (const auto &package : row.observed.softConflicts) {
            const auto it = packages.find(package);
            if (it != packages.end())
                next.softConflicts.push_back({row.record.id, it->second, package});
        }
    }
    if (Error e = inspectRegisteredModVersions(observations, selected, game, requirements, next.versions, failure))
        return e;
    out = std::move(next);
    return Error::success();
}

Error suggestRegisteredModOrder(const std::vector<RegisteredModObservation> &observations,
                                const std::vector<std::string> &selected, std::string_view game,
                                std::vector<ModInfo> &catalog, std::vector<std::string> &order,
                                RegisteredFailure *failure) {
    std::vector<RegisteredModObservation> rows;
    if (Error e = selectRegisteredModCopies(observations, selected, game, rows, failure))
        return e;
    std::map<std::string, size_t> packages;
    for (size_t i = 0; i < rows.size(); ++i)
        if (!rows[i].packageId.empty())
            packages.emplace(rows[i].packageId, i);
    std::vector<ModInfo> next;
    std::vector<size_t> incoming(rows.size(), 0);
    std::vector<std::vector<size_t>> dependents(rows.size());
    std::set<std::pair<size_t, size_t>> edges;
    const auto addEdge = [&](size_t first, size_t second) {
        if (edges.emplace(first, second).second) {
            dependents[first].push_back(second);
            ++incoming[second];
        }
    };
    for (size_t i = 0; i < rows.size(); ++i) {
        auto mod = rows[i].observed;
        if (!validContentIds(mod.required) || !validContentIds(mod.conflicts) || !validContentIds(mod.optional) ||
            !validContentIds(mod.before) || !validContentIds(mod.after))
            return registeredFailure(failure, RegisteredFailureCode::kInvalidPackageReference,
                                     "Invalid package references: " + mod.id, mod.id);
        for (auto &required : mod.required) {
            const auto it = packages.find(required);
            if (it == packages.end())
                return registeredFailure(failure, RegisteredFailureCode::kMissingRequiredPackage,
                                         mod.id + " requires selected package " + required, mod.id, required);
            addEdge(it->second, i);
            required = rows[it->second].record.id;
        }
        for (const auto &conflict : mod.conflicts) {
            const auto it = packages.find(conflict);
            if (it != packages.end())
                return registeredFailure(failure, RegisteredFailureCode::kHardConflict,
                                         mod.id + " conflicts with selected package " + conflict, mod.id, conflict,
                                         rows[it->second].record.id);
        }
        for (const auto &package : mod.optional) {
            const auto it = packages.find(package);
            if (it != packages.end())
                addEdge(it->second, i);
        }
        for (const auto &package : mod.before) {
            const auto it = packages.find(package);
            if (it != packages.end())
                addEdge(i, it->second);
        }
        for (const auto &package : mod.after) {
            const auto it = packages.find(package);
            if (it != packages.end())
                addEdge(it->second, i);
        }
        mod.requireRegisteredAuthorization();
        mod.conflicts.clear();
        mod.softConflicts.clear();
        mod.versions.clear();
        mod.optional.clear();
        mod.before.clear();
        mod.after.clear();
        next.push_back(std::move(mod));
    }
    std::set<size_t> ready;
    for (size_t i = 0; i < incoming.size(); ++i)
        if (incoming[i] == 0)
            ready.insert(i);
    std::vector<std::string> suggested;
    while (!ready.empty()) {
        const auto i = *ready.begin();
        ready.erase(ready.begin());
        suggested.push_back(rows[i].record.id);
        for (const auto dependent : dependents[i])
            if (--incoming[dependent] == 0)
                ready.insert(dependent);
    }
    if (suggested.size() != rows.size())
        return registeredFailure(failure, RegisteredFailureCode::kDependencyCycle, "Selected package dependency cycle");
    catalog = std::move(next);
    order = std::move(suggested);
    return Error::success();
}

RegisteredModResolution resolveRegisteredModGroup(const std::vector<RegisteredModObservation> &observations,
                                                  const std::vector<std::string> &selected, std::string_view engine,
                                                  std::string_view game) {
    RegisteredModResolution result;
    std::vector<ModInfo> catalog;
    std::vector<std::string> order;
    RegisteredModAdvice advice;
    if (Error e = suggestRegisteredModOrder(observations, selected, game, catalog, order, &result.failure)) {
        result.diagnostic = e.message;
        return result;
    }
    for (const auto &mod : catalog)
        if ((!mod.engine.empty() && mod.engine != engine) || (!mod.game.empty() && mod.game != game)) {
            result.diagnostic = "Incompatible mod: " + mod.id;
            result.failure.code = RegisteredFailureCode::kIncompatibleGame;
            result.failure.localId = mod.id;
            return result;
        }
    if (Error e = validateMods(catalog, order, engine, game)) {
        result.diagnostic = e.message;
        result.failure.code = RegisteredFailureCode::kInvalidCatalog;
        return result;
    }
    if (Error e = inspectRegisteredModAdvice(observations, selected, game, advice, &result.failure)) {
        result.diagnostic = e.message;
        return result;
    }
    result.orderChanged = order != selected;
    const bool versionWarning = std::any_of(advice.versions.begin(), advice.versions.end(), [](const auto &version) {
        return version.match != ModVersionMatch::kMatch;
    });
    result.state = RegisteredResolutionState::kReady;
    if (result.orderChanged || versionWarning || !advice.softConflicts.empty())
        result.state = RegisteredResolutionState::kReviewRequired;
    result.catalog = std::move(catalog);
    result.order = std::move(order);
    result.advice = std::move(advice);
    return result;
}

Error validateMods(const std::vector<ModInfo> &catalog, const std::vector<std::string> &enabled,
                   std::string_view engine, std::string_view game) {
    std::map<std::string, const ModInfo *> byId;
    for (const auto &mod : catalog) {
        if (!validContentId(mod.id) || !byId.emplace(mod.id, &mod).second)
            return Error::fail("Invalid or duplicate mod ID: " + mod.id);
        if (mod.kind != ContentKind::kCommunityOverlay && mod.kind != ContentKind::kNativeMod &&
            mod.kind != ContentKind::kCompatibilityPatch && mod.kind != ContentKind::kEnhancement)
            return Error::fail("Invalid community content kind: " + mod.id);
        if ((!mod.engine.empty() && !validContentId(mod.engine)) || (!mod.game.empty() && !validContentId(mod.game)))
            return Error::fail("Invalid community catalog compatibility identity: " + mod.id);
        if (!validContentIds(mod.required) || !validContentIds(mod.conflicts) || !validContentIds(mod.releases) ||
            !validContentIds(mod.editions) || !validContentIds(mod.languages) || !validContentIds(mod.components) ||
            !validContentIds(mod.capabilities))
            return Error::fail("Invalid community catalog references: " + mod.id);
    }
    std::set<std::string> active;
    for (const auto &id : enabled) {
        if (!byId.count(id))
            return Error::fail("Missing mod: " + id);
        if (!active.insert(id).second)
            return Error::fail("Repeated enabled mod: " + id);
    }
    std::set<std::string> loaded;
    for (const auto &id : enabled) {
        const auto &mod = *byId.at(id);
        if ((!mod.engine.empty() && mod.engine != engine) || (!mod.game.empty() && mod.game != game))
            return Error::fail("Incompatible mod: " + id);
        for (const auto &conflict : mod.conflicts)
            if (active.count(conflict))
                return Error::fail(id + " conflicts with " + conflict);
        for (const auto &required : mod.required) {
            if (!active.count(required))
                return Error::fail(id + " requires enabled mod " + required);
            if (!loaded.count(required))
                return Error::fail(id + " requires " + required + " earlier (order or dependency cycle)");
        }
        loaded.insert(id);
    }
    return Error::success();
}

} // namespace reluva
