// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Battlegammon, and importing it from its CD, an image of the
// CD, or with an install's manual
// (docs/engines/director/games/battlegammon/formats/files.md).

#include "engines/director/detection.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/installshield_z.h"
#include "common/iso9660.h"
#include "common/md5.h"
#include "common/stream.h"
#include "common/text.h"
#include "common/verify.h"
#include "engines/director/formats/movie_file.h"
#include "video/avi.h"

#include <algorithm>
#include <functional>
#include <memory>
#include <optional>
#include <system_error>
#include <utility>

namespace reluva::director {

namespace stdfs = std::filesystem;

namespace {

const char *const kTitle = "Battlegammon";
const char *const kUnknown = "Battlegammon (unknown release)";
const char *const kMovie = "Battlegammon.dxr";
const char *const kLibrary = "Xtras/Notify.x32";
const char *const kManual = "Battlegammonmanual.PDF";
const char *const kIcon = "BG01.ICO";
const char *const kSetupArchive = "_SETUP.1";

// Every file the game reads as it plays, with the English release's sizes; the first two tell the release. Not
// among them are the help, a saved game, and Deaths.cxt, which no movie links.
const std::vector<FileSignature> kNeeded = {
    {kMovie, "9db603c455b2685b8f5462eb5f095b6c", 13332419},
    {kLibrary, "4c2872457c3f6fcc67338d14ff2e8770", 229376},
    {"Start.dxr", "", 14388},
    {"Purge.dxr", "", 25844},
    {"End.dxr", "", 213004},
    {"backGammonAPI.cxt", "", 37774},
    {"All AVI.cxt", "", 5224},
    {"dCAC.cxt", "", 6138610},
    {"dCRY.cxt", "", 4318650},
    {"dFUT.cxt", "", 5280932},
    {"dGOL.cxt", "", 2417958},
    {"dMAR.cxt", "", 4104110},
    {"dSKU.cxt", "", 4611620},
    {"Dice.cxt", "", 319088},
    {"Victory.cxt", "", 841504},
    {"AVI/mainmovie.avi", "", 15273386},
    {"AVI/gothic.avi", "", 28152544},
    {"AVI/gotback.avi", "", 9104896},
    {"AVI/canyon.avi", "", 13808280},
    {"AVI/canback.avi", "", 5528770},
    {"AVI/Sci_fi.avi", "", 20120546},
    {"AVI/sciback.avi", "", 8035260},
    {"2dCanyon.cfg", "", 5908},
    {"2dDesert.cfg", "", 5908},
    {"2dGothic.cfg", "", 5908},
    {"2drCanyon.cfg", "", 5908},
    {"2drDesert.cfg", "", 5908},
    {"2drGothic.cfg", "", 5908},
    {"3dCanyon.cfg", "", 5908},
    {"3dDesert.cfg", "", 5908},
    {"3dGothic.cfg", "", 5908},
    {"3drCanyon.cfg", "", 5908},
    {"3drDesert.cfg", "", 5908},
    {"3drGothic.cfg", "", 5908},
};

bool planned(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [&](const ImportPlan::File &f) { return text::equalsIgnoreCase(f.to, to); });
}

/** Detection's view of the files a plan would copy. */
FileLookup plannedFiles(const ImportPlan &plan) {
    return [&plan](const std::string &name) -> std::optional<FoundFile> {
        const auto f = std::find_if(plan.files.begin(), plan.files.end(), [&](const ImportPlan::File &file) {
            return text::equalsIgnoreCase(file.to, name);
        });
        if (f == plan.files.end())
            return std::nullopt;
        return FoundFile{f->size, [file = *f]() -> std::optional<std::string> {
                             if (!file.disc)
                                 return fs::md5File(file.from, kDetectionHashBytes);
                             IsoTrackReader reader;
                             std::vector<uint8_t> bytes(size_t(std::min(file.size, kDetectionHashBytes)));
                             if (reader.open(*file.disc) || reader.read(file.discSector, 0, bytes.data(), bytes.size()))
                                 return std::nullopt;
                             Md5 md5;
                             md5.update(bytes.data(), bytes.size());
                             return md5.hexDigest();
                         }};
    };
}

/** The game among the files `files` finds; none unless both that tell a release are there. */
std::vector<DetectedGame> detectAmong(const std::string &engineId, const FileLookup &files) {
    std::vector<DetectedGame> found = detectFromTable(engineId, variants(), files);
    if (found.empty() && files(kMovie) && files(kLibrary))
        found.push_back({engineId, kBattlegammonId, kUnknown, "en", "windows"});
    return found;
}

/** What setup leaves on the disk: two names no other program is known to have together. */
bool isInstall(const stdfs::path &dir) {
    return fs::findFile(dir, kManual) && fs::findFile(dir, kIcon);
}

/** The manual, out of the CD's installer: unpacked here, as it's small and the archive may be on an image. */
void addManual(ImportPlan &plan, const stdfs::path &from, const InstallShieldZSource &archive) {
    std::vector<InstallShieldZFile> files;
    if (planned(plan, kManual) || readInstallShieldZ(archive, files))
        return;
    for (const InstallShieldZFile &file : files) {
        std::vector<uint8_t> bytes;
        if (!text::equalsIgnoreCase(file.path.substr(file.path.find_last_of('/') + 1), kManual) ||
            extractInstallShieldZFile(archive, file, bytes))
            continue;
        ImportPlan::File manual{from, kManual, bytes.size()};
        manual.contents = std::make_shared<const std::vector<uint8_t>>(std::move(bytes));
        plan.files.push_back(std::move(manual));
        return;
    }
}

/** What a folder has of the game: the CD, a copy of it, or an install. */
void addFolder(ImportPlan &plan, const stdfs::path &dir) {
    if (!fs::findFile(dir, kMovie) && !isInstall(dir))
        return;
    addFolderToImport(plan, dir, {}, {}, takenByImport);
    if (const auto archive = fs::findFile(dir, kSetupArchive))
        addManual(plan, *archive, installShieldZSource(*archive));
}

/** The same of a CD's image. */
void addImage(ImportPlan &plan, const stdfs::path &file) {
    IsoImage disc;
    if (disc.openFile(file, IsoImage::Names::kLong) || !disc.find(kMovie))
        return;
    for (const IsoFile &f : disc.files()) {
        if (!takenByImport(f.path) || planned(plan, f.path))
            continue;
        ImportPlan::File out{disc.track().file, f.path, f.size};
        out.disc = disc.track();
        out.discSector = f.sector;
        plan.files.push_back(std::move(out));
    }
    IsoTrackReader reader;
    if (const IsoFile *archive = disc.find(kSetupArchive); archive && !reader.open(disc.track()))
        addManual(plan, disc.track().file,
                  {kSetupArchive, archive->size, [&reader, archive](uint64_t offset, std::span<uint8_t> out) {
                       return !reader.read(archive->sector, offset, out.data(), out.size());
                   }});
}

/** `source` itself, then the folders in it, then the images in any of them: the first found of each file is taken. */
void gather(ImportPlan &plan, const stdfs::path &source) {
    std::error_code ec;
    std::vector<stdfs::path> folders = {stdfs::is_regular_file(source, ec) ? source.parent_path() : source};
    for (const stdfs::directory_entry &e : stdfs::directory_iterator(folders.front(), ec))
        if (e.is_directory(ec))
            folders.push_back(e.path());
    std::stable_sort(folders.begin() + 1, folders.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    for (const stdfs::path &dir : folders)
        addFolder(plan, dir);
    for (const stdfs::path &dir : folders)
        for (const stdfs::path &image : discImagesIn(dir))
            addImage(plan, image);
}

/** What's missing of the files the game reads, by `has`, as a sentence for the player. */
std::string lacking(const std::function<bool(const std::string &)> &has) {
    if (!has(kMovie))
        return "Battlegammon runs from its CD, and the CD's files aren't here: its installer copies only the manual "
               "and an icon.";
    std::string first;
    size_t others = 0;
    for (const FileSignature &file : kNeeded)
        if (!has(file.name)) {
            if (first.empty())
                first = file.name;
            else
                ++others;
        }
    if (first.empty())
        return {};
    return "Battlegammon reads all of its CD's files as it plays, and this lacks " + first +
           (others ? " and " + std::to_string(others) + " more." : ".");
}

/** What the plan holds, what it still needs, and how the launcher asks for it. */
void describe(ImportPlan &plan) {
    plan.incomplete = lacking([&](const std::string &name) { return planned(plan, name); });
    plan.notes = {std::to_string(plan.files.size()) + " of the game's files" +
                  (planned(plan, kManual) ? ", its manual among them" : "")};
    plan.addPatchLabel.clear(); // no patch for the game is known
    plan.addFolderLabel = plan.incomplete.empty() ? "" : "Add CD...";
    plan.addFolderTooltip = "The game's CD (or a copy of it, or its image)";
}

/** A film: an AVI whose frames can be shown, and which is as long as it says. */
std::string testFilm(const stdfs::path &file) {
    std::vector<uint8_t> data;
    if (!readFile(file, data))
        return "can't be read";
    constexpr size_t kHeader = 8; // "RIFF" and the size of the rest
    if (data.size() >= kHeader && std::equal(data.begin(), data.begin() + 4, "RIFF") &&
        data.size() < kHeader + uint64_t(readLE32(data.data() + 4)))
        return "is cut short";
    avi::Decoder film;
    if (!film.load(std::make_unique<MemoryReadStream>(std::move(data))) || !film.canDecode() || film.frameCount() == 0)
        return "isn't a film Reluva can show";
    return {};
}

/** The pieces' places: 28 lines of 15 (docs/engines/director/games/battlegammon/formats/cfg.md). */
std::string testPlaces(const stdfs::path &file) {
    std::vector<uint8_t> data;
    if (!readFile(file, data))
        return "can't be read";
    const bool whole = std::count(data.begin(), data.end(), ';') == 28 &&
                       std::count(data.begin(), data.end(), '(') == ptrdiff_t{28} * 15;
    return whole ? std::string() : "hasn't a place for every piece";
}

std::string testLibrary(const stdfs::path &file) {
    std::vector<uint8_t> data;
    if (!readFile(file, data))
        return "can't be read";
    return data.size() > 2 && data[0] == 'M' && data[1] == 'Z' ? std::string() : "isn't a Windows library";
}

FileTest formatTest(const std::string &name) {
    const std::string extension = fs::toLower(stdfs::path(name).extension().string());
    if (extension == ".dxr" || extension == ".cxt")
        return opensTest<MovieFile>();
    if (extension == ".avi")
        return testFilm;
    return extension == ".cfg" ? testPlaces : testLibrary;
}

} // namespace

const std::vector<GameVariant> &variants() {
    static const std::vector<GameVariant> kVariants = {
        {kBattlegammonId, "Battlegammon (English)", "en", "windows", {kNeeded[0], kNeeded[1]}},
    };
    return kVariants;
}

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found = detectAmong(engineId, folderLookup(dir));
    if (found.empty() && isInstall(dir))
        found.push_back({engineId, kBattlegammonId, kTitle, "en", "windows"});
    if (!found.empty() && !missingParts(dir).empty())
        found.front().description += " (without its CD's files: import it from the CD to play)";
    return found;
}

bool takenByImport(const std::string &relative) {
    const std::string path = fs::toLower(fs::withoutIsoVersion(relative));
    if (path == fs::toLower(kLibrary) || path == fs::toLower(kManual))
        return true;
    if (path.starts_with("avi/"))
        return path.ends_with(".avi");
    if (path.find('/') != std::string::npos)
        return false;
    for (const char *extension : {".dxr", ".cxt", ".cfg", ".bbg", ".hlp", ".cnt", ".ico"})
        if (path.ends_with(extension))
            return true;
    return false;
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    ImportPlan plan;
    gather(plan, source);
    if (plan.files.empty())
        return {};
    plan.game = {engineId, kBattlegammonId, kTitle, "en", "windows"};
    if (std::vector<DetectedGame> found = detectAmong(engineId, plannedFiles(plan)); !found.empty())
        plan.game = found.front();
    describe(plan);
    return {plan};
}

bool addToImport(ImportPlan &plan, const stdfs::path &source, std::string &message) {
    const size_t before = plan.files.size();
    gather(plan, source);
    if (plan.files.size() == before) {
        message = "not Battlegammon's CD, or its files are being copied already";
        return false;
    }
    if (std::vector<DetectedGame> found = detectAmong(plan.game.engineId, plannedFiles(plan)); !found.empty())
        plan.game = found.front();
    describe(plan);
    return true;
}

std::string missingParts(const stdfs::path &dir) {
    return lacking([&](const std::string &name) { return fs::findFile(dir, name).has_value(); });
}

Error verifyGameFiles(const stdfs::path &dir) {
    GameVariant release = variants().front();
    release.files = kNeeded;
    // An unlisted release's files may differ from the listed one's without being damaged.
    if (detectFromTable({}, variants(), dir).empty())
        for (FileSignature &file : release.files)
            file = {file.name, "", -1};
    std::vector<FileCheck> checks = releaseChecks({release}, kBattlegammonId, dir);
    for (FileCheck &check : checks)
        check.test = [listed = check.test, reads = formatTest(check.name)](const stdfs::path &file) {
            std::string wrong = listed ? listed(file) : std::string();
            return wrong.empty() ? reads(file) : wrong;
        };
    return verifyFiles(dir, checks);
}

} // namespace reluva::director
