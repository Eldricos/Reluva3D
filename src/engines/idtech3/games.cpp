// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/games.h"

#include "engines/idtech3/eliteforce/game_info.h"

#include "common/fs.h"

#include <span>

namespace reluva::idtech3 {

const std::vector<GameInfo> &games() {
    static const std::vector<GameInfo> kList = {
        eliteforce::gameInfo(),
    };
    return kList;
}

const GameInfo *findGame(std::string_view gameId) {
    for (const GameInfo &g : games())
        if (gameId == g.gameId)
            return &g;
    return nullptr;
}

// Built with `reluva --hash`: each entry needs the size and the MD5 of the
// first kDetectionHashBytes bytes.
//
// Detection keys on baseEF/pak0.pk3, which holds the game's data. The
// Windows programs aren't needed (Reluva never runs them; a folder made by
// importing the game has none), and the patches are told apart afterwards
// (describeRelease).
//
// TODO: add the other releases (Expansion Pack, Mac, other languages) from
// owned copies. Until then they're found by fallbackTable().
const std::vector<GameVariant> &detectionTable() {
    static const std::vector<GameVariant> kTable = {
        // The English Windows CD's (its SETUP/BaseEF/pak0.pk3 and an install's).
        {"stvef",
         "Star Trek: Voyager - Elite Force",
         "en",
         "windows",
         {{"baseEF/pak0.pk3", "f31871f2891b1e9d6e8d1654ea93352d", 566234769}}},
    };
    return kTable;
}

namespace {

// The patches' paks and the single-player code of each release, by their
// signatures (as detectionTable()'s).
struct KnownFile {
    const char *name;
    const char *md5;
    int64_t size;
    const char *patch;
};
constexpr KnownFile kPatchPaks[] = {
    {"baseEF/pak2.pk3", "cf93390547bc232c5bc79c7a197dac3f", 12408486, "1.2"},
    {"baseEF/pak1.pk3", "54ba694bd5ee74629eebf348d4fe4e19", 6492912, "1.1"},
};
// The game DLL: the CD's (1.0), and the one patch 1.1 brought, which 1.2
// keeps ("Single Player will be upgraded to 1.1", its readme).
constexpr KnownFile kSpGameDlls[] = {
    {"efgamex86.dll", "d7a1187d8295ba1086c9f7de9a221f7b", 966732, "1.0"},
    {"efgamex86.dll", "030b262b7d9026e891aa404985e65d93", 974924, "1.1"},
};

constexpr KnownFile kSpUiDlls[] = {
    {"efuix86.dll", "821a6c2a96d7007ffcd531d00a1ddc56", 376904, "1.0"},
    {"efuix86.dll", "b491cd5d22b76b87e9dcddcdf7ea8c7a", 376904, "1.1"},
};
// The Expansion Pack's (its CD's Setup/baseef and Setup/, the same in
// an install): its pak and its single-player code.
constexpr KnownFile kExpansionPakFile = {"baseEF/pak3.pk3", "3b400326c2d07ec0a4234c6b293d19f5", 88885710, ""};
constexpr KnownFile kExpansionDlls[] = {
    {"efgamex86.dll", "f8f997ef96a09755f0d1c920c15ca773", 999500, ""},
    {"efuix86.dll", "ec037144abf33d861093784b8b62be90", 458824, ""},
};

bool matches(const std::filesystem::path &dir, const KnownFile &f) {
    const auto path = fs::findFile(dir, f.name);
    if (!path)
        return false;
    std::error_code ec;
    if (int64_t(std::filesystem::file_size(*path, ec)) != f.size || ec)
        return false;
    const auto md5 = fs::md5File(*path, kDetectionHashBytes);
    return md5 && *md5 == f.md5;
}

} // namespace

const std::vector<PatchFile> &patchFiles(const GameInfo &game) {
    static const std::vector<PatchFile> kNone;
    static const std::vector<PatchFile> kEliteForce = [] {
        std::vector<PatchFile> files;
        for (const KnownFile &f : kPatchPaks)
            files.push_back({f.name, f.md5, f.size, f.patch});
        files.push_back({kSpGameDlls[1].name, kSpGameDlls[1].md5, kSpGameDlls[1].size, ""});
        files.push_back({kSpUiDlls[1].name, kSpUiDlls[1].md5, kSpUiDlls[1].size, ""});
        return files;
    }();
    return game.gameId == std::string("stvef") ? kEliteForce : kNone;
}

std::vector<std::string> secretFiles(const GameInfo &game) {
    if (game.gameId != "stvef")
        return {};
    return {game.baseDir + "/efq3.key", game.baseDir + "/expefq3.key"};
}

std::vector<FileSignature> officialFiles(const GameInfo &game) {
    std::vector<FileSignature> out;
    for (const GameVariant &variant : detectionTable())
        if (variant.gameId == game.gameId)
            out.insert(out.end(), variant.files.begin(), variant.files.end());
    if (game.gameId != std::string("stvef"))
        return out;
    const auto add = [&](const KnownFile &f, std::string name) { out.push_back({std::move(name), f.md5, f.size}); };
    for (const std::span<const KnownFile> list :
         {std::span<const KnownFile>(kPatchPaks), std::span<const KnownFile>(kSpGameDlls),
          std::span<const KnownFile>(kSpUiDlls)})
        for (const KnownFile &f : list)
            add(f, f.name);
    add(kExpansionPakFile, kExpansionPakFile.name);
    for (const KnownFile &f : kExpansionDlls) {
        add(f, f.name);
        add(f, std::string("expansion/") + f.name);
    }
    return out;
}

std::optional<ContentLayout> contentLayout(const GameInfo &game) {
    if (game.gameId != std::string("stvef"))
        return std::nullopt;
    ContentLayout layout;
    layout.game = "Star Trek: Voyager - Elite Force";
    // The top folders of the retail paks' members (pak0.pk3 to pak3.pk3).
    layout.folders = {"botfiles",   "demos", "env",     "ext_data", "gfx",   "icons",
                      "levelshots", "maps",  "menu",    "models",   "music", "real_scripts",
                      "scripts",    "sound", "sprites", "textures", "video", "vm"};
    layout.files = {"*.pk3"};
    return layout;
}

bool isExpansionPak(const std::filesystem::path &file) {
    KnownFile f = kExpansionPakFile;
    f.name = kExpansionPak;
    return fs::toLower(file.filename().string()) == f.name && matches(file.parent_path(), f);
}

bool isExpansionDll(const std::filesystem::path &file) {
    for (const KnownFile &f : kExpansionDlls)
        if (fs::toLower(file.filename().string()) == f.name && matches(file.parent_path(), f))
            return true;
    return false;
}

std::filesystem::path singlePlayerDir(const std::filesystem::path &dir, const GameInfo &game, bool expansion) {
    if (game.spGameDll.empty())
        return {};
    auto has = [&](const std::filesystem::path &d) {
        return fs::findFile(d, game.spGameDll) && (game.spUiDll.empty() || fs::findFile(d, game.spUiDll));
    };
    const auto own = fs::findDirectory(dir, "expansion");
    const auto beside = fs::findFile(dir, game.spGameDll);
    const bool besideIsExpansion = beside && isExpansionDll(*beside);
    if (expansion && own && has(*own))
        return *own;
    if (has(dir) && besideIsExpansion == expansion)
        return dir;
    // Only the other kind's: the Expansion Pack's code needs its pak, and
    // without it there's nothing to run.
    return expansion && has(dir) ? dir : std::filesystem::path();
}

Release describeRelease(const std::filesystem::path &dir, const GameInfo &game) {
    Release r;
    r.patch = "1.0";
    for (const KnownFile &f : kPatchPaks)
        if (matches(dir, f)) {
            r.patch = f.patch;
            break;
        }
    r.expansion = game.gameId == "stvef" && matches(dir, kExpansionPakFile);
    const std::filesystem::path sp = singlePlayerDir(dir, game, false);
    r.singlePlayer = !sp.empty();
    if (r.singlePlayer)
        for (const KnownFile &f : kSpGameDlls)
            if (matches(sp, f))
                r.singlePlayerPatch = f.patch;
    const std::filesystem::path xp = singlePlayerDir(dir, game, true);
    r.expansionSinglePlayer = r.expansion && !xp.empty() && fs::findFile(xp, game.spGameDll) &&
                              isExpansionDll(*fs::findFile(xp, game.spGameDll));
    r.summary = r.patch + (r.expansion ? " + Expansion Pack" : "");
    if (!game.spGameDll.empty() && !r.singlePlayer && !r.expansionSinglePlayer)
        r.summary += ", no single player";
    else if (r.expansion && !r.expansionSinglePlayer)
        r.summary += ", no Expansion Pack single player";
    return r;
}

namespace {

std::optional<std::filesystem::path> knownFile(const std::filesystem::path &dir, const KnownFile &f) {
    if (!matches(dir, f))
        return std::nullopt;
    return fs::findFile(dir, f.name);
}

} // namespace

std::vector<OfficialLayerSplit> officialLayersIn(const std::filesystem::path &dir, const GameInfo &game, bool expansion,
                                                 std::vector<std::string> &played) {
    played.clear();
    std::vector<OfficialLayerSplit> out;
    if (game.gameId != "stvef")
        return out;
    // The 1.2 patch: both its paks, and the 1.1 single player it keeps
    // when that is what is beside the game folder.
    const auto pak2 = knownFile(dir, kPatchPaks[0]);
    const auto pak1 = knownFile(dir, kPatchPaks[1]);
    if (!pak1 || !pak2)
        return out;
    OfficialLayerSplit patch;
    patch.plan.id = kPatchLayer;
    patch.plan.kind = ContentKind::kOfficialPatch;
    patch.plan.sourceRelease = "1.0";
    patch.plan.resultRelease = "1.2";
    patch.files = {{kPatchPaks[1].name, *pak1}, {kPatchPaks[0].name, *pak2}};
    const auto game11 = knownFile(dir, kSpGameDlls[1]);
    const auto ui11 = knownFile(dir, kSpUiDlls[1]);
    if (game11 && ui11) {
        patch.files.push_back({kSpGameDlls[1].name, *game11});
        patch.files.push_back({kSpUiDlls[1].name, *ui11});
        patch.plan.executables = {{kSpGameRole, kSpGameDlls[1].name}, {kSpUiRole, kSpUiDlls[1].name}};
    }
    out.push_back(std::move(patch));
    played.emplace_back(kPatchLayer);
    // The Expansion Pack, on 1.2 (its CD's pak1 and pak2 are 1.2's): its
    // pak, and its single player from expansion/, where an import keeps
    // it, or beside the game folder, where its own setup does.
    const auto pak3 = knownFile(dir, kExpansionPakFile);
    if (!pak3)
        return out;
    OfficialLayerSplit pack;
    pack.plan.id = kExpansionLayer;
    pack.plan.kind = ContentKind::kOfficialExpansion;
    pack.plan.sourceRelease = "1.2";
    pack.plan.resultRelease = "1.2-expansion";
    pack.files = {{kExpansionPakFile.name, *pak3}};
    for (const auto &folder : {fs::findDirectory(dir, "expansion"), std::optional<std::filesystem::path>(dir)}) {
        if (!folder)
            continue;
        const auto gameDll = knownFile(*folder, kExpansionDlls[0]);
        const auto uiDll = knownFile(*folder, kExpansionDlls[1]);
        if (gameDll && uiDll) {
            pack.files.push_back({kExpansionDlls[0].name, *gameDll});
            pack.files.push_back({kExpansionDlls[1].name, *uiDll});
            pack.plan.executables = {{kSpGameRole, kExpansionDlls[0].name}, {kSpUiRole, kExpansionDlls[1].name}};
            break;
        }
    }
    out.push_back(std::move(pack));
    if (expansion)
        played.emplace_back(kExpansionLayer);
    return out;
}

namespace {

// One of an add-on plan's files is `f`: an installer's stream was told by
// its signature already (addToImport), a file on disk is told here.
bool planFileIs(const ImportPlan::File &file, const KnownFile &f) {
    if (int64_t(file.size) != f.size)
        return false;
    if (file.packed || file.cabinetFile)
        return true;
    const auto md5 = fs::md5File(file.from, kDetectionHashBytes);
    return md5 && *md5 == f.md5;
}

} // namespace

Error addOnLayers(const std::shared_ptr<const ImportPlan> &plan, const GameInfo &game, const Release &folder,
                  bool expansion, std::vector<OfficialLayerPlan> &out) {
    out.clear();
    if (game.gameId != "stvef")
        return Error::fail("Only Elite Force's add-ons are known");
    const auto find = [&](const KnownFile &f) -> const ImportPlan::File * {
        for (const ImportPlan::File &file : plan->files)
            if (fs::toLower(std::filesystem::path(file.to).filename().string()) ==
                    fs::toLower(std::filesystem::path(f.name).filename().string()) &&
                planFileIs(file, f))
                return &file;
        return nullptr;
    };
    const auto source = [&](const ImportPlan::File &file, const KnownFile &f) {
        return importLayerSource(plan, file, f.name);
    };
    // Patch 1.2: both its paks, and the 1.1 single player when the plan
    // has it (the installer's; an Expansion Pack's CD has none).
    const ImportPlan::File *pak2 = find(kPatchPaks[0]);
    const ImportPlan::File *pak1 = find(kPatchPaks[1]);
    if (!expansion || folder.patch == "1.0") {
        if (!pak1 || !pak2)
            return Error::fail(expansion ? "The Expansion Pack's paks aren't patch 1.2's, which it needs"
                                         : "Not patch 1.2's installer");
        OfficialLayerPlan patch;
        patch.id = kPatchLayer;
        patch.kind = ContentKind::kOfficialPatch;
        patch.sourceRelease = "1.0";
        patch.resultRelease = "1.2";
        patch.files = {source(*pak1, kPatchPaks[1]), source(*pak2, kPatchPaks[0])};
        const ImportPlan::File *game11 = expansion ? nullptr : find(kSpGameDlls[1]);
        const ImportPlan::File *ui11 = expansion ? nullptr : find(kSpUiDlls[1]);
        if (game11 && ui11) {
            patch.files.push_back(source(*game11, kSpGameDlls[1]));
            patch.files.push_back(source(*ui11, kSpUiDlls[1]));
            patch.executables = {{kSpGameRole, kSpGameDlls[1].name}, {kSpUiRole, kSpUiDlls[1].name}};
        }
        out.push_back(std::move(patch));
    }
    if (!expansion)
        return Error::success();
    const ImportPlan::File *pak3 = find(kExpansionPakFile);
    if (!pak3)
        return Error::fail("The Expansion Pack's pak3.pk3 isn't in it");
    OfficialLayerPlan pack;
    pack.id = kExpansionLayer;
    pack.kind = ContentKind::kOfficialExpansion;
    pack.sourceRelease = "1.2";
    pack.resultRelease = "1.2-expansion";
    pack.files = {source(*pak3, kExpansionPakFile)};
    const ImportPlan::File *gameDll = find(kExpansionDlls[0]);
    const ImportPlan::File *uiDll = find(kExpansionDlls[1]);
    if (gameDll && uiDll) {
        pack.files.push_back(source(*gameDll, kExpansionDlls[0]));
        pack.files.push_back(source(*uiDll, kExpansionDlls[1]));
        pack.executables = {{kSpGameRole, kExpansionDlls[0].name}, {kSpUiRole, kExpansionDlls[1].name}};
    }
    out.push_back(std::move(pack));
    return Error::success();
}

std::string releaseId(const Release &release) {
    return release.patch + (release.expansion ? "-expansion" : "");
}

// The same games by file names alone, for releases whose hashes aren't in
// detectionTable() yet. Used only when nothing there matches.
const std::vector<GameVariant> &fallbackTable() {
    static const std::vector<GameVariant> kTable = {
        {"stvef", "Star Trek: Voyager - Elite Force (unknown release)", "", "windows", {{"baseEF/pak0.pk3", "", -1}}},
    };
    return kTable;
}

} // namespace reluva::idtech3
