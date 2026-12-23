// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising the engine's games, and importing Wheel of Fortune 2003 from
// its CD (docs/engines/artech/games/wof2003/systems/game-files.md).

#include "engines/artech/detection.h"

#include "common/fs.h"
#include "common/installshield.h"
#include "common/stream.h"
#include "common/text.h"
#include "engines/artech/formats/dat.h"
#include "engines/artech/formats/puzzles.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <memory>

namespace reluva::artech {

namespace {

// By the program and the biggest data archive: an install, or an import
// of the CD.
const std::vector<GameVariant> kVariants = {
    {kWof2003,
     "Wheel of Fortune 2003 (English)",
     "en",
     "windows",
     {{"Wheel3.exe", "ee5b48b6e0add5ac18d184f04ded0ebf", 565248},
      {"Data/wheel.dat", "7a9441d9862d7263ed4d6c46399fd8e0", 105907440}}},
};

// The same by the files' names alone, used only when nothing in
// kVariants matches.
const std::vector<GameVariant> kFallback = {
    {kWof2003,
     "Wheel of Fortune 2003 (unknown release)",
     "",
     "windows",
     {{"Wheel3.exe", "", -1}, {"Data/wheel.dat", "", -1}, {"Data/menus.dat", "", -1}}},
};

// Every file the game reads as it starts, for Verify Game Files: the
// signatures of an import of the English CD. The movies are checked apart.
const std::vector<GameVariant> kWholeRelease = {
    {kWof2003,
     kVariants[0].description,
     "en",
     "windows",
     {{"Wheel3.exe", "ee5b48b6e0add5ac18d184f04ded0ebf", 565248},
      {"Regular.bin", "d44d2b7756db4d29691add941c3d291f", 437365},
      {"Bonus.bin", "82f8d25651cb9ec605635931a48a5779", 87542},
      {"Data/wheel.dat", "7a9441d9862d7263ed4d6c46399fd8e0", 105907440},
      {"Data/menus.dat", "c35687396e18510cca0235115cc31cab", 10400369},
      {"Data/Vanna.dat", "a4758c86836e83c094da0d905e0d5106", 76970248}}},
};

// The program as the English CD's data1.hdr records it: its size, and the
// MD5 of the whole file.
constexpr uint64_t kProgramSize = 565248;
constexpr const char *kProgramMd5 = "852cadee71a582444da113b4fdf45990";

// The setup's groups that are the game's, by their names in data1.hdr:
// the program, the puzzles, the movies, the data archives, the read-me.
constexpr std::array kGameGroups = {"Program Executable Files", "Questions", "Videos", "Data Files", "Help Files"};

// The CD's Video folder: every movie the game plays (game-files.md).
constexpr size_t kMovies = 225;

// In the program's group, but Infogrames' product registration, not the game.
constexpr const char *kRegistration = "INF1.exe";

std::string hex(const std::array<uint8_t, 16> &md5) {
    std::string out;
    for (uint8_t byte : md5)
        out += text::format("%02x", byte);
    return out;
}

} // namespace

std::vector<DetectedGame> detectGames(const std::string &engineId, const std::filesystem::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, dir);
    return found.empty() ? detectFromTable(engineId, kFallback, dir) : found;
}

std::vector<FileCheck> gameFileChecks(const std::filesystem::path &dir) {
    std::vector<GameVariant> fallback = kWholeRelease;
    fallback[0].description = kFallback[0].description;
    for (FileSignature &file : fallback[0].files)
        file = {file.name, "", -1};
    std::vector<FileCheck> checks = releaseChecks(kWholeRelease, fallback, kWof2003, dir);
    const FileTest opens = opensTest<DatArchive>();
    const FileTest puzzles = [](const std::filesystem::path &file) -> std::string {
        std::vector<uint8_t> data;
        std::vector<Puzzle> list;
        if (!readFile(file, data))
            return "can't be read";
        if (Error err = parsePuzzles(data, list))
            return err.message;
        return {};
    };
    for (FileCheck &check : checks) {
        const bool dat = text::hasSuffixIgnoreCase(check.name, ".dat");
        if (!dat && !text::hasSuffixIgnoreCase(check.name, ".bin"))
            continue;
        check.test = [size = check.test, test = dat ? opens : puzzles](const std::filesystem::path &file) {
            if (size)
                if (std::string wrong = size(file); !wrong.empty())
                    return wrong;
            return test(file);
        };
    }
    // The movies an import has, each an AVI's RIFF; an install has none
    // (game-files.md).
    const FileTest avi = [](const std::filesystem::path &file) -> std::string {
        std::array<char, 12> head{};
        std::ifstream in(file, std::ios::binary);
        if (!in.read(head.data(), head.size()) || std::string(head.data(), 4) != "RIFF" ||
            std::string(head.data() + 8, 4) != "AVI ")
            return "isn't an AVI movie";
        return {};
    };
    const std::vector<FileCheck> movies = filesIn(dir, "Video", {".avi"}, avi, true);
    checks.insert(checks.end(), movies.begin(), movies.end());
    return checks;
}

std::string missingParts(const std::filesystem::path &dir) {
    const auto folder = fs::findDirectory(dir, "Video");
    size_t movies = 0;
    std::error_code ec;
    if (folder)
        for (const auto &entry : std::filesystem::directory_iterator(*folder, ec))
            if (entry.is_regular_file(ec) && text::hasSuffixIgnoreCase(entry.path().filename().string(), ".avi"))
                ++movies;
    if (movies >= kMovies)
        return {};
    const std::string why = "without them a game never gets past its WINNER screen, nor is it kept.";
    if (movies == 0)
        return "Wheel of Fortune 2003 plays its movies from its CD, which its setup leaves them on, and they aren't "
               "here: " +
               why;
    return text::format("%zu of the %zu movies Wheel of Fortune 2003 plays from its CD aren't here: ", kMovies - movies,
                        kMovies) +
           why;
}

namespace {

bool planned(const ImportPlan &plan, std::string_view path) {
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [&](const ImportPlan::File &f) { return text::equalsIgnoreCase(f.to, path); });
}

// Up to four of the names, then "...".
std::string some(const std::vector<std::string> &names) {
    std::string list;
    for (size_t i = 0; i < names.size() && i < 4; ++i)
        list += (i ? ", " : "") + names[i];
    if (names.size() > 4)
        list += ", ...";
    return list;
}

// What Import Game offers to add to a plan: the CD, to an install's.
void offerCd(ImportPlan &plan) {
    plan.addPatchLabel.clear(); // no patch for the game is known
    plan.addFolderLabel = "Add CD...";
    plan.addFolderTooltip = "Copy the game's movies from its CD (the folder with data1.hdr, or a copy of it)";
}

// The CD (`source` holding data1.hdr): its files, and the movies its
// header lists that this copy hasn't; none if it isn't the game's CD.
std::optional<ImportPlan> planFromCd(const std::string &engineId, const std::filesystem::path &source,
                                     std::vector<std::string> &missingMovies) {
    const auto header = fs::findFile(source, "data1.hdr");
    if (!header)
        return std::nullopt;
    auto cabinet = std::make_shared<InstallShieldCabinet>();
    if (readInstallShieldCabinet(*header, *cabinet))
        return std::nullopt;
    std::vector<InstallShieldGroup> groups;
    for (const InstallShieldGroup &g : cabinet->groups)
        if (std::any_of(kGameGroups.begin(), kGameGroups.end(),
                        [&](const char *name) { return text::equalsIgnoreCase(g.name, name); }))
            groups.push_back(g);
    long program = -1;
    for (const InstallShieldGroup &g : groups)
        if (program < 0)
            program = cabinet->find(g, "Wheel3.exe");
    if (program < 0)
        return std::nullopt;

    const InstallShieldFile &exe = cabinet->files[size_t(program)];
    const bool known = exe.size == kProgramSize && hex(exe.md5) == kProgramMd5;
    ImportPlan plan;
    plan.game = {engineId, kWof2003, known ? kVariants[0].description : kFallback[0].description,
                 known ? kVariants[0].language : kFallback[0].language, "windows"};
    plan.cabinet = cabinet;
    plan.addPatchLabel.clear();
    plan.addFolderLabel.clear();

    std::vector<std::string> missing;
    for (const InstallShieldGroup &g : groups)
        for (size_t i = g.first; i <= g.last && i < cabinet->files.size(); ++i) {
            const InstallShieldFile &f = cabinet->files[i];
            if (f.path.empty() || text::equalsIgnoreCase(f.path, kRegistration))
                continue;
            if (!cabinet->reachable(i)) {
                (text::equalsIgnoreCase(g.name, "Videos") ? missingMovies : missing).push_back(f.path);
                continue;
            }
            // Loose on the CD: copied as it is; else out of the cabinet.
            if (const auto loose = cabinet->looseFile(i))
                plan.files.push_back({*loose, f.path, f.size, std::nullopt, std::nullopt});
            else
                plan.files.push_back({*header, f.path, f.size, std::nullopt, i});
        }

    if (!planned(plan, "Wheel3.exe") || !planned(plan, "Data/wheel.dat") || !planned(plan, "Data/menus.dat")) {
        plan.files.clear();
        plan.notes.push_back("This copy of the Wheel of Fortune 2003 CD is missing the game's own files "
                             "(Wheel3.exe, or the Data folder): it can't be imported from it.");
        return plan;
    }
    if (!known)
        plan.notes.push_back("Not the English release Reluva knows: it may not play as it should.");
    if (!missing.empty())
        plan.notes.push_back(text::format("%zu of the files the CD's setup lists aren't in this copy of it (%s): the "
                                          "import goes on without them.",
                                          missing.size(), some(missing).c_str()));
    return plan;
}

// The movies the CD's header lists that the plan lacks: until they're
// added the game can't be finished (game-files.md).
void noteMovies(ImportPlan &plan, const std::vector<std::string> &missingMovies) {
    plan.incomplete.clear();
    if (missingMovies.empty())
        return;
    plan.incomplete = text::format("%zu of the game's movies aren't in this copy of its CD (%s), and without them "
                                   "a game can't be finished: add a whole copy of the CD.",
                                   missingMovies.size(), some(missingMovies).c_str());
}

} // namespace

std::vector<ImportPlan> planImport(const std::string &engineId, const std::filesystem::path &source) {
    std::vector<std::string> missingMovies;
    if (std::optional<ImportPlan> cd = planFromCd(engineId, source, missingMovies)) {
        if (!cd->files.empty()) {
            noteMovies(*cd, missingMovies);
            if (cd->notes.empty())
                cd->notes.push_back("The CD's files: everything the game needs, to run without the CD.");
        }
        return {*cd};
    }

    // An install: its files, waiting for the CD's movies unless they're
    // there too.
    const std::vector<DetectedGame> found = detectGames(engineId, source);
    if (found.empty())
        return {};
    ImportPlan plan;
    plan.game = found[0];
    offerCd(plan);
    std::vector<FileSignature> names = kWholeRelease[0].files;
    names.push_back({"ReadMe.txt", "", -1});
    names.push_back({"License.txt", "", -1});
    std::error_code ec;
    for (const FileSignature &name : names)
        if (const auto file = fs::findFile(source, name.name))
            plan.files.push_back({*file, name.name, uint64_t(std::filesystem::file_size(*file, ec))});
    if (const auto video = fs::findDirectory(source, "Video"))
        for (const auto &entry : std::filesystem::directory_iterator(*video, ec))
            if (entry.is_regular_file(ec) && text::hasSuffixIgnoreCase(entry.path().filename().string(), ".avi"))
                plan.files.push_back(
                    {entry.path(), "Video/" + entry.path().filename().string(), uint64_t(entry.file_size(ec))});
    plan.incomplete = missingParts(source);
    if (!plan.incomplete.empty()) {
        plan.incomplete += " Add the game's CD (or a copy of it) to import it with them.";
        plan.notes.push_back("The game as its setup installed it, without the movies it plays from the CD: add "
                             "the CD.");
    } else {
        plan.notes.push_back("The game's files and its movies: everything it needs.");
    }
    return {plan};
}

bool addToImport(const std::string &engineId, ImportPlan &plan, const std::filesystem::path &source,
                 std::string &message) {
    std::vector<std::string> missingMovies;
    const std::optional<ImportPlan> cd = planFromCd(engineId, source, missingMovies);
    if (!cd || cd->files.empty()) {
        message = cd ? cd->notes.front() : "not the Wheel of Fortune 2003 CD (the folder with data1.hdr)";
        return false;
    }
    size_t added = 0;
    for (const ImportPlan::File &f : cd->files)
        if (!planned(plan, f.to)) {
            // A file out of the cabinet, if any, is taken from the CD's.
            if (f.cabinetFile)
                plan.cabinet = cd->cabinet;
            plan.files.push_back(f);
            ++added;
        }
    if (added == 0) {
        message = "its files are being copied already";
        return false;
    }
    noteMovies(plan, missingMovies);
    plan.notes = cd->notes;
    plan.notes.insert(plan.notes.begin(), "The game's files, with its movies from the CD.");
    return true;
}

} // namespace reluva::artech
