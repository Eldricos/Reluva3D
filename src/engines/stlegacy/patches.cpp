// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The official patches' files (docs/engines/stlegacy/systems/game-files.md,
// Patches).

#include "engines/stlegacy/patches.h"

#include "common/cabinet.h"
#include "common/installshield_launcher.h"
#include "common/md5.h"
#include "common/msi.h"

#include <map>

namespace reluva::stlegacy {

namespace {

// The patches' databases' ProductCodes: one product each, not an upgrade
// of 1.0's, so the database tells which patch it is.
struct Known {
    const char *product;
    const char *version;
};
const Known kPatches[] = {
    {"{CF937220-C6A5-438F-AB5C-8C7CD5F6DEA3}", "1.1"},
    {"{A0595C97-DB17-429D-AB24-8594019B9A6C}", "1.2"},
};
const char *const kInstallDirectory = "INSTALLDIR";
// The patches' databases are under 2 MB; anything far larger isn't one.
constexpr uint32_t kLargestDatabase = 64u << 20;

} // namespace

Error readPatch(const std::filesystem::path &exe, Patch &out) {
    out = Patch{};
    InstallShieldLauncher launcher;
    if (readInstallShieldLauncher(exe, launcher))
        return Error::fail("Not one of the game's official patches (STL_patch_v1.1.exe or STLegacyv1.2.exe)");
    long database = -1;
    for (size_t i = 0; i < launcher.files.size(); ++i) {
        const std::string &name = launcher.files[i].name;
        if (name.size() > 4 && name.compare(name.size() - 4, 4, ".msi") == 0) {
            if (database >= 0)
                return Error::fail("The patch carries more than one setup");
            database = long(i);
        }
    }
    if (database < 0 || launcher.files[size_t(database)].size > kLargestDatabase)
        return Error::fail("Not one of the game's official patches (STL_patch_v1.1.exe or STLegacyv1.2.exe)");
    std::vector<uint8_t> bytes;
    if (Error e = extractInstallShieldLauncherFile(launcher, size_t(database), bytes))
        return e;
    MsiDatabase db;
    if (Error e = db.open(std::move(bytes)))
        return Error::fail("The patch's setup can't be read: " + e.message);
    const std::optional<std::string> product = db.property("ProductCode");
    for (const Known &k : kPatches)
        if (product == k.product)
            out.version = k.version;
    if (out.version.empty())
        return Error::fail("Not one of the game's official patches, 1.1 or 1.2, that Reluva knows");

    std::vector<MsiFile> installed;
    size_t elsewhere = 0;
    if (Error e = msiInstalledFiles(db, kInstallDirectory, installed, &elsewhere))
        return e;
    if (elsewhere != 0 || installed.empty())
        return Error::fail("The patch's setup installs files where the patches seen don't");
    std::map<std::string, std::array<uint8_t, 16>> hashes;
    if (Error e = msiFileHashes(db, hashes))
        return e;
    std::vector<MsiMedia> media;
    if (Error e = msiMedia(db, media))
        return e;
    std::vector<CabinetVolume> volumes;
    for (const MsiMedia &m : media) {
        // "#Data1.cab": a stream of the database.
        if (!m.cabinet.starts_with('#'))
            return Error::fail("The patch's setup keeps its files in a way the patches seen don't");
        auto stream = std::make_shared<std::vector<uint8_t>>();
        if (Error e = db.stream(m.cabinet.substr(1), *stream))
            return Error::fail("The patch's setup lacks its cabinet " + m.cabinet.substr(1));
        const uint64_t size = stream->size();
        volumes.push_back({m.cabinet.substr(1), exe, std::nullopt, 0, size, std::move(stream)});
    }
    auto set = std::make_shared<CabinetSet>();
    if (Error e = readCabinetSet(std::move(volumes), *set))
        return e;
    std::map<std::string, size_t> inCabinet;
    for (size_t i = 0; i < set->files.size(); ++i)
        inCabinet.emplace(set->files[i].name, i);
    for (const MsiFile &f : installed) {
        const auto at = inCabinet.find(f.key);
        if (at == inCabinet.end())
            return Error::fail("The patch's cabinet lacks its " + f.path);
        auto contents = std::make_shared<std::vector<uint8_t>>();
        if (Error e = extractCabinetFile(set, at->second, *contents))
            return e;
        Patch::File file{f.path, contents, std::nullopt};
        // An empty file's hash is all zeros (the DVD's setup has one), not the MD5 of nothing.
        if (const auto hash = hashes.find(f.key); hash != hashes.end() && hash->second != std::array<uint8_t, 16>{})
            file.md5 = hash->second;
        bool whole = contents->size() == f.size;
        if (whole && file.md5) {
            Md5 md5;
            md5.update(contents->data(), contents->size());
            whole = md5.digest() == *file.md5;
        }
        if (!whole)
            return Error::fail("The patch's " + f.path + " isn't as its setup lists it: the patch is damaged");
        out.files.push_back(std::move(file));
    }
    return Error::success();
}

} // namespace reluva::stlegacy
