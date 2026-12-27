// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Star Trek: Legacy, and importing it from an installed folder
// or its DVD, the official patches applied as it's copied
// (docs/engines/stlegacy/systems/game-files.md).

#include "engines/stlegacy/detection.h"

#include "common/cabinet.h"
#include "common/fs.h"
#include "common/iso9660.h"
#include "common/msi.h"
#include "common/stream.h"
#include "engines/stlegacy/patches.h"

#include <algorithm>
#include <map>
#include <memory>
#include <optional>
#include <system_error>

namespace reluva::stlegacy {

namespace {

const char *const kName = "Star Trek: Legacy";
const char *const kProgram = "Legacy.exe";
const char *const kNetwork = "NetworkManager.dll";
const char *const kDatabase = "db.pak";
// The setup's EnglishOnly component's one file: what tells the English edition.
const char *const kEnglish = "I AM AN ENGLISH FILE.txt";
// Microsoft's DirectX setup, which the game's setup runs once it has copied the game.
const char *const kDirectX = "DirectX";
// The DVD's Windows Installer database and the first of its two cabinets.
const char *const kDvdDatabase = "Star Trek Legacy.msi";
const char *const kDvdCabinet = "Data1.cab";

/** A release, and the version the launcher shows for it. */
struct Release {
    const char *version;
    GameVariant variant;
};

// The patches replace the program, and 1.2 the network library too; none
// changes db.pak. 1.1's and 1.2's programs have one size, so their hashes
// tell them apart. The version resource is 43.0.0.0 in all three.
const std::vector<Release> kReleases = {
    {"1.0",
     {kGameId,
      "Star Trek: Legacy (English 1.0)",
      "en",
      "windows",
      {{kProgram, "ba69137eba0564162f2423c8f58da575", 3592192},
       {kNetwork, "c18b1c707dee93163cd975c7b3e1e829", 335872},
       {kDatabase, "4cdad12df4644099dd6f3957e2ed3e66", 2586851},
       {kEnglish, "ff6da2a496bc0d5566098c06ea6929dd", 44}}}},
    {"1.1",
     {kGameId,
      "Star Trek: Legacy (English 1.1)",
      "en",
      "windows",
      {{kProgram, "b2dfae81f32f005ebdd31ec389fc3116", 3584000},
       {kNetwork, "c18b1c707dee93163cd975c7b3e1e829", 335872},
       {kDatabase, "4cdad12df4644099dd6f3957e2ed3e66", 2586851},
       {kEnglish, "ff6da2a496bc0d5566098c06ea6929dd", 44}}}},
    {"1.2",
     {kGameId,
      "Star Trek: Legacy (English 1.2)",
      "en",
      "windows",
      {{kProgram, "eb87e13e6fcba4f018afdad77a9f45d8", 3584000},
       {kNetwork, "b898dab051d2dd289cf9246946159c0a", 278528},
       {kDatabase, "4cdad12df4644099dd6f3957e2ed3e66", 2586851},
       {kEnglish, "ff6da2a496bc0d5566098c06ea6929dd", 44}}}},
};

// The same game by its files' names alone, for releases not in kReleases
// (the German edition, Direct2Drive's download, a changed file): used only
// when none of those matches, so that a known release is never offered twice.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Star Trek: Legacy (unknown release)",
     "",
     "windows",
     {{kProgram, "", -1}, {kNetwork, "", -1}, {kDatabase, "", -1}}},
};

// The setup's folder the game is installed to, as its Directory table names it.
const char *const kInstallDirectory = "INSTALLDIR";
// The DVD's database's ProductCode: English 1.0's, the only edition seen.
const char *const kDvdProduct = "{287A4E96-AC57-4A19-9B51-C5EED2EAB382}";
// The DVD's database is 2.5 MB; anything far larger isn't it.
constexpr uint64_t kLargestDatabase = 64u << 20;

// The DVD: a folder of its files (the drive, or a copy of it), or its image.
class Dvd {
public:
    // Its files by their names, in any case: in `source`, in the image
    // `source` is, or in an image in the folder `source`. By Joliet's names
    // where the image has them: "Star Trek Legacy.msi" isn't a legal ISO
    // 9660 name, so a conforming disc's primary volume has another.
    bool open(const std::filesystem::path &source) {
        std::error_code ec;
        if (std::filesystem::is_directory(source, ec)) {
            if (fs::findFile(source, kDvdDatabase) && fs::findFile(source, kDvdCabinet)) {
                _folder = source;
                return true;
            }
            for (const std::filesystem::path &image : discImagesIn(source))
                if (openImage(image))
                    return true;
            return false;
        }
        return std::filesystem::is_regular_file(source, ec) && openImage(source);
    }

    // A file of the DVD whole, up to `limit` bytes.
    Error read(const std::string &name, std::vector<uint8_t> &out, uint64_t limit) const {
        if (_image) {
            const IsoFile *f = _image->find(name);
            if (!f)
                return Error::fail("The DVD has no " + name);
            return _image->readAll(*f, out, limit);
        }
        const auto path = fs::findFile(_folder, name);
        std::error_code ec;
        if (!path || std::filesystem::file_size(*path, ec) > limit || ec || !readFile(*path, out))
            return Error::fail("Couldn't read the DVD's " + name);
        return Error::success();
    }

    // A cabinet of the DVD; none if it isn't there.
    std::optional<CabinetVolume> cabinet(const std::string &name) const {
        if (_image) {
            const IsoFile *f = _image->find(name);
            if (!f)
                return std::nullopt;
            return CabinetVolume{name, _image->track().file, _image->track(), f->sector, f->size, nullptr};
        }
        const auto path = fs::findFile(_folder, name);
        std::error_code ec;
        const uint64_t size = path ? std::filesystem::file_size(*path, ec) : 0;
        if (!path || ec)
            return std::nullopt;
        return CabinetVolume{name, *path, std::nullopt, 0, size, nullptr};
    }

private:
    bool openImage(const std::filesystem::path &file) {
        auto image = std::make_shared<IsoImage>();
        if (image->openFile(file, IsoImage::Names::kLong) || !image->find(kDvdDatabase) || !image->find(kDvdCabinet))
            return false;
        _image = std::move(image);
        return true;
    }

    std::filesystem::path _folder;
    std::shared_ptr<const IsoImage> _image;
};

bool inDirectX(const std::string &path) {
    return fs::toLower(path).starts_with(fs::toLower(std::string(kDirectX)) + "/");
}

// The release a plan imports, by its description; null for an unknown one.
const Release *releaseOf(const ImportPlan &plan) {
    for (const Release &r : kReleases)
        if (plan.game.description == r.variant.description)
            return &r;
    return nullptr;
}

// A known release's plan offers the patches after it; there are no expansions.
void offerPatches(ImportPlan &plan) {
    const Release *release = releaseOf(plan);
    plan.addFolderLabel.clear();
    if (!release || release == &kReleases.back()) {
        plan.addPatchLabel.clear();
        return;
    }
    plan.addPatchLabel = "Add Patch...";
    plan.addPatchTooltip = "Apply an official patch (STL_patch_v1.1.exe, STLegacyv1.2.exe) as the game is copied";
}

// `patch`'s files in `plan` over the release's, in the plan's spelling of
// their folders, from the bytes taken out of it.
bool applyPatch(ImportPlan &plan, const Patch &patch, const std::filesystem::path &exe, std::string &message) {
    const Release *release = releaseOf(plan);
    if (!release) {
        message = "Reluva applies the official patches only to the English releases it knows";
        return false;
    }
    if (std::string(release->version) >= patch.version) {
        message =
            std::string("the game is ") + release->version + " already: patch " + patch.version + " would add nothing";
        return false;
    }
    // Each folder's spelling in the plan, by its name in lower case.
    std::map<std::string, std::string> folders;
    for (const ImportPlan::File &f : plan.files)
        for (size_t slash = f.to.find('/'); slash != std::string::npos; slash = f.to.find('/', slash + 1))
            folders.emplace(fs::toLower(f.to.substr(0, slash)), f.to.substr(0, slash));
    for (const Patch::File &f : patch.files) {
        std::string to = f.path;
        const size_t slash = to.rfind('/');
        if (slash != std::string::npos)
            if (const auto it = folders.find(fs::toLower(to.substr(0, slash))); it != folders.end())
                to = it->second + to.substr(slash);
        const std::string lower = fs::toLower(to);
        std::erase_if(plan.files, [&](const ImportPlan::File &g) { return fs::toLower(g.to) == lower; });
        ImportPlan::File file{exe, to, f.contents->size()};
        file.contents = f.contents;
        plan.files.push_back(std::move(file));
    }
    for (const Release &r : kReleases)
        if (patch.version == r.version)
            plan.game.description = r.variant.description;
    plan.notes.push_back("Patch " + patch.version + " (" + exe.filename().string() + "): its " +
                         std::to_string(patch.files.size()) +
                         " files are taken out of it and laid over the game's, as its setup installs them. Nothing "
                         "of the patch is run.");
    offerPatches(plan);
    return true;
}

// The DVD's files as its setup installs them, but for DirectX/, each to be
// taken out of the cabinets in the set's order; the release from the
// database's product.
Error planDvd(ImportPlan &plan, const std::string &engineId, const Dvd &dvd) {
    std::vector<uint8_t> bytes;
    if (Error e = dvd.read(kDvdDatabase, bytes, kLargestDatabase))
        return e;
    MsiDatabase db;
    if (Error e = db.open(std::move(bytes)))
        return e;
    std::vector<MsiFile> installed;
    if (Error e = msiInstalledFiles(db, kInstallDirectory, installed))
        return e;
    std::vector<MsiMedia> media;
    if (Error e = msiMedia(db, media))
        return e;
    std::vector<CabinetVolume> volumes;
    for (const MsiMedia &m : media) {
        if (m.cabinet.empty() || m.cabinet.starts_with('#'))
            return Error::fail("The DVD's setup keeps its files in a way the DVD seen doesn't");
        std::optional<CabinetVolume> volume = dvd.cabinet(m.cabinet);
        if (!volume)
            return Error::fail("The DVD has no " + m.cabinet);
        volumes.push_back(std::move(*volume));
    }
    auto set = std::make_shared<CabinetSet>();
    if (Error e = readCabinetSet(std::move(volumes), *set))
        return e;
    // Every file the setup installs is in the cabinets, named by its File key.
    std::map<std::string, const MsiFile *> byKey;
    for (const MsiFile &f : installed)
        byKey[f.key] = &f;
    std::vector<ImportPlan::File> files;
    size_t found = 0;
    for (size_t i = 0; i < set->files.size(); ++i) {
        const auto it = byKey.find(set->files[i].name);
        if (it == byKey.end())
            continue;
        const MsiFile &f = *it->second;
        if (f.size != set->files[i].size)
            return Error::fail("The DVD's cabinets don't hold its setup's " + f.path + " as the setup lists it");
        ++found;
        if (inDirectX(f.path))
            continue;
        ImportPlan::File file{set->volumes.front().file, f.path, f.size};
        file.cabinetSetFile = i;
        files.push_back(std::move(file));
    }
    if (found != installed.size())
        return Error::fail("The DVD's cabinets lack files its setup installs");

    const bool known = db.property("ProductCode") == kDvdProduct;
    const GameVariant &english = kReleases.front().variant;
    plan.game = {engineId, kGameId, known ? english.description : kFallback.front().description,
                 known ? english.language : "", "windows"};
    plan.files = std::move(files);
    plan.cabinetSet = std::move(set);
    plan.notes = {"The game's DVD: its files are taken out of the setup's cabinets, laid out as the setup installs "
                  "them, but for its DirectX folder: Microsoft's DirectX setup, which the game's own setup runs. "
                  "Reluva stands in for DirectX, so the game doesn't need it. Nothing on the DVD is run."};
    if (!known)
        plan.notes.push_back("Its setup isn't that of the English DVD Reluva knows: another edition. It's imported "
                             "as an unknown release.");
    plan.incomplete.clear();
    offerPatches(plan);
    return Error::success();
}

// The installed game in `install`, found there as `game`, as the whole of `plan`.
void planInstall(ImportPlan &plan, const DetectedGame &game, const std::filesystem::path &install) {
    plan.game = game;
    plan.files.clear();
    plan.cabinetSet.reset();
    addFolderToImport(plan, install, {}, {kDirectX});
    // Said whether or not the folder has one, so that a copy Reluva made
    // gets the same plan as the install it came from.
    plan.notes = {"The installed game's folder, copied whole but for a DirectX folder, if there is one: Microsoft's "
                  "DirectX setup, which the game's own setup runs. Reluva stands in for DirectX, so the game doesn't "
                  "need it."};
    if (game.description == kFallback.front().description)
        plan.notes.push_back("Its files aren't those of a release Reluva knows (English 1.0, 1.1 or 1.2, told by "
                             "Legacy.exe, NetworkManager.dll, db.pak and I AM AN ENGLISH FILE.txt): another edition, "
                             "or files changed since. It's imported as an unknown release.");
    plan.incomplete.clear();
    offerPatches(plan);
}

} // namespace

const std::vector<GameVariant> &variants() {
    static const std::vector<GameVariant> kVariants = [] {
        std::vector<GameVariant> out;
        for (const Release &release : kReleases)
            out.push_back(release.variant);
        return out;
    }();
    return kVariants;
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const FileLookup &files) {
    std::vector<DetectedGame> found = detectFromTable(engineId, variants(), files);
    return found.empty() ? detectFromTable(engineId, kFallback, files) : found;
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const std::filesystem::path &dir) {
    return detectGame(engineId, folderLookup(dir));
}

std::string knownVersion(const FileLookup &files) {
    for (const Release &release : kReleases)
        if (!detectFromTable(kGameId, {release.variant}, files).empty())
            return release.version;
    return {};
}

GameTitleInfo gameTitle(const FileLookup &files) {
    const std::string version = knownVersion(files);
    return {kName, "", version, version.empty() ? "" : "English"};
}

std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir) {
    return releaseChecks(variants(), kFallback, kGameId, dir);
}

std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source) {
    ImportPlan plan;
    if (const std::vector<DetectedGame> found = detectGame(engineId, source); !found.empty()) {
        planInstall(plan, found.front(), source);
        return {plan};
    }
    Dvd dvd;
    if (!dvd.open(source))
        return {};
    const Error read = planDvd(plan, engineId, dvd);
    if (!read)
        return {plan};
    // A DVD damaged or not as the one seen: the installed game can be added instead.
    plan.game = {engineId, kGameId, kName, "", "windows"};
    plan.files.clear();
    plan.cabinetSet.reset();
    plan.notes = {"This is the game's DVD, but Reluva couldn't take its files out of it: " + read.message +
                  ". Install the game with the DVD's own setup, then add its folder (the one with Legacy.exe)."};
    plan.incomplete = "Add the installed game's folder (the one with Legacy.exe) to import it.";
    plan.addPatchLabel.clear();
    plan.addFolderLabel = "Add Installed Game...";
    plan.addFolderTooltip = "Copy the folder the game was installed to from its DVD (the one with Legacy.exe)";
    return {plan};
}

bool addToImport(const std::string &engineId, ImportPlan &plan, const std::filesystem::path &source,
                 std::string &message) {
    std::error_code ec;
    if (!std::filesystem::is_directory(source, ec)) {
        if (!plan.incomplete.empty()) {
            message = "add the installed game's folder first, then the patches";
            return false;
        }
        Patch patch;
        if (Error e = readPatch(source, patch)) {
            message = e.message;
            return false;
        }
        return applyPatch(plan, patch, source, message);
    }
    if (!plan.files.empty()) {
        message = plan.cabinetSet ? "the game is being imported from its DVD already"
                                  : "the installed game is being copied already";
        return false;
    }
    const std::vector<DetectedGame> found = detectGame(engineId, source);
    if (found.empty()) {
        message = "not Star Trek: Legacy's installed folder (the one with Legacy.exe)";
        return false;
    }
    planInstall(plan, found.front(), source);
    return true;
}

Error setupHashes(const std::filesystem::path &setup, std::string &version,
                  std::vector<std::pair<std::string, std::array<uint8_t, 16>>> &out) {
    out.clear();
    version.clear();
    std::error_code ec;
    if (std::filesystem::is_regular_file(setup, ec)) {
        Patch patch;
        if (!readPatch(setup, patch)) {
            version = patch.version;
            for (const Patch::File &f : patch.files)
                if (f.md5)
                    out.emplace_back(f.path, *f.md5);
            return Error::success();
        }
    }
    Dvd dvd;
    if (!dvd.open(setup))
        return Error::fail("Neither the game's DVD nor one of its patches");
    std::vector<uint8_t> bytes;
    if (Error e = dvd.read(kDvdDatabase, bytes, kLargestDatabase))
        return e;
    MsiDatabase db;
    if (Error e = db.open(std::move(bytes)))
        return e;
    if (db.property("ProductCode") != kDvdProduct)
        return Error::fail("Not the English DVD Reluva knows");
    std::vector<MsiFile> installed;
    std::map<std::string, std::array<uint8_t, 16>> hashes;
    if (Error e = msiInstalledFiles(db, kInstallDirectory, installed))
        return e;
    if (Error e = msiFileHashes(db, hashes))
        return e;
    // An empty file's hash is all zeros, not the MD5 of nothing.
    const std::array<uint8_t, 16> none{};
    for (const MsiFile &f : installed)
        if (const auto it = hashes.find(f.key); it != hashes.end() && !inDirectX(f.path) && it->second != none)
            out.emplace_back(f.path, it->second);
    version = kReleases.front().version;
    return Error::success();
}

} // namespace reluva::stlegacy
