// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_official.h"

#include "common/archive.h"
#include "common/content_identity.h"
#include "common/content_names.h"
#include "common/content_read.h"
#include "common/sha256.h"

#include <algorithm>
#include <fstream>
#include <limits>
#include <set>
#include <sstream>

namespace reluva {

namespace {

constexpr std::string_view kHeader = "reluva-official-layer 1";
constexpr std::string_view kManifestName = "layer.ini";
constexpr std::string_view kFilesName = "files";
// A manifest lists files, not their bytes: far below this even for a
// game's whole install.
constexpr uint64_t kManifestLimit = 16 * 1024 * 1024;

const std::map<ContentKind, std::string_view> &kindNames() {
    static const std::map<ContentKind, std::string_view> kNames = {
        {ContentKind::kBase, "base"},
        {ContentKind::kOfficialPatch, "patch"},
        {ContentKind::kOfficialExpansion, "expansion"},
        {ContentKind::kOfficialBonus, "bonus"},
    };
    return kNames;
}

bool validDigest(std::string_view digest) {
    return digest.size() == 64 && digest.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

bool validLayerName(std::string_view name) {
    return validContentName(name) && name.find('\\') == std::string_view::npos &&
           !isContentManagementName(normalizeArchiveName(name));
}

bool byNormalizedName(const OfficialLayerFile &a, const OfficialLayerFile &b) {
    return normalizeArchiveName(a.name) < normalizeArchiveName(b.name);
}

Error hashFile(const std::filesystem::path &path, uint64_t &size, std::string &digest) {
    constexpr uint64_t kChunk = 1024 * 1024;
    std::unique_ptr<ContentReader> reader;
    if (Error e = openContentReader(path, {kChunk, std::numeric_limits<uint64_t>::max()}, reader))
        return e;
    Sha256 hash;
    std::vector<uint8_t> bytes;
    for (uint64_t left = reader->size(); left != 0;) {
        const uint64_t count = std::min(left, kChunk);
        if (Error e = reader->read(count, bytes))
            return e;
        hash.update(bytes.data(), bytes.size());
        left -= count;
    }
    size = reader->size();
    digest = hash.hexDigest();
    return Error::success();
}

// Every regular file under `dir`, '/' separated as listed; links and
// anything else but folders refused.
Error listFiles(const std::filesystem::path &dir, std::vector<std::string> &out) {
    std::error_code ec;
    std::vector<std::string> names;
    for (std::filesystem::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const auto status = it->symlink_status(ec);
        if (ec)
            break;
        if (std::filesystem::is_symlink(status))
            return Error::fail("A link in an official layer: " + it->path().string());
        if (std::filesystem::is_directory(status))
            continue;
        if (!std::filesystem::is_regular_file(status))
            return Error::fail("Not a file in an official layer: " + it->path().string());
        const auto relative = it->path().lexically_relative(dir).generic_u8string();
        names.emplace_back(relative.begin(), relative.end());
    }
    if (ec)
        return Error::fail("Can't list " + dir.string() + ": " + ec.message());
    out = std::move(names);
    return Error::success();
}

std::filesystem::path namePath(const std::filesystem::path &dir, const std::string &name) {
    return dir / std::filesystem::path(std::u8string(name.begin(), name.end()));
}

} // namespace

Error validateOfficialLayerManifest(const OfficialLayerManifest &manifest) {
    if (!validContentId(manifest.id))
        return Error::fail("Invalid official layer id");
    if (!kindNames().count(manifest.kind))
        return Error::fail("Not an official layer kind: " + manifest.id);
    const bool base = manifest.kind == ContentKind::kBase;
    if (!validContentId(manifest.resultRelease) || base != manifest.sourceRelease.empty() ||
        (!base && !validContentId(manifest.sourceRelease)))
        return Error::fail("Invalid releases for official layer " + manifest.id);
    if (base && (!manifest.deletions.empty() || !manifest.renames.empty()))
        return Error::fail("A base layer has nothing below it to delete or rename: " + manifest.id);
    for (size_t i = 0; i < manifest.files.size(); ++i) {
        const auto &file = manifest.files[i];
        if (!validLayerName(file.name) || !validDigest(file.sha256))
            return Error::fail("Invalid file in official layer " + manifest.id + ": " + file.name);
        // Strictly in order, so no name twice either, whatever its case.
        if (i > 0 && !byNormalizedName(manifest.files[i - 1], file))
            return Error::fail("Official layer files out of order or twice: " + manifest.id);
    }
    std::set<std::string> deleted;
    for (const auto &name : manifest.deletions) {
        const bool folder = !name.empty() && name.back() == '/';
        if (!validContentDeletion(name) || !validLayerName(folder ? name.substr(0, name.size() - 1) : name) ||
            !deleted.insert(normalizeArchiveName(name)).second)
            return Error::fail("Invalid deletion in official layer " + manifest.id + ": " + name);
    }
    if (!std::is_sorted(manifest.deletions.begin(), manifest.deletions.end()))
        return Error::fail("Official layer deletions out of order: " + manifest.id);
    for (const auto &[from, to] : manifest.renames)
        if (!validLayerName(from) || !validLayerName(to))
            return Error::fail("Invalid rename in official layer " + manifest.id + ": " + from);
    for (const auto &[role, name] : manifest.executables)
        if (!validContentId(role) || !validLayerName(name))
            return Error::fail("Invalid executable in official layer " + manifest.id + ": " + role);
    OfficialContent changes;
    changes.id = manifest.id;
    changes.deletions.insert(manifest.deletions.begin(), manifest.deletions.end());
    changes.renames = manifest.renames;
    return validateOfficialChanges(changes);
}

std::string encodeOfficialLayerManifest(const OfficialLayerManifest &manifest) {
    std::string out(kHeader);
    out += "\nid " + manifest.id;
    const auto kind = kindNames().find(manifest.kind);
    out += "\nkind " + std::string(kind == kindNames().end() ? "" : kind->second);
    if (!manifest.sourceRelease.empty())
        out += "\nsource " + manifest.sourceRelease;
    out += "\nresult " + manifest.resultRelease;
    for (const auto &file : manifest.files)
        out += "\nfile " + std::to_string(file.size) + " " + file.sha256 + " " + file.name;
    for (const auto &name : manifest.deletions)
        out += "\ndelete " + name;
    // Names have no control characters, so a tab parts the two.
    for (const auto &[from, to] : manifest.renames)
        out += "\nrename " + from + "\t" + to;
    for (const auto &[role, name] : manifest.executables)
        out += "\nexecutable " + role + " " + name;
    return out + "\n";
}

Error decodeOfficialLayerManifest(std::string_view text, OfficialLayerManifest &out) {
    OfficialLayerManifest next;
    std::istringstream in{std::string(text)};
    std::string line;
    if (!std::getline(in, line) || line != kHeader)
        return Error::fail("Not an official layer manifest");
    while (std::getline(in, line)) {
        const auto space = line.find(' ');
        if (space == std::string::npos)
            return Error::fail("Invalid official layer line: " + line);
        const std::string key = line.substr(0, space);
        const std::string value = line.substr(space + 1);
        if (key == "id") {
            next.id = value;
        } else if (key == "kind") {
            const auto it = std::find_if(kindNames().begin(), kindNames().end(),
                                         [&](const auto &entry) { return entry.second == value; });
            if (it == kindNames().end())
                return Error::fail("Unknown official layer kind: " + value);
            next.kind = it->first;
        } else if (key == "source") {
            next.sourceRelease = value;
        } else if (key == "result") {
            next.resultRelease = value;
        } else if (key == "file") {
            const auto a = value.find(' ');
            const auto b = a == std::string::npos ? a : value.find(' ', a + 1);
            if (b == std::string::npos)
                return Error::fail("Invalid official layer file: " + value);
            const std::string size = value.substr(0, a);
            if (size.empty() || size.size() > 19 || size.find_first_not_of("0123456789") != std::string::npos)
                return Error::fail("Invalid official layer file size: " + value);
            next.files.push_back({value.substr(b + 1), std::stoull(size), value.substr(a + 1, b - a - 1)});
        } else if (key == "delete") {
            next.deletions.push_back(value);
        } else if (key == "rename") {
            const auto tab = value.find('\t');
            if (tab == std::string::npos || !next.renames.emplace(value.substr(0, tab), value.substr(tab + 1)).second)
                return Error::fail("Invalid official layer rename: " + value);
        } else if (key == "executable") {
            const auto at = value.find(' ');
            if (at == std::string::npos || !next.executables.emplace(value.substr(0, at), value.substr(at + 1)).second)
                return Error::fail("Invalid official layer executable: " + value);
        } else {
            return Error::fail("Unknown official layer line: " + line);
        }
    }
    if (Error e = validateOfficialLayerManifest(next))
        return e;
    // One text for one manifest: anything else (a key twice, lines out of
    // order, stray spaces) wasn't written by Reluva.
    if (encodeOfficialLayerManifest(next) != text)
        return Error::fail("Official layer manifest not in its canonical form: " + next.id);
    out = std::move(next);
    return Error::success();
}

std::string officialLayerToken(const OfficialLayerManifest &manifest) {
    const std::string text = encodeOfficialLayerManifest(manifest);
    Sha256 hash;
    hash.update(text.data(), text.size());
    return "sha256:" + hash.hexDigest();
}

std::filesystem::path officialLayerFiles(const std::filesystem::path &store, std::string_view id) {
    return store / std::string(id) / std::string(kFilesName);
}

OfficialContent officialContentFromLayer(const std::filesystem::path &store, const OfficialLayerManifest &manifest) {
    OfficialContent item;
    item.id = manifest.id;
    item.kind = manifest.kind;
    item.folder = officialLayerFiles(store, manifest.id);
    item.sourceRelease = manifest.sourceRelease;
    item.resultRelease = manifest.resultRelease;
    item.deletions.insert(manifest.deletions.begin(), manifest.deletions.end());
    item.renames = manifest.renames;
    item.executables = manifest.executables;
    return item;
}

OfficialLayerSource officialDeltaSource(OfficialDeltaFile file) {
    OfficialLayerSource source;
    source.name = file.name;
    source.sha256 = file.sha256;
    source.write = [file = std::move(file)](const std::filesystem::path &to) {
        uint64_t size = 0;
        std::string digest;
        if (Error e = hashFile(file.base, size, digest))
            return e;
        if (digest != file.baseSha256)
            return Error::fail(file.base.string() + " isn't the file " + file.name + "'s difference was made from");
        return applyVcdiffFile(file.base, file.delta, to, file.limits);
    };
    return source;
}

Error splitOfficialLayers(const std::filesystem::path &store, std::vector<OfficialLayerSplit> splits,
                          std::vector<OfficialLayerManifest> &out) {
    std::vector<OfficialLayerManifest> stored;
    for (auto &split : splits) {
        if (!split.plan.files.empty())
            return Error::fail("A split layer's files come from its folder: " + split.plan.id);
        for (const auto &file : split.files)
            split.plan.files.push_back({file.name, [from = file.from](const std::filesystem::path &to) {
                                            std::error_code ec;
                                            std::filesystem::copy_file(from, to, ec);
                                            return ec ? Error::fail("Can't copy " + from.string() + ": " + ec.message())
                                                      : Error::success();
                                        }});
        OfficialLayerManifest manifest;
        if (Error e = storeOfficialLayer(store, split.plan, manifest))
            return e;
        // Read back from the store before the folder's own copies go.
        OfficialLayerManifest checked;
        if (Error e = checkOfficialLayer(store, manifest.id, OfficialLayerCheck::kHashes, checked))
            return e;
        stored.push_back(std::move(manifest));
    }
    for (const auto &split : splits)
        for (const auto &file : split.files) {
            std::error_code ec;
            std::filesystem::remove(file.from, ec);
            if (ec)
                return Error::fail("Stored, but can't remove " + file.from.string() + ": " + ec.message());
            // A folder only the layer's files were in goes with them; never
            // one further up, which the game's own folder may be.
            const auto folder = file.from.parent_path();
            if (std::filesystem::is_empty(folder, ec) && !ec)
                std::filesystem::remove(folder, ec);
        }
    out = std::move(stored);
    return Error::success();
}

Error addOfficialLayers(const std::filesystem::path &store, ContentGame &game,
                        std::vector<OfficialLayerProblem> &problems) {
    std::error_code ec;
    if (!std::filesystem::exists(store, ec))
        return ec ? Error::fail("Can't read the official layers: " + ec.message()) : Error::success();
    std::vector<std::string> ids;
    if (Error e = listOfficialLayers(store, ids))
        return e;
    auto next = game;
    std::vector<OfficialLayerProblem> found;
    for (const auto &id : ids) {
        OfficialLayerManifest manifest;
        if (Error e = checkOfficialLayer(store, id, OfficialLayerCheck::kSizes, manifest)) {
            found.push_back({id, e.message});
            continue;
        }
        if (manifest.kind != ContentKind::kOfficialPatch && manifest.kind != ContentKind::kOfficialExpansion) {
            found.push_back({id, "Only patches and expansions can be chosen in a profile"});
            continue;
        }
        if (std::any_of(next.graph.transitions.begin(), next.graph.transitions.end(),
                        [&](const OfficialContent &layer) { return layer.id == id; })) {
            found.push_back({id, "The game already has a layer by this id"});
            continue;
        }
        auto added = next;
        for (const auto *release : {&manifest.sourceRelease, &manifest.resultRelease})
            if (std::none_of(added.graph.releases.begin(), added.graph.releases.end(),
                             [&](const OfficialRelease &known) { return known.id == *release; }))
                added.graph.releases.push_back({*release, {}, {}, {}});
        added.graph.transitions.push_back(officialContentFromLayer(store, manifest));
        added.evidence.layerTokens[id] = officialLayerToken(manifest);
        if (Error e = validateOfficialReleaseGraph(added.graph)) {
            found.push_back({id, e.message});
            continue;
        }
        next = std::move(added);
    }
    game = std::move(next);
    problems.insert(problems.end(), found.begin(), found.end());
    return Error::success();
}

Error officialReleaseChoices(const ContentGame &game, std::vector<OfficialReleaseChoice> &out) {
    std::vector<std::string> reachable;
    if (Error e = reachableOfficialReleases(game.graph, game.release, reachable))
        return e;
    std::vector<OfficialReleaseChoice> next{{game.release, {}}};
    for (const auto &release : reachable) {
        OfficialConfigurationProposal proposal;
        // A release the layers at hand can't make isn't offered.
        if (release == game.release || proposeOfficialConfiguration(game.graph, game.evidence, release, proposal))
            continue;
        OfficialReleaseChoice choice{release, {}};
        for (const auto &layer : proposal.configuration.layers)
            choice.layers.push_back(layer.id);
        next.push_back(std::move(choice));
    }
    out = std::move(next);
    return Error::success();
}

Error storeOfficialLayer(const std::filesystem::path &store, const OfficialLayerPlan &plan,
                         OfficialLayerManifest &out) {
    OfficialLayerManifest next{plan.id, plan.kind,      plan.sourceRelease, plan.resultRelease,
                               {},      plan.deletions, plan.renames,       plan.executables};
    std::sort(next.deletions.begin(), next.deletions.end());
    // The names checked before anything is written where they say.
    std::set<std::string> names;
    for (const auto &source : plan.files)
        if (!validLayerName(source.name) || !source.write || !names.insert(normalizeArchiveName(source.name)).second)
            return Error::fail("Invalid file for official layer " + plan.id + ": " + source.name);
    {
        OfficialLayerManifest shape = next;
        if (Error e = validateOfficialLayerManifest(shape))
            return e;
    }
    std::error_code ec;
    std::filesystem::create_directories(store, ec);
    if (ec)
        return Error::fail("Can't make " + store.string() + ": " + ec.message());
    std::string stageId;
    if (Error e = newContentIdentity(stageId))
        return e;
    const auto stage = store / (".rms-stage-" + stageId);
    struct Cleanup {
        std::filesystem::path path;
        ~Cleanup() {
            std::error_code ignored;
            if (!path.empty())
                std::filesystem::remove_all(path, ignored);
        }
    } cleanup{stage};
    const auto files = stage / std::string(kFilesName);
    if (!std::filesystem::create_directories(files, ec) || ec)
        return Error::fail("Can't make " + files.string());

    for (const auto &source : plan.files) {
        const auto to = namePath(files, source.name);
        std::filesystem::create_directories(to.parent_path(), ec);
        if (ec)
            return Error::fail("Can't make " + to.parent_path().string() + ": " + ec.message());
        if (Error e = source.write(to))
            return Error::fail(source.name + ": " + e.message);
        OfficialLayerFile file{source.name, 0, {}};
        if (Error e = hashFile(to, file.size, file.sha256))
            return Error::fail(source.name + ": " + e.message);
        if (source.sha256 && *source.sha256 != file.sha256)
            return Error::fail(source.name + " isn't the file " + plan.id + " has (its SHA-256 differs)");
        next.files.push_back(std::move(file));
    }
    std::sort(next.files.begin(), next.files.end(), byNormalizedName);
    if (Error e = validateOfficialLayerManifest(next))
        return e;
    // Nothing the sources wrote but the files they were asked for.
    std::vector<std::string> written;
    if (Error e = listFiles(files, written))
        return e;
    if (written.size() != next.files.size())
        return Error::fail("Official layer " + plan.id + " was given files it didn't ask for");
    {
        std::ofstream manifest(stage / std::string(kManifestName), std::ios::binary);
        manifest << encodeOfficialLayerManifest(next);
        if (!manifest.flush())
            return Error::fail("Can't write the manifest of official layer " + plan.id);
    }

    const auto final = store / plan.id;
    if (std::filesystem::exists(std::filesystem::symlink_status(final, ec))) {
        OfficialLayerManifest existing;
        if (Error e = checkOfficialLayer(store, plan.id, OfficialLayerCheck::kHashes, existing))
            return Error::fail("Official layer " + plan.id + " is already stored, damaged: " + e.message);
        if (existing != next)
            return Error::fail("Official layer " + plan.id + " is already stored with other files");
        out = std::move(existing);
        return Error::success();
    }
    std::filesystem::rename(stage, final, ec);
    if (ec)
        return Error::fail("Can't put official layer " + plan.id + " in place: " + ec.message());
    cleanup.path.clear();
    out = std::move(next);
    return Error::success();
}

Error checkOfficialLayer(const std::filesystem::path &store, std::string_view id, OfficialLayerCheck check,
                         OfficialLayerManifest &out) {
    if (!validContentId(id) || isContentStageName(id))
        return Error::fail("Invalid official layer id");
    const auto dir = store / std::string(id);
    std::vector<uint8_t> bytes;
    if (Error e = readContentFile(dir / std::string(kManifestName), kManifestLimit, bytes))
        return Error::fail("Official layer " + std::string(id) + ": " + e.message);
    OfficialLayerManifest manifest;
    if (Error e = decodeOfficialLayerManifest(
            std::string_view(reinterpret_cast<const char *>(bytes.data()), bytes.size()), manifest))
        return e;
    if (manifest.id != id)
        return Error::fail("Official layer " + std::string(id) + " says it is " + manifest.id);
    // Its manifest and its files, nothing else.
    std::error_code ec;
    for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
        const auto name = it->path().filename();
        if (name != std::string(kManifestName) && name != std::string(kFilesName))
            return Error::fail("Official layer " + std::string(id) + " has more than it stored: " + name.string());
    }
    if (ec)
        return Error::fail("Can't list official layer " + std::string(id) + ": " + ec.message());
    const auto files = dir / std::string(kFilesName);
    std::vector<std::string> found;
    if (std::filesystem::exists(files, ec))
        if (Error e = listFiles(files, found))
            return e;
    std::vector<std::string> listed;
    for (const auto &file : manifest.files)
        listed.push_back(file.name);
    std::sort(found.begin(), found.end());
    std::sort(listed.begin(), listed.end());
    if (found != listed)
        return Error::fail("Official layer " + std::string(id) + "'s files aren't the ones it stored");
    for (const auto &file : manifest.files) {
        const auto path = namePath(files, file.name);
        if (check == OfficialLayerCheck::kSizes) {
            const auto size = std::filesystem::file_size(path, ec);
            if (ec || size != file.size)
                return Error::fail("Official layer " + std::string(id) + ": " + file.name + " changed size");
            continue;
        }
        uint64_t size = 0;
        std::string digest;
        if (Error e = hashFile(path, size, digest))
            return Error::fail("Official layer " + std::string(id) + ": " + file.name + ": " + e.message);
        if (size != file.size || digest != file.sha256)
            return Error::fail("Official layer " + std::string(id) + ": " + file.name + " changed");
    }
    out = std::move(manifest);
    return Error::success();
}

Error listOfficialLayers(const std::filesystem::path &store, std::vector<std::string> &out) {
    std::vector<std::string> ids;
    std::error_code ec;
    if (!std::filesystem::exists(store, ec)) {
        out.clear();
        return Error::success();
    }
    for (std::filesystem::directory_iterator it(store, ec), end; !ec && it != end; it.increment(ec)) {
        const auto name = it->path().filename().string();
        if (validContentId(name) && !isContentStageName(name) && it->is_directory(ec) &&
            std::filesystem::is_regular_file(it->path() / std::string(kManifestName), ec))
            ids.push_back(name);
    }
    if (ec)
        return Error::fail("Can't list " + store.string() + ": " + ec.message());
    std::sort(ids.begin(), ids.end());
    out = std::move(ids);
    return Error::success();
}

} // namespace reluva
