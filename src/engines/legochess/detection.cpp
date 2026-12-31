// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising LEGO Chess, and importing it from its CD, the CD's image or an
// install (docs/engines/legochess/systems/game-files.md).

#include "engines/legochess/detection.h"

#include "common/fs.h"
#include "common/installshield_z.h"
#include "common/iso9660.h"
#include "common/md5.h"
#include "common/text.h"

#include <algorithm>
#include <memory>
#include <system_error>

namespace reluva::legochess {

namespace stdfs = std::filesystem;

namespace {

constexpr const char *kProgram = "Lego Chess.exe";
// Every line the game shows, so its hash tells the language.
constexpr const char *kText = "Text.txt";
constexpr const char *kEnglish = "LEGO Chess (English)";
constexpr const char *kUnknown = "LEGO Chess (unknown release)";
// The CD's films, kept beside the program as on the CD.
constexpr const char *kFilms = "intro";

const FileSignature kEnglishProgram{kProgram, "a7fa86af344e1ede0cc0d4b8c997f5a0", 542208};
const FileSignature kEnglishText{kText, "9abf91d5ae34f5bda5d9311dbc7507ca", 5645};

// Not by the archives, which an install may have left on the CD.
const std::vector<GameVariant> kVariants = {
    {kGameId, kEnglish, "en", "windows", {kEnglishProgram, kEnglishText}},
};

// The same game by its files' names alone, for releases not in kVariants
// (other languages): used only when nothing there matches.
const std::vector<GameVariant> kFallback = {
    {kGameId, kUnknown, "", "windows", {{kProgram, "", -1}, {kText, "", -1}}},
};

// The files the program opens by name: its renderers, its opening book, and
// the three archives of models.
const std::vector<GameVariant> kWholeRelease = {
    {kGameId,
     kEnglish,
     "en",
     "windows",
     {kEnglishProgram,
      kEnglishText,
      {"KLIB_DirectX_PlugIn.dll", "47f534f1b77a1e29c792169e87aefad8", 69632},
      {"KLIB_Glide_PlugIn.dll", "9c441876152410b0ac46a1cdbf5f4496", 73728},
      {"KLIB_Software_PlugIn.dll", "9621fabec70fc21adb5e08c9ba401ae1", 96256},
      {"RCBOOK.BOK", "9e868aa09f033477978d726331b22e7a", 294810},
      {"pirates.res", "f2600a7539d890dc46b99f16e08925fc", 59352329},
      {"tutorial.res", "30044b510d40977f07ea7b220f6b4b6f", 41677288},
      {"western.res", "9bb618e7122b1ac7c5884172c80e02e4", 69566827}}},
};

const std::vector<std::string> kArchives = {"pirates.res", "tutorial.res", "western.res"};

// The films in the English CD's intro folder, with their sizes: the logos,
// the introduction, the ending, and each story's three rounds.
struct Film {
    const char *name;
    int64_t size;
};
constexpr Film kFilmList[] = {
    {"lmi.avi", 5160448},
    {"krisalis.avi", 517114},
    {"intro.avi", 11945980},
    {"outro.AVI", 4294288},
    {"Pirates/Movies/L1intro.AVI", 13355464},
    {"Pirates/Movies/L1win.AVI", 3135474},
    {"Pirates/Movies/L1lose.AVI", 3021060},
    {"Pirates/Movies/L2intro.AVI", 13716268},
    {"Pirates/Movies/L2win.AVI", 6050016},
    {"Pirates/Movies/L2lose.AVI", 9932492},
    {"Pirates/Movies/L3intro.AVI", 17543844},
    {"Pirates/Movies/L3win.AVI", 11621932},
    {"Pirates/Movies/L3lose.AVI", 4822412},
    {"Western/Movies/L1intro.AVI", 15031692},
    {"Western/Movies/L1win.AVI", 5626072},
    {"Western/Movies/L1lose.AVI", 4802660},
    {"Western/Movies/L2intro.AVI", 12432160},
    {"Western/Movies/L2win.AVI", 4718716},
    {"Western/Movies/L2lose.AVI", 1570440},
    {"Western/Movies/L3intro.AVI", 10194484},
    {"Western/Movies/L3win.AVI", 11190176},
    {"Western/Movies/L3lose.AVI", 1550532},
};

std::string filmPath(const Film &film) {
    return std::string(kFilms) + "/" + film.name;
}

bool planned(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [&](const ImportPlan::File &f) { return text::equalsIgnoreCase(f.to, to); });
}

void add(ImportPlan &plan, ImportPlan::File file) {
    if (!planned(plan, file.to))
        plan.files.push_back(std::move(file));
}

// The CD, as a copy of its files or as its image.
class Cd {
public:
    explicit Cd(stdfs::path folder) : _folder(std::move(folder)) {}
    explicit Cd(std::shared_ptr<const IsoImage> image) : _image(std::move(image)) {}

    // Whether it's this game's: its installer's archive holds the program.
    bool isGame() const {
        const std::vector<ImportPlan::File> files = unpacked("main.z");
        return std::any_of(files.begin(), files.end(),
                           [](const ImportPlan::File &f) { return text::equalsIgnoreCase(f.to, kProgram); });
    }

    // The files of the .Z archive `name`, each where its path there says.
    std::vector<ImportPlan::File> unpacked(const std::string &name) const {
        std::vector<ImportPlan::File> out;
        const std::optional<ImportPlan::File> archive = file(name);
        if (!archive)
            return out;
        std::vector<InstallShieldZFile> members;
        const Error err = _image ? readInstallShieldZ(_image->track(), *_image->find(name), members)
                                 : readInstallShieldZ(archive->from, members);
        if (err)
            return out;
        for (InstallShieldZFile &member : members) {
            ImportPlan::File f = *archive;
            f.to = member.path;
            f.size = member.size;
            f.archiveFile = std::move(member);
            out.push_back(std::move(f));
        }
        return out;
    }

    // A file in the CD's root, to go beside the program.
    std::optional<ImportPlan::File> file(const std::string &name) const {
        if (_image) {
            const IsoFile *f = _image->find(name);
            return f ? std::optional(onImage(*f, name)) : std::nullopt;
        }
        const auto found = fs::findFile(_folder, name);
        if (!found)
            return std::nullopt;
        std::error_code ec;
        const auto size = stdfs::file_size(*found, ec);
        return ImportPlan::File{*found, name, ec ? 0 : uint64_t(size)};
    }

    void addFilms(ImportPlan &plan) const {
        if (!_image) {
            if (const auto films = fs::findDirectory(_folder, kFilms))
                addFolderToImport(plan, *films, kFilms);
            return;
        }
        const std::string prefix = std::string(kFilms) + "/";
        for (const IsoFile &f : _image->files())
            if (text::equalsIgnoreCase(f.path.substr(0, prefix.size()), prefix))
                add(plan, onImage(f, prefix + f.path.substr(prefix.size())));
    }

private:
    ImportPlan::File onImage(const IsoFile &f, const std::string &to) const {
        ImportPlan::File out{_image->track().file, to, f.size};
        out.disc = _image->track();
        out.discSector = f.sector;
        return out;
    }

    stdfs::path _folder;
    std::shared_ptr<const IsoImage> _image;
};

// The parts of the game a source can hold.
struct Parts {
    std::optional<stdfs::path> install;
    std::optional<Cd> cd;
};

void look(Parts &parts, const stdfs::path &folder) {
    if (!parts.install && fs::findFile(folder, kProgram))
        parts.install = folder;
    if (!parts.cd)
        if (Cd cd(folder); cd.isGame())
            parts.cd = std::move(cd);
}

// The first of each part in `source`, the folders directly in it (an install
// and a copy of the CD side by side), and the CD images in it.
Parts findParts(const stdfs::path &source) {
    Parts parts;
    std::error_code ec;
    const stdfs::path folder = stdfs::is_directory(source, ec) ? source : source.parent_path();
    if (!stdfs::is_directory(folder, ec))
        return parts;
    look(parts, folder);
    std::vector<stdfs::path> children;
    for (const auto &entry : stdfs::directory_iterator(folder, ec))
        if (entry.is_directory(ec))
            children.push_back(entry.path());
    std::stable_sort(children.begin(), children.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    for (const stdfs::path &child : children)
        look(parts, child);
    for (const stdfs::path &file : discImagesIn(folder)) {
        if (parts.cd)
            break;
        auto image = std::make_shared<IsoImage>();
        // The films' names are the long ones.
        if (image->openFile(file, IsoImage::Names::kLong))
            continue;
        if (Cd cd(std::move(image)); cd.isGame())
            parts.cd = std::move(cd);
    }
    return parts;
}

// Adds the parts' files the plan hasn't yet, an install's before the CD's;
// how many it added.
size_t addParts(ImportPlan &plan, const Parts &parts) {
    const size_t before = plan.files.size();
    // Not the installer's record of what it put where.
    if (parts.install)
        addFolderToImport(plan, *parts.install, {}, {},
                          [](const std::string &path) { return !text::equalsIgnoreCase(path, "DeIsL1.isu"); });
    if (parts.cd) {
        for (ImportPlan::File &f : parts.cd->unpacked("main.z"))
            add(plan, std::move(f));
        // The rest there is the installer's own.
        for (ImportPlan::File &f : parts.cd->unpacked("_setup.lib"))
            if (text::equalsIgnoreCase(f.to, kText))
                add(plan, std::move(f));
        std::vector<std::string> names = kArchives;
        names.push_back("readme.txt");
        for (const std::string &name : names)
            if (auto f = parts.cd->file(name))
                add(plan, std::move(*f));
        parts.cd->addFilms(plan);
    }
    return plan.files.size() - before;
}

// Detection's view of the files a plan will leave.
FileLookup plannedLookup(const ImportPlan &plan) {
    return [&plan](const std::string &name) -> std::optional<FoundFile> {
        const auto f = std::find_if(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &file) {
            return text::equalsIgnoreCase(file.to, name);
        });
        if (f == plan.files.end())
            return std::nullopt;
        return FoundFile{f->size, [file = *f]() -> std::optional<std::string> {
                             if (!file.archiveFile)
                                 return fs::md5File(file.from, kDetectionHashBytes);
                             std::vector<uint8_t> bytes;
                             const Error err =
                                 file.disc
                                     ? extractInstallShieldZFile(*file.disc, file.discSector, *file.archiveFile, bytes)
                                     : extractInstallShieldZFile(file.from, *file.archiveFile, bytes);
                             if (err)
                                 return std::nullopt;
                             Md5 md5;
                             md5.update(bytes.data(), std::min<size_t>(bytes.size(), kDetectionHashBytes));
                             return md5.hexDigest();
                         }};
    };
}

std::string listed(const std::vector<std::string> &names) {
    std::string out;
    for (size_t i = 0; i < names.size(); ++i)
        out += (i == 0 ? "" : i + 1 == names.size() ? " and " : ", ") + names[i];
    return out;
}

// Which release the plan's files are, and what it has and lacks.
void describe(const std::string &engineId, ImportPlan &plan) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, plannedLookup(plan));
    plan.game = found.empty() ? DetectedGame{engineId, kGameId, kUnknown, "", "windows"} : found.front();

    plan.notes.clear();
    plan.incomplete.clear();
    std::vector<std::string> missing;
    for (const std::string &name : {std::string(kProgram), std::string(kText)})
        if (!planned(plan, name))
            missing.push_back(name);
    for (const std::string &name : kArchives)
        if (!planned(plan, name))
            missing.push_back(name);
    if (!missing.empty()) {
        const std::string names = listed(missing);
        plan.incomplete = "Add LEGO Chess's CD (or a copy of it, or its image) to import it: the game can't start "
                          "without " +
                          names + ".";
        plan.notes.push_back("Not here, and needed to play: " + names + ". The CD has " +
                             (missing.size() == 1 ? "it." : "them."));
    }
    const auto films = std::count_if(std::begin(kFilmList), std::end(kFilmList),
                                     [&](const Film &f) { return planned(plan, filmPath(f)); });
    if (films == 0)
        plan.notes.push_back("The films aren't here: add the CD (or a copy of it, or its image) to have them. The "
                             "game plays without them.");
    else if (size_t(films) < std::size(kFilmList))
        plan.notes.push_back("Some of the films aren't here. The game plays without them.");
    if (plan.notes.empty())
        plan.notes.push_back("The game's files and its films: everything on the CD that the game uses.");
}

// A film's size against the CD's; one cut short stops where it ends.
FileTest filmTest(int64_t size) {
    return [size](const stdfs::path &file) -> std::string {
        std::error_code ec;
        const auto found = stdfs::file_size(file, ec);
        if (ec)
            return "can't be read";
        if (int64_t(found) != size)
            return std::to_string(found) + " bytes, not the CD's " + std::to_string(size);
        return {};
    };
}

} // namespace

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, dir);
    return found.empty() ? detectFromTable(engineId, kFallback, dir) : found;
}

bool knownRelease(const stdfs::path &dir) {
    return !detectFromTable(kGameId, kVariants, dir).empty();
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    ImportPlan plan;
    if (addParts(plan, findParts(source)) == 0)
        return {};
    describe(engineId, plan);
    plan.addPatchLabel.clear(); // no patch for the game is known
    plan.addFolderLabel = "Add CD or Installed Game...";
    plan.addFolderTooltip = "Copy the game's CD too (a copy of it, or its image), or the game as its installer left it";
    return {plan};
}

bool addToImport(const std::string &engineId, ImportPlan &plan, const stdfs::path &source, std::string &message) {
    const Parts parts = findParts(source);
    if (!parts.install && !parts.cd) {
        message = "not LEGO Chess's CD, nor the game as its installer left it";
        return false;
    }
    if (addParts(plan, parts) == 0) {
        message = "its files are being copied already";
        return false;
    }
    describe(engineId, plan);
    return true;
}

// With western.res in its folder the program takes all three archives from
// there, else all three from the CD, and stops without any one of them
// ("MISSING CDROM", 0x4072c5 to 0x407471). An import has no CD but its own
// folder.
std::string missingParts(const stdfs::path &dir) {
    std::vector<std::string> missing;
    for (const std::string &name : kArchives)
        if (!fs::findFile(dir, name))
            missing.push_back(name);
    if (missing.empty())
        return {};
    return "LEGO Chess can't start without " + listed(missing) + ". " + (missing.size() == 1 ? "It's" : "They're") +
           " on its CD, but not in this folder.";
}

// A film that isn't there is passed over (0x40bde0).
std::string missingContent(const stdfs::path &dir) {
    const auto there = std::count_if(std::begin(kFilmList), std::end(kFilmList),
                                     [&](const Film &f) { return fs::findFile(dir, filmPath(f)).has_value(); });
    if (size_t(there) == std::size(kFilmList))
        return {};
    return std::string(there ? "Some of the films"
                             : "The films (the logos, the introduction, the stories' and the "
                               "ending)") +
           " are missing: they're only on the CD. Import the game again from the CD or its image, or copy the CD's "
           "intro folder into the game's.";
}

std::vector<FileCheck> gameFileChecks(const stdfs::path &dir) {
    if (!knownRelease(dir)) {
        std::vector<FileCheck> checks = releaseChecks(kFallback, kGameId, dir);
        for (const std::string &name : kArchives)
            checks.push_back({name, {}});
        return checks;
    }
    std::vector<FileCheck> checks = releaseChecks(kWholeRelease, kGameId, dir);
    for (const Film &film : kFilmList)
        if (fs::findFile(dir, filmPath(film)))
            checks.push_back({filmPath(film), filmTest(film.size)});
    return checks;
}

} // namespace reluva::legochess
