// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Starfleet Academy, and importing it from its CDs, images of
// them, or an install (docs/engines/stacademy/systems/game-files.md).

#include "engines/stacademy/detection.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/md5.h"
#include "common/verify.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <memory>
#include <optional>
#include <set>
#include <string_view>
#include <system_error>

namespace reluva::stacademy {

namespace {

namespace stdfs = std::filesystem;

const std::vector<GameVariant> kVariants = {
    {kGameId,
     "Star Trek: Starfleet Academy (English, 1.00)",
     "en",
     "windows",
     {{"sfa.exe", "9b3f71344a32d74a706dfefb817aab98", 1928192},
      {"sfad3d.exe", "77fdcdce03a0dcfeaa367411ff873149", 1992704},
      {"data.dat", "da0a0f7de3644e7e1da8c1ead7408879", 42340467},
      {"music.dat", "9da978da460c15b5153733707ffa3320", 41054972}}},
};

// The same game by its files' names alone, for releases not in kVariants
// and patched copies: used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kGameId,
     "Star Trek: Starfleet Academy (unknown release)",
     "",
     "windows",
     {{"sfa.exe", "", -1}, {"data.dat", "", -1}, {"music.dat", "", -1}}},
};

// What the installer copies from CD 1 that Reluva has a use for, and the
// names it gives them. The rest is Interplay's electronic registration.
struct InstalledFile {
    const char *onDisc;
    const char *installed;
};
constexpr InstalledFile kInstalled[] = {
    {"SETUP/SFAVC.___", "sfa.exe"},   {"SETUP/SFAD3D.___", "sfad3d.exe"}, {"SETUP/DATA.DAT", "data.dat"},
    {"SETUP/MUSIC.DAT", "music.dat"}, {"README.TXT", "readme.txt"},       {"NETPROFT.TXT", "netproft.txt"},
};

// Short films the game plays whichever CD is in, so the installer copies them too.
constexpr const char *kCopiedFilmsOnDisc = "MOVIES/GRS";
constexpr const char *kCopiedFilms = "movies/grs";

const std::array<std::vector<DiscFolder>, kDiscCount> kDiscFolders = {{
    {{"MOVIES/G00", 4, 122620622},
     {"MOVIES/G01", 2, 28851592},
     {"MOVIES/G02", 42, 68718632},
     {"MOVIES/G03", 2, 10522664},
     {"MOVIES/G04", 14, 25055917},
     {"MOVIES/G05", 2, 34007743},
     {"MOVIES/GRS", 56, 105416812},
     {"MOVIES/M01", 8, 13764038},
     {"MOVIES/M02", 25, 46376529},
     {"MOVIES/M12", 15, 35988006},
     {"MOVIES/M13", 25, 43700234},
     {"SOUNDS/M01", 28, 2240320},
     {"SOUNDS/M02", 63, 4019578},
     {"SOUNDS/M12", 37, 1500701},
     {"SOUNDS/M13", 45, 1901734}},
    {{"MOVIES/G06", 24, 54311814},
     {"MOVIES/G07", 22, 48792783},
     {"MOVIES/G08", 14, 70835487},
     {"MOVIES/G09", 36, 98432684},
     {"MOVIES/G10", 8, 25210203},
     {"MOVIES/G11", 12, 33142722},
     {"MOVIES/M05", 33, 73742080},
     {"MOVIES/M06", 32, 65072291},
     {"MOVIES/M07", 35, 129851966},
     {"MOVIES/M09", 24, 68877642},
     {"SOUNDS/M05", 66, 3996741},
     {"SOUNDS/M06", 49, 2590834},
     {"SOUNDS/M07", 43, 1984102},
     {"SOUNDS/M09", 43, 2001085}},
    {{"MOVIES/G12", 32, 79584958},
     {"MOVIES/G13", 18, 53440314},
     {"MOVIES/G14", 6, 50481285},
     {"MOVIES/G15", 6, 35489705},
     {"MOVIES/G16", 6, 34020951},
     {"MOVIES/G17", 8, 46836182},
     {"MOVIES/G18", 30, 84728096},
     {"MOVIES/M08", 28, 75315149},
     {"MOVIES/M14", 4, 15347081},
     {"MOVIES/M15", 10, 40432263},
     {"MOVIES/M16", 14, 39131865},
     {"MOVIES/M17", 33, 94530501},
     {"SOUNDS/M08", 104, 7185742},
     {"SOUNDS/M14", 26, 827886},
     {"SOUNDS/M15", 51, 2672762},
     {"SOUNDS/M16", 65, 3110670},
     {"SOUNDS/M17", 51, 2093170}},
    {{"MOVIES/G19", 24, 62812968},
     {"MOVIES/G20", 8, 41927642},
     {"MOVIES/G21", 4, 34056245},
     {"MOVIES/G22", 4, 40826768},
     {"MOVIES/G23", 6, 38459440},
     {"MOVIES/G24", 6, 4697633},
     {"MOVIES/G30", 8, 26951402},
     {"MOVIES/M18", 14, 29084566},
     {"MOVIES/M19", 10, 34520154},
     {"MOVIES/M20", 48, 111409975},
     {"MOVIES/M21", 22, 101978581},
     {"MOVIES/M22", 36, 88986502},
     {"MOVIES/M23", 24, 41590353},
     {"SOUNDS/M18", 49, 2361108},
     {"SOUNDS/M19", 56, 2275540},
     {"SOUNDS/M20", 91, 4052208},
     {"SOUNDS/M21", 84, 3352616},
     {"SOUNDS/M22", 86, 3496143},
     {"SOUNDS/M23", 48, 2539263}},
    {{"MOVIES/G25", 6, 16315699},
     {"MOVIES/G26", 16, 60582923},
     {"MOVIES/G27", 24, 118527436},
     {"MOVIES/G28", 6, 43546563},
     {"MOVIES/G29", 6, 87173927},
     {"MOVIES/G31", 2, 19484805},
     {"MOVIES/G32", 18, 69030159},
     {"MOVIES/M26", 26, 68353141},
     {"MOVIES/M28", 22, 29481046},
     {"MOVIES/M29", 68, 143822920},
     {"SOUNDS/M26", 113, 5223088},
     {"SOUNDS/M28", 108, 7246997},
     {"SOUNDS/M29", 207, 9177721}},
}};

uint64_t sizeOf(const stdfs::path &file) {
    std::error_code ec;
    const auto n = stdfs::file_size(file, ec);
    return ec ? 0 : uint64_t(n);
}

// The files (or folders) directly in `folder`, sorted, so what's found is the same everywhere.
std::vector<stdfs::path> entriesOf(const stdfs::path &folder, bool folders) {
    std::vector<stdfs::path> out;
    std::error_code ec;
    for (const auto &entry : stdfs::directory_iterator(folder, ec))
        if (folders ? entry.is_directory(ec) : entry.is_regular_file(ec))
            out.push_back(entry.path());
    std::stable_sort(out.begin(), out.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    return out;
}

// A tree of files to take the game from: a folder, or a disc's image.
class Medium {
public:
    explicit Medium(stdfs::path folder) : _folder(std::move(folder)) {}
    explicit Medium(std::shared_ptr<const IsoImage> image) : _image(std::move(image)) {}

    bool has(const std::string &path) const {
        return _image ? _image->find(path) != nullptr : fs::findFile(_folder, path).has_value();
    }

    bool hasFilesIn(const std::string &folder) const {
        if (_image)
            return !_image->filesIn(folder).empty();
        const auto found = fs::findDirectory(_folder, folder);
        return found && !entriesOf(*found, false).empty();
    }

    // `path` copied to `to`; none if it isn't there.
    std::optional<ImportPlan::File> file(const std::string &path, const std::string &to) const {
        if (_image) {
            const IsoFile *f = _image->find(path);
            return f ? std::optional(fromImage(*f, to)) : std::nullopt;
        }
        const auto found = fs::findFile(_folder, path);
        return found ? std::optional(ImportPlan::File{*found, to, sizeOf(*found)}) : std::nullopt;
    }

    // The files directly in `folder`, each copied into `to` under its own name.
    std::vector<ImportPlan::File> filesIn(const std::string &folder, const std::string &to) const {
        std::vector<ImportPlan::File> out;
        if (_image) {
            for (const IsoFile *f : _image->filesIn(folder))
                out.push_back(fromImage(*f, to + "/" + f->path.substr(f->path.find_last_of('/') + 1)));
        } else if (const auto found = fs::findDirectory(_folder, folder)) {
            for (const stdfs::path &p : entriesOf(*found, false)) {
                const std::string name = p.filename().string();
                out.push_back({p, to + "/" + std::string(fs::withoutIsoVersion(name)), sizeOf(p)});
            }
        }
        return out;
    }

    // Detection's view of it, by the installed names; `disc` when it's CD 1.
    FileLookup lookup(bool disc) const {
        return [medium = *this, disc](const std::string &name) -> std::optional<FoundFile> {
            std::string path = name;
            if (disc)
                for (const InstalledFile &f : kInstalled)
                    if (name == f.installed)
                        path = f.onDisc;
            const auto found = medium.file(path, name);
            if (!found)
                return std::nullopt;
            return FoundFile{found->size, [file = *found]() { return startMd5(file); }};
        };
    }

private:
    ImportPlan::File fromImage(const IsoFile &f, const std::string &to) const {
        ImportPlan::File out{_image->track().file, to, f.size};
        out.disc = _image->track();
        out.discSector = f.sector;
        return out;
    }

    static std::optional<std::string> startMd5(const ImportPlan::File &file) {
        if (!file.disc)
            return fs::md5File(file.from, kDetectionHashBytes);
        IsoTrackReader reader;
        std::vector<uint8_t> bytes(size_t(std::min<uint64_t>(file.size, kDetectionHashBytes)));
        if (reader.open(*file.disc) || reader.read(file.discSector, 0, bytes.data(), bytes.size()))
            return std::nullopt;
        Md5 md5;
        md5.update(bytes.data(), bytes.size());
        return md5.hexDigest();
    }

    stdfs::path _folder;
    std::shared_ptr<const IsoImage> _image;
};

// What a source can hold: the game's own files (an install, or CD 1 with
// them under the installer's names), and each CD's films and voices.
struct Parts {
    std::optional<Medium> game;
    bool gameOnDisc = false;
    std::array<std::optional<Medium>, kDiscCount> discs;

    bool any() const {
        return game || std::any_of(discs.begin(), discs.end(), [](const auto &d) { return d.has_value(); });
    }
};

// A copy of a CD's files has no label to go by, but its folders are on no
// other CD. All of them have to be there, so a CD half copied isn't taken
// for a whole one; several CDs copied into one folder are each found.
bool holdsDisc(const Medium &m, int disc) {
    const auto &folders = discFolders(disc);
    return std::all_of(folders.begin(), folders.end(), [&](const DiscFolder &f) { return m.hasFilesIn(f.path); });
}

void look(Parts &parts, const Medium &m) {
    if (!parts.game) {
        const bool install = m.has("sfa.exe") && m.has("data.dat") && m.has("music.dat");
        const bool disc = m.has("SETUP/SFAVC.___") && m.has("SETUP/DATA.DAT") && m.has("SETUP/MUSIC.DAT");
        if (install || disc) {
            parts.game.emplace(m);
            parts.gameOnDisc = !install;
        }
    }
    for (int disc = 1; disc <= kDiscCount; ++disc)
        if (auto &found = parts.discs[size_t(disc - 1)]; !found && holdsDisc(m, disc))
            found.emplace(m);
}

// What `source` holds: itself, the folders directly in it, and the disc
// images in any of these; the first of each part found.
Parts findParts(const stdfs::path &source) {
    Parts parts;
    std::error_code ec;
    const stdfs::path folder = stdfs::is_directory(source, ec) ? source : source.parent_path();
    if (!stdfs::is_directory(folder, ec))
        return parts;
    std::vector<stdfs::path> folders = entriesOf(folder, true);
    folders.insert(folders.begin(), folder);
    for (const stdfs::path &f : folders)
        look(parts, Medium(f));
    for (const stdfs::path &f : folders)
        for (const stdfs::path &file : discImagesIn(f)) {
            auto image = std::make_shared<IsoImage>();
            if (!image->openFile(file))
                look(parts, Medium(std::move(image)));
        }
    return parts;
}

bool planned(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &f) { return f.to == to; });
}

bool plannedIn(const ImportPlan &plan, const std::string &prefix) {
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [&](const ImportPlan::File &f) { return f.to.rfind(prefix, 0) == 0; });
}

void add(ImportPlan &plan, std::vector<ImportPlan::File> files) {
    plan.files.insert(plan.files.end(), std::make_move_iterator(files.begin()), std::make_move_iterator(files.end()));
}

// Adds the parts the plan hasn't yet; how many files that added.
size_t addParts(ImportPlan &plan, const Parts &parts) {
    const size_t before = plan.files.size();
    if (parts.game && !planned(plan, "sfa.exe")) {
        for (const InstalledFile &f : kInstalled)
            if (auto file = parts.game->file(parts.gameOnDisc ? f.onDisc : f.installed, f.installed))
                plan.files.push_back(std::move(*file));
        auto found = detectFromTable(plan.game.engineId, kVariants, parts.game->lookup(parts.gameOnDisc));
        if (found.empty())
            found = detectFromTable(plan.game.engineId, kFallback, parts.game->lookup(parts.gameOnDisc));
        if (!found.empty())
            plan.game = found[0];
        if (!parts.gameOnDisc)
            add(plan, parts.game->filesIn(kCopiedFilms, kCopiedFilms));
    }
    for (int disc = 1; disc <= kDiscCount; ++disc) {
        const auto &medium = parts.discs[size_t(disc - 1)];
        if (!medium || plannedIn(plan, discPrefix(disc)))
            continue;
        for (const DiscFolder &f : discFolders(disc))
            add(plan, medium->filesIn(f.path, discPrefix(disc) + f.path));
        if (disc == 1 && !plannedIn(plan, std::string(kCopiedFilms) + "/"))
            add(plan, medium->filesIn(kCopiedFilmsOnDisc, kCopiedFilms));
    }
    return plan.files.size() - before;
}

// "CD 2", "CDs 2 and 3", "CDs 2, 3 and 5".
std::string discNames(const std::vector<int> &discs) {
    std::string out = discs.size() == 1 ? "CD " : "CDs ";
    for (size_t i = 0; i < discs.size(); ++i)
        out += (i == 0 ? "" : i + 1 == discs.size() ? " and " : ", ") + std::to_string(discs[i]);
    return out;
}

void noteImport(ImportPlan &plan) {
    std::vector<int> missing;
    for (int disc = 1; disc <= kDiscCount; ++disc)
        if (!plannedIn(plan, discPrefix(disc)))
            missing.push_back(disc);
    plan.notes.clear();
    plan.incomplete.clear();
    if (!planned(plan, "sfa.exe")) {
        plan.incomplete = "The game's own files aren't here yet: add its CD 1 (a copy of it or its image), or the "
                          "folder it was installed to.";
    } else if (!missing.empty()) {
        plan.incomplete = "The game asks for each of its five CDs as the story goes on: add " + discNames(missing) +
                          " (the CD, a copy of it or its image) with \"Add Another CD...\".";
    } else {
        plan.notes.push_back("The game's files and all five CDs': everything the game needs.");
    }
    if (!missing.empty() && missing.size() < size_t(kDiscCount))
        plan.notes.push_back("Still to add: " + discNames(missing) + ".");
}

// What `folder` has too few or too many of, going by the release's own CD.
std::string folderProblem(const stdfs::path &folder, const DiscFolder &expected) {
    int files = 0;
    uint64_t bytes = 0;
    for (const stdfs::path &file : entriesOf(folder, false)) {
        ++files;
        bytes += sizeOf(file);
    }
    if (files != expected.files)
        return std::to_string(files) + " files, not the CD's " + std::to_string(expected.files);
    if (bytes != expected.bytes)
        return std::to_string(bytes) + " bytes in its files, not the CD's " + std::to_string(expected.bytes);
    return {};
}

std::string filmProblem(const stdfs::path &file) {
    constexpr std::string_view kStart = "Interplay MVE File";
    std::string start(kStart.size(), '\0');
    std::ifstream in(file, std::ios::binary);
    in.read(start.data(), std::streamsize(start.size()));
    return in && start == kStart ? std::string() : "not an Interplay film";
}

} // namespace

const std::vector<DiscFolder> &discFolders(int disc) {
    return kDiscFolders.at(size_t(disc - 1));
}

std::string discPrefix(int disc) {
    return "cd" + std::to_string(disc) + "/";
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, dir);
    return found.empty() ? detectFromTable(engineId, kFallback, dir) : found;
}

bool isKnownRelease(const stdfs::path &dir) {
    return !detectFromTable("", kVariants, dir).empty();
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    const Parts parts = findParts(source);
    if (!parts.any())
        return {};
    ImportPlan plan;
    plan.game = DetectedGame{engineId, kGameId, kFallback[0].description, "en", "windows"};
    addParts(plan, parts);
    noteImport(plan);
    plan.addPatchLabel.clear();
    plan.addFolderLabel = "Add Another CD...";
    plan.addFolderTooltip = "Copy another of the game's five CDs too: the CD, a copy of it, its image, or a folder "
                            "with several of these";
    return {plan};
}

bool addToImport(ImportPlan &plan, const stdfs::path &source, std::string &message) {
    const Parts parts = findParts(source);
    if (!parts.any()) {
        message = "not one of Starfleet Academy's CDs, nor the game as its installer left it";
        return false;
    }
    if (addParts(plan, parts) == 0) {
        message = "its files are being copied already";
        return false;
    }
    noteImport(plan);
    return true;
}

std::string missingParts(const stdfs::path &dir) {
    std::vector<int> missing;
    for (int disc = 1; disc <= kDiscCount; ++disc) {
        const auto folder = fs::findDirectory(dir, "cd" + std::to_string(disc));
        if (!folder || !holdsDisc(Medium(*folder), disc))
            missing.push_back(disc);
    }
    if (missing.empty())
        return {};
    return "Starfleet Academy plays its films and voices from its five CDs, asking for each as the story goes on, "
           "and " +
           discNames(missing) + (missing.size() == 1 ? " isn't" : " aren't") + " in this folder.";
}

Error verifyGameFiles(const stdfs::path &dir) {
    std::vector<FileCheck> checks = releaseChecks(kVariants, kFallback, kGameId, dir);
    const bool known = isKnownRelease(dir);
    std::vector<std::string> problems;
    const auto checkFolder = [&](const std::string &name, const DiscFolder &expected) {
        const auto folder = fs::findDirectory(dir, name);
        if (!folder || entriesOf(*folder, false).empty())
            problems.push_back(name + " is missing");
        else if (const std::string wrong = known ? folderProblem(*folder, expected) : ""; !wrong.empty())
            problems.push_back(name + ": " + wrong);
        for (FileCheck &film : filesIn(dir, name, {".mve"}, filmProblem))
            checks.push_back(std::move(film));
    };
    for (int disc = 1; disc <= kDiscCount; ++disc)
        for (const DiscFolder &f : discFolders(disc)) {
            checkFolder(discPrefix(disc) + f.path, f);
            if (std::string_view(f.path) == kCopiedFilmsOnDisc)
                checkFolder(kCopiedFilms, f);
        }
    const Error files = verifyFiles(dir, checks);
    if (problems.empty())
        return files;
    std::string message = files ? files.message + "\n" : "";
    message += "Folders of the game's CDs are missing or damaged:";
    for (const std::string &problem : problems)
        message += "\n" + problem;
    return Error::fail(message);
}

} // namespace reluva::stacademy
