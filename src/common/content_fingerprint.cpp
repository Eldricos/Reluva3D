// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/content_fingerprint.h"

#include "common/content_official.h"
#include "common/mod_directory_archive.h"
#include "common/sha256.h"

#include <algorithm>
#include <map>
#include <memory>
#include <utility>

namespace reluva {

namespace {

// Changes whenever what goes into a digest does, so an older Reluva's
// fingerprint never equals a newer one's by chance.
constexpr std::string_view kFingerprintSchema = "reluva-content-fingerprint 1";

// Each field with its length first, so no two inputs hash the same text.
void field(Sha256 &hash, std::string_view text) {
    const auto length = std::to_string(text.size()) + ":";
    hash.update(length.data(), length.size());
    hash.update(text.data(), text.size());
}

const char *kindName(ContentKind kind) {
    switch (kind) {
    case ContentKind::kBase:
        return "base";
    case ContentKind::kOfficialPatch:
        return "patch";
    case ContentKind::kOfficialExpansion:
        return "expansion";
    case ContentKind::kOfficialBonus:
        return "bonus";
    case ContentKind::kCommunityOverlay:
        return "overlay";
    case ContentKind::kNativeMod:
        return "native";
    case ContentKind::kCompatibilityPatch:
        return "compatibility";
    case ContentKind::kEnhancement:
        return "enhancement";
    case ContentKind::kTranslation:
        return "translation";
    }
    return "unknown";
}

// Every file's name, size and SHA-256, read through the archive's own
// checks (no links, the manifest left out); `total` is what may still be read.
Error hashFolder(const std::filesystem::path &folder, ContentReadBudget budget, uint64_t &total, Sha256 &hash) {
    ModDirectoryArchive archive;
    if (Error e = archive.open(folder, total))
        return e;
    auto names = archive.list();
    std::sort(names.begin(), names.end());
    for (const auto &name : names) {
        std::unique_ptr<ContentReader> reader;
        if (Error e = archive.openReader(name, {budget.perRead, total}, reader))
            return e;
        const uint64_t size = reader->size();
        Sha256 file;
        std::vector<uint8_t> piece;
        while (reader->position() < size) {
            piece.clear();
            if (Error e = reader->read(std::min(budget.perRead, size - reader->position()), piece))
                return Error::fail(name + ": " + e.message);
            file.update(piece.data(), piece.size());
        }
        total -= size;
        field(hash, name);
        field(hash, std::to_string(size));
        field(hash, file.hexDigest());
    }
    return Error::success();
}

// What an official layer changes below it.
void hashChanges(const OfficialContent &layer, Sha256 &hash) {
    field(hash, kindName(layer.kind));
    field(hash, layer.sourceRelease);
    field(hash, layer.resultRelease);
    std::vector<std::string> deletions(layer.deletions.begin(), layer.deletions.end());
    std::sort(deletions.begin(), deletions.end());
    field(hash, std::to_string(deletions.size()));
    for (const auto &name : deletions)
        field(hash, name);
    field(hash, std::to_string(layer.renames.size()));
    for (const auto &[from, to] : layer.renames) {
        field(hash, from);
        field(hash, to);
    }
    field(hash, std::to_string(layer.executables.size()));
    for (const auto &[role, name] : layer.executables) {
        field(hash, role);
        field(hash, name);
    }
}

// A stored layer by its manifest, whose file digests were checked when it
// was stored and whose sizes are checked here, so its bytes aren't read
// again; the store's ID for it is left out, being only that store's name.
// A layer from elsewhere by its files.
Error hashOfficial(const OfficialContent &layer, ContentReadBudget budget, uint64_t &total, std::string &digest) {
    Sha256 hash;
    hashChanges(layer, hash);
    const auto store = layer.folder.parent_path().parent_path();
    if (!layer.folder.empty() && officialLayerFiles(store, layer.id) == layer.folder) {
        OfficialLayerManifest manifest;
        if (Error e = checkOfficialLayer(store, layer.id, OfficialLayerCheck::kSizes, manifest))
            return e;
        field(hash, "stored");
        field(hash, std::to_string(manifest.files.size()));
        for (const auto &file : manifest.files) {
            field(hash, normalizeArchiveName(file.name));
            field(hash, std::to_string(file.size));
            field(hash, file.sha256);
        }
    } else if (!layer.folder.empty()) {
        field(hash, "files");
        if (Error e = hashFolder(layer.folder, budget, total, hash))
            return Error::fail("Official layer " + layer.id + ": " + e.message);
    }
    digest = hash.hexDigest();
    return Error::success();
}

Error hashMod(const ContentFingerprintFolder &mod, ContentReadBudget budget, uint64_t &total, std::string &digest) {
    Sha256 hash;
    field(hash, kindName(mod.kind));
    if (Error e = hashFolder(mod.folder, budget, total, hash))
        return Error::fail(mod.label + ": " + e.message);
    digest = hash.hexDigest();
    return Error::success();
}

struct Inputs {
    std::string_view engine;
    std::string_view game;
    const std::vector<OfficialContent> *official = nullptr;
    std::vector<ContentFingerprintFolder> mods;
    // Normalized name to the chosen mod's place in `mods`, or -1 for the release.
    std::map<std::string, long> choices;
    std::vector<std::string> code; // each approved file's SHA-256, sorted
};

Error fingerprint(const Inputs &in, ContentReadBudget budget, ContentFingerprint &out) {
    if (budget.perRead == 0)
        return Error::fail("A fingerprint needs to read something at a time");
    uint64_t total = budget.total;
    ContentFingerprint next;
    for (const auto &layer : *in.official) {
        std::string digest;
        if (Error e = hashOfficial(layer, budget, total, digest))
            return e;
        next.parts.push_back({"official", layer.id, digest});
    }
    for (const auto &mod : in.mods) {
        std::string digest;
        if (Error e = hashMod(mod, budget, total, digest))
            return e;
        next.parts.push_back({"mod", mod.label, digest});
    }
    if (!in.choices.empty()) {
        Sha256 hash;
        for (const auto &[name, place] : in.choices) {
            field(hash, name);
            field(hash, place < 0 ? "release" : std::to_string(place));
        }
        next.parts.push_back({"choices", std::to_string(in.choices.size()) + " chosen files", hash.hexDigest()});
    }
    if (!in.code.empty()) {
        Sha256 hash;
        for (const auto &digest : in.code)
            field(hash, digest);
        next.parts.push_back({"code", std::to_string(in.code.size()) + " approved files", hash.hexDigest()});
    }
    Sha256 hash;
    field(hash, kFingerprintSchema);
    field(hash, in.engine);
    field(hash, in.game);
    for (const auto &part : next.parts) {
        field(hash, part.role);
        field(hash, part.digest);
    }
    next.digest = hash.hexDigest();
    out = std::move(next);
    return Error::success();
}

} // namespace

Error fingerprintContentSession(const ContentSession &session, ContentFingerprint &out, ContentReadBudget budget) {
    const auto &plan = session.plan();
    Inputs in{plan.engine(), plan.game(), &plan.officialContent(), {}, {}, session.approvedCodeDigests()};
    std::map<std::string, long> places;
    for (const auto &mod : plan.mountedMods()) {
        places[mod.id] = long(in.mods.size());
        in.mods.push_back({mod.name.empty() ? mod.id : mod.name, mod.kind, session.folder(mod.id)});
    }
    for (const auto &[name, id] : plan.resourceChoices()) {
        if (id.empty()) {
            in.choices[name] = -1;
        } else if (const auto it = places.find(id); it != places.end()) {
            in.choices[name] = it->second;
        }
        // A mod not mounted (a native mod not selected) supplies nothing,
        // so its choice changes nothing.
    }
    return fingerprint(in, budget, out);
}

Error fingerprintGameContent(std::string_view engine, std::string_view game,
                             const std::vector<OfficialContent> &official,
                             const std::vector<ContentFingerprintFolder> &mods, ContentFingerprint &out,
                             ContentReadBudget budget) {
    return fingerprint({engine, game, &official, mods, {}, {}}, budget, out);
}

} // namespace reluva
