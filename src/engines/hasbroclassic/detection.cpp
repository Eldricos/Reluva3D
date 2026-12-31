// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Which releases of Parker Brothers Classic Card Games the engine knows,
// and importing one from its CD, the CD's image or an install
// (docs/engines/hasbroclassic/games/classiccard/systems/game-files.md).

#include "engines/hasbroclassic/detection.h"

#include "common/fs.h"
#include "common/import_source.h"
#include "common/md5.h"
#include "common/text.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <utility>

namespace reluva::hasbroclassic {

namespace {

namespace stdfs = std::filesystem;

// By the program, and the menu script that lists its nine games.
const std::vector<GameVariant> kVariants = {
    {kClassicCardId,
     "Parker Brothers Classic Card Games (English)",
     "en",
     "windows",
     {{"ClassicCard.exe", "0ae9bf242f9675bba28dadab2ecae212", 1823744},
      {"Menu/ClassicCard.mnu", "88d785ab08b6781ac5798629bf79847f", 1004}}},
};

// The same game by its files' names alone, for releases not in kVariants:
// used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kClassicCardId,
     "Parker Brothers Classic Card Games (unknown release)",
     "",
     "windows",
     {{"ClassicCard.exe", "", -1}, {"Menu/ClassicCard.mnu", "", -1}}},
};

// What any release should have, whatever its language: checked by name.
const std::vector<GameVariant> kAnyRelease = {
    {kClassicCardId,
     "Parker Brothers Classic Card Games (unknown release)",
     "",
     "windows",
     {{"ClassicCard.exe", "", -1},
      {"SMACKW32.DLL", "", -1},
      {"Menu/ClassicCard.mnu", "", -1},
      {"Menu/classic.obj", "", -1},
      {"Data/Classic.col", "", -1},
      {"Sounds/classic.ds", "", -1},
      {"Sounds/classic.dwd", "", -1}}},
};

// The setup's two cabinets: the card games' own files, and those they share
// with the board games' collection.
const char *const kCabinets[] = {"Card/data1.cab", "Shared/data1.cab"};

// What the game uses of an install or a cabinet: these folders, and these
// files beside them. The rest is the installer's, a shortcut to a web site
// that has gone, a tool for a registry setting, and Windows' own DLLs.
const char *const kGameFolders[] = {"Anim", "Data", "Fonts", "Menu", "Sounds", "Wav"};
const char *const kGameFiles[] = {"ClassicCard.exe", "SMACKW32.DLL", "ReadmeCard.txt"};

// The program looks through every drive for this empty file, to know its CD (0x403313).
constexpr const char *kCdMarker = "Classic.pal";

// The CD's movies that the card games play: the introductions, Ace's talk,
// and a tutorial a game, by the program's table of them (0x5afd20). The
// other eight are the board games'.
const std::vector<FileSignature> kMovies = {
    {"Ace Smacks/Cards_Intro_final.smk", "", 8149860}, {"Ace Smacks/ClassicIntro.smk", "", 11336420},
    {"Ace Smacks/CribbageFinished.smk", "", 21907404}, {"Ace Smacks/FreeParkingFinal.smk", "", 14733272},
    {"Ace Smacks/Gin_Final.smk", "", 20431176},        {"Ace Smacks/Hearts_Final.smk", "", 20431384},
    {"Ace Smacks/MilleBorneFinal.smk", "", 14422924},  {"Ace Smacks/Mix_AceTALK01.smk", "", 2542388},
    {"Ace Smacks/RackoFinished.smk", "", 9780848},     {"Ace Smacks/Rook_Final.smk", "", 30450380},
    {"Ace Smacks/Solitaire_Final.smk", "", 17948516},  {"Ace Smacks/Spades_Final.smk", "", 32363304},
};

const std::vector<FileSignature> kMusic = {
    {"Wav/BoogieMan.wav", "", 10315994},   {"Wav/Descarga.wav", "", 11458778},
    {"Wav/RicosRhumba.wav", "", 11702494}, {"Wav/SharkysBlues.wav", "", 11364830},
    {"Wav/SwinginTime.wav", "", 11295966}, {"Wav/YouGotRhythm.wav", "", 11116766},
};

bool isGameFile(const std::string &path) {
    const size_t slash = path.find('/');
    const auto named = [&](const char *name) { return text::equalsIgnoreCase(path.substr(0, slash), name); };
    return slash == std::string::npos ? std::any_of(std::begin(kGameFiles), std::end(kGameFiles), named)
                                      : std::any_of(std::begin(kGameFolders), std::end(kGameFolders), named);
}

using Cabinet = std::shared_ptr<const InstallShieldCabinet>;

// The parts of the game a source can hold: the game's files, as an install
// or in the CD's cabinets, and what it plays from the CD.
struct Parts {
    std::optional<stdfs::path> install;
    bool setup = false;            // the CD's own, whose cabinets hold the files
    std::vector<Cabinet> cabinets; // those of its two that can be read
    std::vector<ImportSource> cd;  // where there are any of its movies and music
    bool wholeCd = false;          // both are in one of them

    bool game() const { return install || setup; }
};

void look(Parts &parts, const ImportSource &place) {
    if (!parts.game()) {
        if (!place.folder().empty() && place.has("ClassicCard.exe") && place.has("Menu/ClassicCard.mnu")) {
            parts.install = place.folder();
        } else if (place.has(kCabinets[0])) {
            parts.setup = true;
            for (const char *name : kCabinets)
                if (Cabinet cabinet = place.cabinet(name))
                    parts.cabinets.push_back(std::move(cabinet));
        }
    }
    // An install has a Wav folder too, with other files.
    const auto hasAny = [&](const std::vector<FileSignature> &files) {
        return std::any_of(files.begin(), files.end(), [&](const FileSignature &f) { return place.has(f.name); });
    };
    const bool movies = hasAny(kMovies);
    const bool music = hasAny(kMusic);
    if (movies || music)
        parts.cd.push_back(place);
    parts.wholeCd |= movies && music;
}

// What `source` holds (forEachImportSource), the first copy found of the game's files.
Parts findParts(const stdfs::path &source) {
    Parts parts;
    forEachImportSource(
        source,
        [&parts](const ImportSource &place) {
            look(parts, place);
            return !(parts.game() && parts.wholeCd);
        },
        IsoImage::Names::kLong);
    return parts;
}

// Detection's view of the files in `cabinets`.
FileLookup inCabinets(const std::vector<Cabinet> &cabinets) {
    return [cabinets](const std::string &name) -> std::optional<FoundFile> {
        for (const Cabinet &cabinet : cabinets) {
            const auto file = std::find_if(cabinet->files.begin(), cabinet->files.end(),
                                           [&](const auto &f) { return text::equalsIgnoreCase(f.path, name); });
            if (file == cabinet->files.end())
                continue;
            const size_t index = size_t(file - cabinet->files.begin());
            return FoundFile{file->size, [cabinet, index]() -> std::optional<std::string> {
                                 std::vector<uint8_t> bytes;
                                 if (extractInstallShieldFile(*cabinet, index, bytes))
                                     return std::nullopt;
                                 Md5 md5;
                                 md5.update(bytes.data(), std::min<size_t>(bytes.size(), kDetectionHashBytes));
                                 return md5.hexDigest();
                             }};
        }
        return std::nullopt;
    };
}

std::vector<DetectedGame> detectIn(const std::string &engineId, const FileLookup &files) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, files);
    return found.empty() ? detectFromTable(engineId, kFallback, files) : found;
}

bool planned(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [&](const ImportPlan::File &f) { return text::equalsIgnoreCase(f.to, to); });
}

// Adds the parts' files the plan hasn't yet; how many it added.
size_t addParts(ImportPlan &plan, const Parts &parts) {
    const size_t before = plan.files.size();
    if (parts.install)
        addFolderToImport(plan, *parts.install, {}, {}, isGameFile);
    for (const Cabinet &cabinet : parts.cabinets)
        for (size_t i = 0; i < cabinet->files.size(); ++i)
            if (const std::string &path = cabinet->files[i].path; isGameFile(path) && !planned(plan, path))
                plan.files.push_back(cabinetFile(cabinet, i, path));
    for (const ImportSource &cd : parts.cd) {
        const auto add = [&](const std::string &name) {
            const std::string to = kCdFolder + name;
            if (!planned(plan, to))
                if (auto f = cd.file(name, to))
                    plan.files.push_back(std::move(*f));
        };
        add(kCdMarker);
        for (const auto *files : {&kMovies, &kMusic})
            for (const FileSignature &f : *files)
                add(f.name);
    }
    return plan.files.size() - before;
}

// Which of the CD's `has`, asked for a path in an import, says no to:
// "movies and music", "movies", "music", or nothing.
std::string missingFromCd(const std::function<bool(const std::string &)> &has) {
    const auto lacks = [&](const std::vector<FileSignature> &files) {
        return std::any_of(files.begin(), files.end(),
                           [&](const FileSignature &f) { return !has(kCdFolder + f.name); });
    };
    const bool movies = lacks(kMovies);
    const bool music = lacks(kMusic);
    return movies && music ? "movies and music" : movies ? "movies" : music ? "music" : "";
}

void noteImport(ImportPlan &plan) {
    plan.notes.clear();
    plan.incomplete.clear();
    const std::vector<FileSignature> &needed = kAnyRelease[0].files;
    const auto lacking =
        std::find_if(needed.begin(), needed.end(), [&](const FileSignature &f) { return !planned(plan, f.name); });
    if (lacking != needed.end()) {
        plan.incomplete = "The game's " + lacking->name +
                          " can't be read here, so the copy isn't whole: add the game's CD, its image, or the folder "
                          "the game was installed to.";
        plan.notes.push_back(plan.incomplete);
    }
    const std::string missing = missingFromCd([&](const std::string &path) { return planned(plan, path); });
    if (!missing.empty())
        plan.notes.push_back("Some or all of the CD's " + missing +
                             " can't be found here. The game plays all the same: add the CD, a copy of it or its "
                             "image for everything.");
    if (plan.notes.empty())
        plan.notes.push_back("The game's files and its CD's: everything the game uses.");
}

} // namespace

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    return detectIn(engineId, folderLookup(dir));
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    const Parts parts = findParts(source);
    if (!parts.game())
        return {};
    ImportPlan plan;
    const std::vector<DetectedGame> found =
        detectIn(engineId, parts.install ? folderLookup(*parts.install) : inCabinets(parts.cabinets));
    // A cabinet that can't be read doesn't say which release it is.
    plan.game =
        !found.empty() ? found[0] : DetectedGame{engineId, kClassicCardId, kFallback[0].description, "", "windows"};
    addParts(plan, parts);
    noteImport(plan);
    plan.addPatchLabel.clear(); // no patch for the game is known
    plan.addFolderLabel = "Add CD or Installed Game...";
    plan.addFolderTooltip = "Copy the game's CD too (a copy of it, or its image), or the game as its installer left it";
    return {plan};
}

bool addToImport(ImportPlan &plan, const stdfs::path &source, std::string &message) {
    const Parts parts = findParts(source);
    if (!parts.game() && parts.cd.empty()) {
        message = "not Parker Brothers Classic Card Games' CD, nor the game as its installer left it";
        return false;
    }
    if (addParts(plan, parts) == 0) {
        message = "its files are being copied already";
        return false;
    }
    noteImport(plan);
    return true;
}

std::string missingContent(const stdfs::path &dir) {
    const std::string missing =
        missingFromCd([&](const std::string &path) { return fs::findFile(dir, path).has_value(); });
    if (missing.empty())
        return {};
    return "This copy lacks some or all of the CD's " + missing +
           ". Import the game again with its CD, a copy of it or its image, or copy the CD's Ace Smacks and Wav "
           "folders into a folder named cd in the game's.";
}

std::vector<FileCheck> gameFileChecks(const stdfs::path &dir) {
    const std::vector<GameVariant> whole = {
        {kClassicCardId, kVariants[0].description, "en", "windows", classicCardFiles()}};
    std::vector<FileCheck> checks = releaseChecks(whole, kClassicCardId, dir);
    // Most of another release's files would differ from this one's; a
    // damaged copy's wouldn't.
    const auto right = std::count_if(checks.begin(), checks.end(), [&](const FileCheck &check) {
        const auto file = fs::findFile(dir, check.name);
        return file && check.test(*file).empty();
    });
    if (size_t(right) * 2 < checks.size())
        checks = releaseChecks(kAnyRelease, kClassicCardId, dir);
    // What's missing of the CD's is for Missing Content to say.
    std::vector<GameVariant> cd = {{kClassicCardId, "the English CD", "en", "windows", {}}};
    for (const auto *files : {&kMovies, &kMusic})
        for (const FileSignature &f : *files)
            if (const std::string name = kCdFolder + f.name; fs::findFile(dir, name))
                cd[0].files.push_back({name, "", f.size});
    for (FileCheck &check : releaseChecks(cd, kClassicCardId, dir))
        checks.push_back(std::move(check));
    return checks;
}

} // namespace reluva::hasbroclassic
