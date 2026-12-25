// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nightfire/import.h"

#include "common/fs.h"
#include "common/iso9660.h"

#include <algorithm>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <system_error>
#include <utility>

namespace reluva::nightfire {

namespace {

namespace stdfs = std::filesystem;

const char *const kGameId = "nightfire";
// Where the install keeps the movies, and where CD 2 does: the same path,
// below a Nightfire folder (by a listing of disc 2's image).
const char *const kMovies = "bond/movies";
const char *const kDiscMovies = "Nightfire/bond/movies";
// The game's archive, which only the install has: a plan without it lacks the install.
const char *const kArchive = "bond/assets.007";
// The engine, which only the install has too, beside its bond folder.
const char *const kEngineDll = "engine.dll";

// CD 2's movies, by a listing of its image: the mission ones, all 35. An
// install may leave them there, as the readme's minimum disc space is too
// little to hold them (inferred).
const char *const kMissionMovies[] = {
    "m1_drakeintro.avi", "m1_intro.avi",     "m1_library.avi",    "m1_outro.avi",         "m1_secretmeeting.avi",
    "m1_tuxchange.avi",  "m2_crash.avi",     "m2_hangar.avi",     "m2_intro.avi",         "m2_outro.avi",
    "m3_ambush.avi",     "m3_bathhouse.avi", "m3_bunker.avi",     "m3_intro.avi",         "m3_outro.avi",
    "m4_endclimb.avi",   "m4_intro.avi",     "m4_meeting.avi",    "m4_outro.avi",         "m4_penthouse.avi",
    "m4_startclimb.avi", "m5_intro.avi",     "m5_outro.avi",      "m6_glasselevator.avi", "m6_intro.avi",
    "m6_outro.avi",      "m7_explosion.avi", "m7_intro.avi",      "m7_outro.avi",         "m8_fuelline.avi",
    "m8_intro.avi",      "m8_outro.avi",     "m9_drakelives.avi", "m9_intro.avi",         "m9_outro.avi",
};
constexpr size_t kMissionMovieCount = std::size(kMissionMovies);

bool isMovie(const std::string &relative) {
    return relative.find('/') == std::string::npos && fs::toLower(relative).ends_with(".avi");
}

// What a source holds of the game, the first found of each part.
struct Parts {
    stdfs::path install;
    stdfs::path discMovies;               // CD 2's movies folder, in a copy of its files
    std::shared_ptr<const IsoImage> disc; // or CD 2's image
    bool any() const { return !install.empty() || !discMovies.empty() || disc; }
};

// CD 2's movies folder in a copy of its files; none in the folder an
// install named Nightfire is in, whose bond/ has the archive beside them.
std::optional<stdfs::path> discMoviesIn(const stdfs::path &dir) {
    const auto movies = fs::findDirectory(dir, kDiscMovies);
    if (!movies || fs::findFile(dir, std::string("Nightfire/") + kArchive))
        return std::nullopt;
    std::error_code ec;
    for (const stdfs::directory_entry &e : stdfs::directory_iterator(*movies, ec))
        if (e.is_regular_file(ec) && isMovie(e.path().filename().string()))
            return movies;
    return std::nullopt;
}

bool hasMovies(const IsoImage &disc) {
    const auto files = disc.filesIn(kDiscMovies);
    return std::any_of(files.begin(), files.end(),
                       [](const IsoFile *f) { return isMovie(f->path.substr(f->path.rfind('/') + 1)); });
}

// `source` (its folder, if it's a file), then the folders directly in it,
// then the disc images in any of them: the player may keep the install and
// CD 2 side by side. Only images Reluva reads are looked at (a cue sheet,
// an .iso), so an .mds and .mdf pair isn't taken.
Parts findParts(const MetaEngine &engine, const stdfs::path &source) {
    Parts parts;
    std::error_code ec;
    // A file stands for its folder; a path that isn't there, for nothing.
    const stdfs::path top = stdfs::is_regular_file(source, ec) ? source.parent_path() : source;
    std::vector<stdfs::path> folders = {top};
    std::vector<stdfs::path> children;
    for (const stdfs::directory_entry &e : stdfs::directory_iterator(top, ec))
        if (e.is_directory(ec))
            children.push_back(e.path());
    std::stable_sort(children.begin(), children.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    folders.insert(folders.end(), children.begin(), children.end());
    for (const stdfs::path &folder : folders) {
        if (parts.install.empty() && !engine.detect(folder).empty())
            parts.install = folder;
        else if (parts.discMovies.empty())
            if (const auto movies = discMoviesIn(folder))
                parts.discMovies = *movies;
    }
    for (size_t i = 0; i < folders.size() && parts.discMovies.empty() && !parts.disc; ++i)
        for (const stdfs::path &file : discImagesIn(folders[i])) {
            auto disc = std::make_shared<IsoImage>();
            if (!disc->openFile(file, IsoImage::Names::kLong) && hasMovies(*disc)) {
                parts.disc = std::move(disc);
                break;
            }
        }
    return parts;
}

std::set<std::string> plannedPaths(const ImportPlan &plan) {
    std::set<std::string> out;
    for (const ImportPlan::File &f : plan.files)
        out.insert(fs::toLower(f.to));
    return out;
}

// `folder` spelt as the plan spells it, a part at a time, as
// addFolderToImport spells a folder's files: an install's Bond/Movies gets
// the disc's movies, rather than a second folder beside it.
std::string spelledAsPlanned(const ImportPlan &plan, const std::string &folder) {
    std::map<std::string, std::string> folders;
    for (const ImportPlan::File &f : plan.files)
        for (size_t slash = f.to.find('/'); slash != std::string::npos; slash = f.to.find('/', slash + 1))
            folders.emplace(fs::toLower(f.to.substr(0, slash)), f.to.substr(0, slash));
    std::string out;
    for (size_t start = 0; start <= folder.size();) {
        const size_t slash = std::min(folder.find('/', start), folder.size());
        const std::string part = out + (out.empty() ? "" : "/") + folder.substr(start, slash - start);
        const auto spelt = folders.find(fs::toLower(part));
        out = spelt == folders.end() ? part : spelt->second;
        start = slash + 1;
    }
    return out;
}

// The movies on CD 2's image that the plan lacks.
void addDiscMovies(ImportPlan &plan, const IsoImage &disc) {
    std::set<std::string> planned = plannedPaths(plan);
    const std::string folder = spelledAsPlanned(plan, kMovies);
    for (const IsoFile *f : disc.filesIn(kDiscMovies)) {
        const std::string name = f->path.substr(f->path.rfind('/') + 1);
        const std::string to = folder + "/" + name;
        if (!isMovie(name) || !planned.insert(fs::toLower(to)).second)
            continue;
        ImportPlan::File out{disc.track().file, to, f->size};
        out.disc = disc.track();
        out.discSector = f->sector;
        plan.files.push_back(std::move(out));
    }
}

// Adds the parts' files the plan lacks; how many it added.
size_t addParts(const MetaEngine &engine, ImportPlan &plan, const Parts &parts) {
    const size_t before = plan.files.size();
    if (!parts.install.empty()) {
        // The release is the first install's: another adds only what that one lacks.
        if (!plannedPaths(plan).count(kArchive))
            if (const auto found = engine.detect(parts.install); !found.empty())
                plan.game = found.front();
        addFolderToImport(plan, parts.install, {}, {}, [](const std::string &rel) { return !skippedByImport(rel); });
    }
    if (!parts.discMovies.empty())
        addFolderToImport(plan, parts.discMovies, kMovies, {}, isMovie);
    else if (parts.disc)
        addDiscMovies(plan, *parts.disc);
    return plan.files.size() - before;
}

// How many of the mission movies `has` says aren't there.
template<typename Has>
size_t missingOf(const Has &has) {
    return size_t(std::count_if(std::begin(kMissionMovies), std::end(kMissionMovies),
                                [&](const char *name) { return !has(name); }));
}

// The missing ones, to start a sentence: `all` when none is there, else
// how many ("3 of the 35 mission movies", `whose` being "the").
std::string missingSubject(size_t missing, const char *all, const char *whose) {
    if (missing == kMissionMovieCount)
        return all;
    return std::to_string(missing) + " of " + whose + " " + std::to_string(kMissionMovieCount) + " mission movies";
}

void noteImport(ImportPlan &plan) {
    const std::set<std::string> planned = plannedPaths(plan);
    const bool game = planned.count(kArchive) != 0;
    // engine.dll without the archive: the install was found, but nothing
    // of its bond folder came, so what it has of the movies isn't known
    // either.
    const bool unread = !game && planned.count(kEngineDll) != 0;
    const size_t missing =
        missingOf([&](const char *name) { return planned.count(std::string(kMovies) + "/" + name) != 0; });
    plan.notes.clear();
    plan.incomplete.clear();
    if (unread) {
        plan.notes.push_back("The game's bond folder couldn't be read, so most of the game isn't here. Make sure "
                             "Reluva can read the folder, then import the game again.");
        plan.incomplete = "The game's bond folder, which holds most of it, couldn't be read.";
    } else if (!game) {
        plan.notes.push_back("The installed game isn't here: install it with its own setup, then add its folder "
                             "(the one with Bond.exe). Reluva doesn't install it from the CDs.");
        plan.incomplete = "Add the installed game's folder (the one with Bond.exe) to import it.";
    }
    if (missing == 1 && !unread)
        plan.notes.push_back(missingSubject(missing, "The mission movies", "the") +
                             " isn't here. Add CD 2 too (Add CD 2 or Installed Game...), or a copy of its files "
                             "or its image, to have it: an install may leave it on it.");
    else if (missing != 0 && !unread)
        plan.notes.push_back(missingSubject(missing, "The mission movies", "the") +
                             " aren't here. Add CD 2 too (Add CD 2 or Installed Game...), or a copy of its files "
                             "or its image, to have them: an install may leave them on it.");
    if (plan.notes.empty())
        plan.notes.push_back("The installed game, with all of CD 2's mission movies: everything the game has.");
}

} // namespace

bool skippedByImport(const std::string &relative) {
    const std::string path = fs::toLower(relative);
    // SafeDisc's driver, its DLL and its two data files; Wise's uninstaller,
    // and its log, which names the account that installed the game.
    for (const char *name : {"secdrv.sys", "drvmgt.dll", "00000000.016", "00000000.256", "unwise.exe", "install.log"})
        if (path == name)
            return true;
    // EA's registration, system information and help, and DirectX's
    // licence: none of them the game's. Its readme is the one document.
    return path.starts_with("ea support/") && path != "ea support/readme.txt";
}

std::vector<ImportPlan> planImport(const MetaEngine &engine, const stdfs::path &source) {
    const Parts parts = findParts(engine, source);
    if (!parts.any())
        return {};
    ImportPlan plan;
    // CD 2 alone doesn't say which release it is: the English one is the only one seen.
    plan.game = DetectedGame{engine.id(), kGameId, engine.name(), "en", "windows"};
    addParts(engine, plan, parts);
    noteImport(plan);
    plan.addPatchLabel.clear(); // the 1.1 patch's installer hasn't been seen
    plan.addFolderLabel = "Add CD 2 or Installed Game...";
    plan.addFolderTooltip =
        "Copy the game's CD 2 too (or a copy of its files, or its image), or the folder it was installed to";
    return {plan};
}

bool addToImport(const MetaEngine &engine, ImportPlan &plan, const stdfs::path &source, std::string &message) {
    const Parts parts = findParts(engine, source);
    if (!parts.any()) {
        message = "not James Bond 007: Nightfire's CD 2, nor the folder it was installed to";
        return false;
    }
    if (addParts(engine, plan, parts) == 0) {
        message = "its files are being copied already";
        return false;
    }
    noteImport(plan);
    return true;
}

std::string missingMovies(const stdfs::path &dir) {
    const auto movies = fs::findDirectory(dir, kMovies);
    const size_t missing = missingOf([&](const char *name) { return movies && fs::findFile(*movies, name); });
    if (missing == 0)
        return {};
    if (missing == 1)
        return missingSubject(missing, "Its mission movies", "its") +
               " is on the game's CD 2, and Reluva doesn't find it in its bond/movies folder. Copy it there from "
               "the CD's Nightfire/bond/movies folder, or import the game again with CD 2 added, to have it.";
    return missingSubject(missing, "Its mission movies", "its") +
           " are on the game's CD 2, and Reluva doesn't find them in its bond/movies folder. Copy them there from "
           "the CD's Nightfire/bond/movies folder, or import the game again with CD 2 added, to have them.";
}

const std::vector<std::string> &missionMovies() {
    static const std::vector<std::string> kList(std::begin(kMissionMovies), std::end(kMissionMovies));
    return kList;
}

} // namespace reluva::nightfire
