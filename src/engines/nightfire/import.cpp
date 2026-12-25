// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nightfire/import.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/md5.h"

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
// Where the install keeps the movies. Both CDs have the install's own
// layout below a Nightfire folder (by an image of each): CD 1 all of the
// game but the mission movies, CD 2 those movies alone.
const char *const kMovies = "bond/movies";
const char *const kDiscGame = "Nightfire";
const char *const kDiscMovies = "Nightfire/bond/movies";
// The game's archive, which the install and CD 1 have: a plan without it lacks the game.
const char *const kArchive = "bond/assets.007";
// The engine, which only the install and CD 1 have too, beside their bond folder.
const char *const kEngineDll = "engine.dll";
// The readme, where the setup puts it, and CD 1's, which it copies there.
const char *const kReadme = "EA Support/readme.txt";
const char *const kDiscReadme = "Support/EA Support/readme.txt";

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
    stdfs::path cd1;                          // a copy of CD 1's files
    stdfs::path cd1Game;                      // its Nightfire folder
    std::shared_ptr<const IsoImage> cd1Image; // or CD 1's image
    stdfs::path cd2Movies;                    // CD 2's movies folder, in a copy of its files
    std::shared_ptr<const IsoImage> cd2Image; // or CD 2's image
    bool gameFound() const { return !install.empty() || !cd1.empty() || cd1Image; }
    bool moviesFound() const { return !cd2Movies.empty() || cd2Image; }
    bool any() const { return gameFound() || moviesFound(); }
};

// CD 1's Nightfire folder in a copy of its files, recognised as the game
// by detection. The setup, or the readme in Support, beside it tells the
// disc from the folder an install named Nightfire is in.
std::optional<stdfs::path> cd1GameIn(const MetaEngine &engine, const stdfs::path &dir) {
    const auto game = fs::findDirectory(dir, kDiscGame);
    if (!game || (!fs::findFile(dir, "setup.exe") && !fs::findFile(dir, kDiscReadme)))
        return std::nullopt;
    return engine.detect(*game).empty() ? std::nullopt : game;
}

// CD 2's movies folder in a copy of its files; none in CD 1, or the folder
// an install named Nightfire is in, whose bond/ has the archive beside them.
std::optional<stdfs::path> cd2MoviesIn(const stdfs::path &dir) {
    const auto movies = fs::findDirectory(dir, kDiscMovies);
    if (!movies || fs::findFile(dir, std::string(kDiscGame) + "/" + kArchive))
        return std::nullopt;
    std::error_code ec;
    for (const stdfs::directory_entry &e : stdfs::directory_iterator(*movies, ec))
        if (e.is_regular_file(ec) && isMovie(e.path().filename().string()))
            return movies;
    return std::nullopt;
}

// CD 2's movies folder, when `dir` is the Nightfire, Nightfire/bond or
// Nightfire/bond/movies folder of a copy of its files (in any case): the
// player may choose any of them for the disc.
std::optional<stdfs::path> cd2MoviesAbove(const stdfs::path &dir) {
    const char *const inside[] = {"nightfire", "bond", "movies"};
    std::error_code ec;
    stdfs::path from = stdfs::absolute(dir, ec).lexically_normal();
    if (!from.has_filename()) // a trailing slash
        from = from.parent_path();
    for (size_t depth = 1; depth <= std::size(inside); ++depth) {
        stdfs::path up = from;
        bool named = true;
        for (size_t i = depth; i-- > 0 && named;) {
            named = fs::toLower(up.filename().string()) == inside[i];
            up = up.parent_path();
        }
        if (named)
            if (const auto movies = cd2MoviesIn(up))
                return movies;
    }
    return std::nullopt;
}

// Detection's view of the files in an image's Nightfire folder: each one's
// size, and the MD5 of its first bytes read off the image, so CD 1's image
// is told to be 1.0 as a copy of its files is.
FileLookup gameOn(std::shared_ptr<const IsoImage> disc) {
    return [disc = std::move(disc)](const std::string &name) -> std::optional<FoundFile> {
        const IsoFile *f = disc->find(std::string(kDiscGame) + "/" + name);
        if (!f)
            return std::nullopt;
        return FoundFile{f->size, [disc, file = *f]() -> std::optional<std::string> {
                             IsoTrackReader reader;
                             std::vector<uint8_t> bytes(size_t(std::min<uint64_t>(file.size, kDetectionHashBytes)));
                             if (reader.open(disc->track()) || reader.read(file.sector, 0, bytes.data(), bytes.size()))
                                 return std::nullopt;
                             Md5 md5;
                             md5.update(bytes.data(), bytes.size());
                             return md5.hexDigest();
                         }};
    };
}

// CD 2's image: movies in its Nightfire/bond/movies, and not the archive
// beside them, as CD 1 has.
bool isCd2(const IsoImage &disc) {
    if (disc.find(std::string(kDiscGame) + "/" + kArchive))
        return false;
    const auto files = disc.filesIn(kDiscMovies);
    return std::any_of(files.begin(), files.end(),
                       [](const IsoFile *f) { return isMovie(f->path.substr(f->path.rfind('/') + 1)); });
}

// `source` (its folder, if it's a file), then the folders directly in it,
// then the disc images in any of them, for a part no folder gave: the
// player may keep the install or CD 1, and CD 2, side by side. CD 2 is
// looked for above a folder inside it too. Only images Reluva reads are
// looked at (a cue sheet, an .iso), so an .mds and .mdf pair isn't taken.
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
        // CD 1's own Nightfire folder is part of CD 1, not an install.
        if (!parts.cd1Game.empty() && stdfs::equivalent(folder, parts.cd1Game, ec))
            continue;
        if (parts.cd1.empty()) {
            if (const auto game = cd1GameIn(engine, folder)) {
                parts.cd1 = folder;
                parts.cd1Game = *game;
                continue;
            }
        }
        if (parts.install.empty() && !engine.detect(folder).empty())
            parts.install = folder;
        else if (parts.cd2Movies.empty())
            if (const auto movies = cd2MoviesIn(folder))
                parts.cd2Movies = *movies;
    }
    if (parts.cd2Movies.empty() && stdfs::is_directory(top, ec))
        if (const auto movies = cd2MoviesAbove(top))
            parts.cd2Movies = *movies;
    for (size_t i = 0; i < folders.size() && !(parts.gameFound() && parts.moviesFound()); ++i)
        for (const stdfs::path &file : discImagesIn(folders[i])) {
            auto disc = std::make_shared<IsoImage>();
            if (disc->openFile(file, IsoImage::Names::kLong))
                continue;
            const bool game = !detectRelease(gameOn(disc)).empty();
            if (game && !parts.gameFound())
                parts.cd1Image = std::move(disc);
            else if (!game && !parts.moviesFound() && isCd2(*disc))
                parts.cd2Image = std::move(disc);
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

// `f` off a disc's image, at `to` with its folders spelt as the plan
// spells them; left out if the plan has it already.
void addFromDisc(ImportPlan &plan, const IsoImage &disc, const IsoFile &f, const std::string &to) {
    const size_t slash = to.rfind('/');
    const std::string spelt =
        slash == std::string::npos ? to : spelledAsPlanned(plan, to.substr(0, slash)) + to.substr(slash);
    if (plannedPaths(plan).count(fs::toLower(spelt)))
        return;
    ImportPlan::File out{disc.track().file, spelt, f.size};
    out.disc = disc.track();
    out.discSector = f.sector;
    plan.files.push_back(std::move(out));
}

// Every file below CD 1's image's Nightfire folder, at its path there, and
// the readme where the setup puts it: nothing else of the disc. The folder
// holds none of what an install's import leaves out; that's left out all
// the same, should an image hold it.
void addCd1Image(ImportPlan &plan, const IsoImage &disc) {
    const std::string game = fs::toLower(kDiscGame) + "/";
    for (const IsoFile &f : disc.files()) {
        if (!fs::toLower(f.path).starts_with(game))
            continue;
        const std::string relative = f.path.substr(game.size());
        if (!skippedByImport(relative))
            addFromDisc(plan, disc, f, relative);
    }
    if (const IsoFile *readme = disc.find(kDiscReadme))
        addFromDisc(plan, disc, *readme, readme->path.substr(readme->path.find('/') + 1));
}

// The movies on CD 2's image that the plan lacks.
void addCd2Image(ImportPlan &plan, const IsoImage &disc) {
    for (const IsoFile *f : disc.filesIn(kDiscMovies)) {
        const std::string name = f->path.substr(f->path.rfind('/') + 1);
        if (isMovie(name))
            addFromDisc(plan, disc, *f, std::string(kMovies) + "/" + name);
    }
}

// The release of the part that brings the game: the install's, else CD
// 1's, by detection's own check on its image too.
std::vector<DetectedGame> releaseOf(const MetaEngine &engine, const Parts &parts) {
    if (!parts.install.empty())
        return engine.detect(parts.install);
    if (!parts.cd1Game.empty())
        return engine.detect(parts.cd1Game);
    if (parts.cd1Image)
        return detectRelease(gameOn(parts.cd1Image));
    return {};
}

// Adds the parts' files the plan lacks; how many it added.
size_t addParts(const MetaEngine &engine, ImportPlan &plan, const Parts &parts) {
    const size_t before = plan.files.size();
    // The release is the first part's to bring the game: another adds only what that one lacks.
    if (!plannedPaths(plan).count(kArchive))
        if (const auto found = releaseOf(engine, parts); !found.empty())
            plan.game = found.front();
    const auto kept = [](const std::string &rel) { return !skippedByImport(rel); };
    if (!parts.install.empty())
        addFolderToImport(plan, parts.install, {}, {}, kept);
    if (!parts.cd1.empty()) {
        addFolderToImport(plan, parts.cd1Game, {}, {}, kept);
        if (const auto support = fs::findDirectory(parts.cd1, "Support"))
            addFolderToImport(plan, *support, {}, {},
                              [](const std::string &rel) { return fs::toLower(rel) == fs::toLower(kReadme); });
    } else if (parts.cd1Image) {
        addCd1Image(plan, *parts.cd1Image);
    }
    if (!parts.cd2Movies.empty())
        addFolderToImport(plan, parts.cd2Movies, kMovies, {}, isMovie);
    else if (parts.cd2Image)
        addCd2Image(plan, *parts.cd2Image);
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

// The notes, and what the plan still wants added, by what it has: the game
// (from the install or CD 1), and CD 2's mission movies.
void noteImport(ImportPlan &plan) {
    const std::set<std::string> planned = plannedPaths(plan);
    const bool game = planned.count(kArchive) != 0;
    // engine.dll without the archive: the install or CD 1 was found, but
    // nothing of its bond folder came, so what it has of the movies isn't
    // known either.
    const bool unread = !game && planned.count(kEngineDll) != 0;
    const size_t missing =
        missingOf([&](const char *name) { return planned.count(std::string(kMovies) + "/" + name) != 0; });
    const bool someMovies = missing != kMissionMovieCount;
    plan.notes.clear();
    plan.incomplete.clear();
    if (unread) {
        plan.notes.push_back("The game's bond folder couldn't be read, so most of the game isn't here. Make sure "
                             "Reluva can read the folder, then import the game again.");
        plan.incomplete = "The game's bond folder, which holds most of it, couldn't be read.";
    } else if (!game) {
        plan.notes.push_back(std::string("The game itself isn't here") +
                             (someMovies ? ", only CD 2's mission movies" : "") +
                             ". Add CD 1 too (Add CD 1 or Installed Game...), as a copy of its files or its image, "
                             "or the folder the game was installed to.");
        plan.incomplete = std::string("Add CD 1, or the folder the game was installed to") +
                          (someMovies ? ": CD 2 holds only the mission movies." : ".");
    }
    if (missing == 1 && !unread)
        plan.notes.push_back(missingSubject(missing, "The mission movies", "the") +
                             " isn't here: it's only on CD 2, where an install may leave it. Add CD 2 too, or a "
                             "copy of its files or its image, to have it.");
    else if (missing != 0 && !unread)
        plan.notes.push_back(missingSubject(missing, "The mission movies", "the") +
                             " aren't here: they're only on CD 2, where an install may leave them. Add CD 2 too, "
                             "or a copy of its files or its image, to have them.");
    if (plan.notes.empty())
        plan.notes.push_back("The game, with all of CD 2's mission movies: everything the game has.");
    if (!game) {
        plan.addFolderLabel = "Add CD 1 or Installed Game...";
        plan.addFolderTooltip =
            "Copy the game itself too: its CD 1 (or a copy of its files, or its image), or the folder it was "
            "installed to";
    } else if (missing != 0) {
        plan.addFolderLabel = "Add CD 2...";
        plan.addFolderTooltip = "Copy the mission movies too, from CD 2 (or a copy of its files, or its image)";
    } else {
        plan.addFolderLabel.clear();
    }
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
    return path.starts_with("ea support/") && path != fs::toLower(kReadme);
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
    return {plan};
}

bool addToImport(const MetaEngine &engine, ImportPlan &plan, const stdfs::path &source, std::string &message) {
    const Parts parts = findParts(engine, source);
    if (!parts.any()) {
        message = "not James Bond 007: Nightfire's CD 1 or CD 2, nor the folder it was installed to";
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
