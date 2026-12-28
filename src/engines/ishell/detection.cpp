// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/ishell/detection.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/setup_factory.h"
#include "common/stream.h"
#include "common/verify.h"
#include "engines/ishell/formats/document.h"
#include "engines/ishell/formats/media_db.h"
#include "engines/ishell/formats/scene.h"
#include "engines/ishell/game/element.h"

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <system_error>
#include <utility>

namespace reluva::ishell {

namespace stdfs = std::filesystem;

namespace {

const char *const kGameId = "crystalkey";
const char *const kProgram = "The Crystal Key v11.exe";
const char *const kDocuments = "Content/MEDIADB.DBB";
const char *const kUnknown = "The Crystal Key (unknown release)";
const char *const kInstaller = "Setup.exe";
// A file only on each CD, that the game can't be played without: the moves of the first world, and of the ship.
const char *const kFirstCdFile = "Content/Media/gate.txt";
const char *const kSecondCdFile = "Content/Media/ship.txt";
// The most of an installer read into memory; the game's is 1.5 MB.
constexpr uint64_t kMostInstaller = 16u << 20;

bool startsWith(const std::string &s, const char *start) {
    return s.rfind(start, 0) == 0;
}

/** Collects the game's files into a plan, the first found of each path. */
class Gatherer {
public:
    explicit Gatherer(ImportPlan &plan) : _plan(plan) {
        for (const ImportPlan::File &f : plan.files) {
            _paths.insert(fs::toLower(f.to));
            (void)spelled(f.to);
        }
    }

    bool has(const std::string &path) const { return _paths.count(fs::toLower(path)) != 0; }

    /** An install or a CD, or a copy of one. */
    void folder(const stdfs::path &dir) {
        if (!fs::findFile(dir, "Applic.run") && !fs::findDirectory(dir, "Content"))
            return;
        std::vector<std::pair<std::string, stdfs::path>> found;
        std::error_code ec;
        for (auto it = stdfs::recursive_directory_iterator(dir, ec); !ec && it != stdfs::recursive_directory_iterator();
             it.increment(ec))
            if (it->is_regular_file(ec))
                found.emplace_back(it->path().lexically_relative(dir).generic_string(), it->path());
        std::sort(found.begin(), found.end());
        for (const auto &[to, from] : found)
            add({from, to, stdfs::file_size(from, ec)});
        std::vector<uint8_t> installer;
        if (const auto file = fs::findFile(dir, kInstaller);
            file && !has(kProgram) && stdfs::file_size(*file, ec) <= kMostInstaller && readFile(*file, installer))
            unpack(*file, installer);
    }

    /** A CD's image. */
    void image(const stdfs::path &file) {
        IsoImage disc;
        if (disc.openFile(file, IsoImage::Names::kLong) ||
            std::none_of(disc.files().begin(), disc.files().end(),
                         [](const IsoFile &f) { return startsWith(fs::toLower(f.path), "content/"); }))
            return;
        for (const IsoFile &f : disc.files()) {
            ImportPlan::File out{disc.track().file, f.path, f.size};
            out.disc = disc.track();
            out.discSector = f.sector;
            add(std::move(out));
        }
        std::vector<uint8_t> installer;
        if (const IsoFile *f = disc.find(kInstaller);
            f && !has(kProgram) && !disc.readAll(*f, installer, kMostInstaller))
            unpack(disc.track().file, installer);
    }

private:
    void add(ImportPlan::File file) {
        if (!skippedByImport(file.to) && _paths.insert(fs::toLower(file.to)).second) {
            file.to = spelled(file.to);
            _plan.files.push_back(std::move(file));
        }
    }

    /** The path with its folders as they were first spelled: the CDs have both 102_Jung and 102_jung. */
    std::string spelled(const std::string &path) {
        std::string out;
        size_t from = 0;
        for (size_t slash = path.find('/'); slash != std::string::npos; slash = path.find('/', from)) {
            const std::string folder = out + path.substr(from, slash - from);
            out = _folders.emplace(fs::toLower(folder), folder).first->second + "/";
            from = slash + 1;
        }
        return out + path.substr(from);
    }

    void unpack(const stdfs::path &from, const std::vector<uint8_t> &installer) {
        std::vector<SetupFactoryFile> files;
        if (unpackSetupFactory(installer, files))
            return;
        for (SetupFactoryFile &f : files) {
            ImportPlan::File out{from, f.path, f.data.size()};
            out.contents = std::make_shared<const std::vector<uint8_t>>(std::move(f.data));
            add(std::move(out));
        }
    }

    ImportPlan &_plan;
    std::set<std::string> _paths;                // in lower case
    std::map<std::string, std::string> _folders; // their spelling, by lower case
};

/** `source` itself, then the folders in it: the player may keep an install and both CDs side by side. */
void gather(Gatherer &gatherer, const stdfs::path &source) {
    std::vector<stdfs::path> folders = {source};
    std::error_code ec;
    if (!fs::findDirectory(source, "Content"))
        for (const stdfs::directory_entry &e : stdfs::directory_iterator(source, ec))
            if (e.is_directory(ec))
                folders.push_back(e.path());
    std::sort(folders.begin() + 1, folders.end());
    // An install first: what it has may be changed, by the game or by hand.
    std::stable_partition(folders.begin(), folders.end(),
                          [](const stdfs::path &f) { return fs::findFile(f, kProgram).has_value(); });
    for (const stdfs::path &f : folders)
        gatherer.folder(f);
    for (const stdfs::path &f : folders)
        for (const stdfs::path &image : discImagesIn(f))
            gatherer.image(image);
}

std::string lacking(bool first, bool second) {
    if (first && second)
        return {};
    const char *const which = first ? "CD 2" : second ? "CD 1" : "both of its CDs";
    return std::string("The Crystal Key reads most of its places, films and sounds from its CDs as it runs, and this "
                       "lacks those of ") +
           which + ".";
}

bool readText(const stdfs::path &file, std::string &out) {
    std::vector<uint8_t> data;
    if (!readFile(file, data))
        return false;
    out.assign(data.begin(), data.end());
    return true;
}

/** The documents' archive, by its index: each must read as one. */
std::string testDocuments(const stdfs::path &index) {
    MediaDb db;
    if (Error err = db.open(index.parent_path()))
        return err.message;
    for (const MediaDb::Entry &entry : db.entries()) {
        std::string text;
        Document document;
        if (!db.read(entry.name, text))
            return entry.name + " can't be read";
        if (Error err = parseDocument(text, document))
            return entry.name + ": " + err.message;
    }
    return db.entries().empty() ? "has no documents" : std::string();
}

/** A text file of moves or of hot spots: columns between tabs. */
std::string testMoves(const stdfs::path &file) {
    std::string text;
    if (!readText(file, text))
        return "can't be read";
    return text.find('\t') == std::string::npos ? "has no columns" : std::string();
}

std::string testSaves(const stdfs::path &file) {
    std::string text;
    Table table;
    if (!readText(file, text))
        return "can't be read";
    return table.parse(text) ? std::string() : "isn't a table";
}

/** What the plan still needs, and how the launcher asks for it. */
void setIncomplete(ImportPlan &plan) {
    const Gatherer has(plan);
    const bool first = has.has(kFirstCdFile) && has.has(kProgram);
    plan.incomplete = lacking(first, has.has(kSecondCdFile));
    plan.addPatchLabel.clear(); // the game had no patch as a file of its own
    plan.addFolderLabel = plan.incomplete.empty() ? "" : "Add CD...";
    plan.addFolderTooltip = "Another of the game's two CDs (or a copy of it, or its image)";
}

} // namespace

const std::vector<GameVariant> &variants() {
    static const std::vector<GameVariant> kVariants = {
        {kGameId,
         "The Crystal Key (English, 1.1)",
         "en",
         "windows",
         {{kProgram, "167961cd3408a7bdf7bd4d49799dccbc", 172032},
          {kDocuments, "2375510afd955b3fced3703950080037", 2086270}}},
    };
    return kVariants;
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, variants(), dir);
    if (found.empty() && fs::findFile(dir, kProgram) && fs::findFile(dir, kDocuments))
        found.push_back({engineId, kGameId, kUnknown, "en", "windows"});
    return found;
}

bool skippedByImport(const std::string &relative) {
    const std::string path = fs::toLower(relative);
    if (startsWith(path, "quicktimeinstaller/") || startsWith(path, "irunin.") || path == "setup.exe" ||
        path == "logfile.txt" || path == "disk1cd" || path == "disk2cd")
        return true;
    // Macintosh folders' own icons, which came along: "Icon" and a character Windows shows otherwise.
    const std::string name = path.substr(path.find_last_of('/') + 1);
    return startsWith(name, "icon") && name.find('.') == std::string::npos;
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    ImportPlan plan;
    Gatherer gatherer(plan);
    gather(gatherer, source);
    // CD 1 or an install has the documents; CD 2 alone says nothing of which game it is but its marks.
    if (!gatherer.has(kDocuments) && !gatherer.has(kSecondCdFile))
        return {};
    plan.game = {engineId, kGameId, "The Crystal Key", "en", "windows"};
    if (std::vector<DetectedGame> found = detectGame(engineId, source); !found.empty())
        plan.game = found.front();
    plan.notes.push_back("The game's files, " + std::to_string(plan.files.size()));
    setIncomplete(plan);
    return {plan};
}

std::string missingParts(const stdfs::path &dir) {
    return lacking(fs::findFile(dir, kFirstCdFile).has_value(), fs::findFile(dir, kSecondCdFile).has_value());
}

Error verifyGameFiles(const std::string &gameId, const stdfs::path &dir) {
    static const std::vector<GameVariant> kByName = {{kGameId, "", "", "", {{kProgram, "", -1}, {kDocuments, "", -1}}}};
    std::vector<FileCheck> checks = releaseChecks(variants(), kByName, gameId, dir);
    checks.push_back({"Content/MEDIADB.IN1", testDocuments});
    checks.push_back({"Content/gmsv.tab", testSaves});
    for (const char *scene : {"102_Out/world1", "102_Plat/platnew", "102_Jung/jung", "102_City/city", "102_Ship/ship2"})
        checks.push_back({std::string("Content/Media/") + scene + ".scene", opensTest<Scene>()});
    for (const char *moves :
         {"out", "outh", "gate", "gateh", "platnew", "plath", "jung", "jungh", "city", "cityh", "ship", "shiph"})
        checks.push_back({std::string("Content/Media/") + moves + ".txt", testMoves});
    return verifyFiles(dir, checks);
}

bool addToImport(const std::string &engineId, ImportPlan &plan, const stdfs::path &source, std::string &message) {
    (void)engineId;
    const size_t before = plan.files.size();
    Gatherer gatherer(plan);
    gather(gatherer, source);
    const size_t added = plan.files.size() - before;
    if (added == 0) {
        message = "not one of The Crystal Key's CDs, or its files are being copied already";
        return false;
    }
    plan.notes.push_back(std::to_string(added) + " more of the game's files");
    setIncomplete(plan);
    return true;
}

} // namespace reluva::ishell
