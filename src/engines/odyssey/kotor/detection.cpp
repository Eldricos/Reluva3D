// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/odyssey/kotor/detection.h"

#include "common/fs.h"
#include "common/verify.h"
#include "engines/odyssey/formats/erf_archive.h"
#include "engines/odyssey/formats/key.h"
#include "engines/odyssey/formats/resource_type.h"
#include "engines/odyssey/formats/rim_archive.h"
#include "engines/odyssey/formats/talk_table.h"

#include <algorithm>
#include <cctype>
#include <memory>

namespace reluva::odyssey::kotor {

namespace {

// The program, the key and the string table as the US retail CDs install
// them; the CDs' cabinet gives the same sizes (data1.hdr's game group).
const std::vector<GameVariant> kReleases = {
    {kGameId,
     kName,
     "en",
     "windows",
     {{"swkotor.exe", "45e8c8e1c029df5ab2ca945e64a98bb0", 5513216},
      {"chitin.key", "c96db67163b55cc1548fb86278e7fc28", 569239},
      {"dialog.tlk", "cacacd2ab8f7b4f6f0702efd13b2cf6a", 5384104}}},
};

// The 1.03 patch, the digital releases and other languages' may differ in
// any of the three; none is to hand, so they're known by the names alone.
const std::vector<GameVariant> kOtherReleases = {
    {kGameId,
     std::string(kName) + " (unknown release)",
     "",
     "windows",
     {{"swkotor.exe", "", -1}, {"chitin.key", "", -1}, {"dialog.tlk", "", -1}}},
};

// The folders the game reads archives from, as its aliases name them by
// default (formats/resources.md), with the kinds it reads there and how
// many the US 1.0 has of them (formats/files.md).
struct ArchiveFolder {
    const char *folder;
    std::vector<std::string> rims;
    std::vector<std::string> erfs;
    size_t release;
};

const ArchiveFolder kArchiveFolders[] = {
    {"modules", {".rim"}, {".mod", ".erf"}, 234},
    {"rims", {".rim"}, {}, 12},
    {"lips", {}, {".mod"}, 123},
    {"TexturePacks", {}, {".erf"}, 4},
};

// What start-up opens whatever the options: what every area shares
// (0x5f4faf), and the texture packs, the interface's and the three a
// Texture Quality picks between (texpacks.2da).
const char *const kStartUp[] = {
    "rims/global.rim",
    "TexturePacks/swpc_tex_gui.erf",
    "TexturePacks/swpc_tex_tpa.erf",
    "TexturePacks/swpc_tex_tpb.erf",
    "TexturePacks/swpc_tex_tpc.erf",
};

std::string lower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    return s;
}

// `test` run on `name` too, after its check's own, so the file is named
// once.
void alsoTest(std::vector<FileCheck> &checks, const std::string &name, const FileTest &test) {
    const auto it =
        std::find_if(checks.begin(), checks.end(), [&](const FileCheck &check) { return check.name == name; });
    if (it == checks.end()) {
        checks.push_back({name, test});
        return;
    }
    it->test = [first = it->test, test](const std::filesystem::path &file) {
        std::string why = first ? first(file) : std::string();
        return why.empty() ? test(file) : why;
    };
}

// A BIF read as the key names its resources: each one's index inside its
// table and its bytes there. The BIF, not the key, is named when one isn't.
FileTest bifTest(const std::shared_ptr<const KeyFile> &key, uint32_t index) {
    return [key, index](const std::filesystem::path &file) -> std::string {
        BIFFile bif;
        if (Error err = bif.open(file))
            return err.message.empty() ? "can't be opened" : err.message;
        std::vector<uint8_t> bytes;
        for (const KeyFile::Resource &r : key->resources())
            if (r.bif() == index)
                if (Error err = bif.read(r.index(), bytes))
                    return resourceName(r.resref, r.type) + " can't be read: " + err.message;
        return {};
    };
}

// A module is an area's RIM and its _s RIM, both in modules/ (rim.md): a
// check for the other of each pair found, so one left alone is named.
std::vector<FileCheck> modulePairs(const std::filesystem::path &dir) {
    std::vector<FileCheck> out;
    const auto folder = fs::findDirectory(dir, "modules");
    if (!folder)
        return out;
    std::vector<std::string> names;
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator(*folder, ec))
        if (entry.is_regular_file(ec))
            names.push_back(lower(entry.path().filename().string()));
    std::stable_sort(names.begin(), names.end());
    for (const std::string &name : names) {
        if (name.size() < 4 || name.compare(name.size() - 4, 4, ".rim") != 0)
            continue;
        const std::string stem = name.substr(0, name.size() - 4);
        const bool shared = stem.size() > 2 && stem.compare(stem.size() - 2, 2, "_s") == 0;
        out.push_back({"modules/" + (shared ? stem.substr(0, stem.size() - 2) : stem + "_s") + ".rim", {}});
    }
    return out;
}

// How many archives of its kinds a folder holds.
size_t countIn(const std::filesystem::path &dir, const ArchiveFolder &folder) {
    const FileTest none;
    return filesIn(dir, folder.folder, folder.rims, none).size() +
           filesIn(dir, folder.folder, folder.erfs, none).size();
}

} // namespace

const std::vector<GameVariant> &releases() {
    return kReleases;
}

const std::vector<GameVariant> &otherReleases() {
    return kOtherReleases;
}

std::vector<DetectedGame> detect(const std::string &engineId, const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kReleases, dir);
    if (found.empty())
        found = detectFromTable(engineId, kOtherReleases, dir);
    return found;
}

bool knownRelease(const std::filesystem::path &dir) {
    return !detectFromTable(kGameId, kReleases, dir).empty();
}

Error verifyGameFiles(const std::filesystem::path &dir) {
    std::vector<FileCheck> checks = releaseChecks(kReleases, kOtherReleases, kGameId, dir);
    alsoTest(checks, "dialog.tlk", opensTest<TalkTable>());
    alsoTest(checks, "chitin.key", opensTest<KeyFile>());
    // The BIFs by the key's names for them, so a missing one is named
    // itself; a key that won't open is named by its own check.
    auto key = std::make_shared<KeyFile>();
    if (const auto keyPath = fs::findFile(dir, "chitin.key"); keyPath && !key->open(*keyPath))
        for (uint32_t i = 0; i < key->bifs().size(); ++i) {
            std::string name = key->bifs()[i].name;
            std::replace(name.begin(), name.end(), '\\', '/');
            checks.push_back({name, bifTest(key, i)});
        }
    for (const char *name : kStartUp)
        checks.push_back({name, {}});
    for (FileCheck &check : modulePairs(dir))
        checks.push_back(std::move(check));
    for (const ArchiveFolder &folder : kArchiveFolders) {
        for (FileCheck &check : filesIn(dir, folder.folder, folder.rims, archiveTest<RIMArchive>()))
            checks.push_back(std::move(check));
        for (FileCheck &check : filesIn(dir, folder.folder, folder.erfs, archiveTest<ERFArchive>()))
            checks.push_back(std::move(check));
    }
    const Error files = verifyFiles(dir, checks);
    // A release Reluva knows has all its archives: one gone whole from a
    // folder is missed by the checks above, which find what's there.
    std::string missing;
    if (knownRelease(dir))
        for (const ArchiveFolder &folder : kArchiveFolders)
            if (const size_t found = countIn(dir, folder); found < folder.release)
                missing += "\n" + std::string(folder.folder) + ": " + std::to_string(found) + " archives, not the " +
                           std::to_string(folder.release) + " of the release";
    if (missing.empty())
        return files;
    const std::string folders = "Folders without all the release's archives:" + missing;
    return Error::fail(files ? files.message + "\n" + folders : folders);
}

} // namespace reluva::odyssey::kotor
