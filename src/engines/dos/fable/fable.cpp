// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Fable (Telstar, 1996): its releases, its CD, and how it runs on the DOS
// machine (docs/engines/dos/games/fable/README.md).

#include "engines/dos/fable/fable.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/md5.h"
#include "common/verify.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>

namespace reluva::dos::fable {

namespace {

namespace stdfs = std::filesystem;

const std::vector<GameVariant> kVariants = {
    {kGameId,
     "Fable (English, 1.00E)",
     "en",
     "dos",
     {{"FABLE.EXE", "b0f71d0fea38a0254ad7ae4ebcaef40c", 436559},
      {"PART1.DAT", "e1f07d2b5d0ae9929ef6aa476aec5b5f", 7462688},
      {"PART2.DAT", "31d77964e82939b18803d5f8781b9875", 6223365},
      {"PART3.DAT", "94934ba776c936109c16246c38a9c03b", 6575683},
      {"PART4.DAT", "3cd5afce53fcbca5c1e4963418b98476", 2637630},
      {"HERO.DAT", "f97de6d7e45a4c2fe527085f9c8d5327", 4182577},
      {"MISC.DAT", "0d6ba60ea88e3f503ea50255f468426a", 1180300}}},
};

// The install's files, as the game's setup copies them from its CD: the
// program is FABLE.EX_ there, the same bytes.
struct InstallFile {
    const char *onCd;
    const char *installed;
};
constexpr std::array<InstallFile, 9> kInstall = {{{"FABLE.EX_", "FABLE.EXE"},
                                                  {"PART1.DAT", "PART1.DAT"},
                                                  {"PART2.DAT", "PART2.DAT"},
                                                  {"PART3.DAT", "PART3.DAT"},
                                                  {"PART4.DAT", "PART4.DAT"},
                                                  {"HERO.DAT", "HERO.DAT"},
                                                  {"MISC.DAT", "MISC.DAT"},
                                                  {"HMIDRV.386", "HMIDRV.386"},
                                                  {"HMIDET.386", "HMIDET.386"}}};

// What the game reads from its CD as it plays, by size: its speech, its
// scenery, its sounds and its movies.
struct CdFile {
    const char *name;
    uint64_t size;
};
constexpr std::array<CdFile, 9> kCdFiles = {{{"DISK.ID", 14},
                                             {"SPEECH.DAT", 211158712},
                                             {"DECORS.DAT", 21315402},
                                             {"SOUNDS.DAT", 11746305},
                                             {"TITLE.DAT", 1707097},
                                             {"TITLE.WAV", 8069182},
                                             {"PRESENT.IMX", 6688109},
                                             {"INTRO.IMX", 45822473},
                                             {"OUTRO.IMX", 20078128}}};

// The English disc's volume label, which the game checks *(seen, not traced)*.
constexpr const char *kLabel = "FABLE_ENGLISH";
// The start of DISK.ID on the English disc.
constexpr std::string_view kDiskId = "FABLE V1.00E";

uint64_t sizeOf(const stdfs::path &p) {
    std::error_code e;
    const uint64_t n = stdfs::file_size(p, e);
    return e ? 0 : n;
}

// The CD: a folder of its files (the CD, or a copy of it), or its image
// in the folder (a cue sheet or an .iso), known by its DISK.ID.
class Disc {
public:
    bool open(const stdfs::path &source) {
        std::error_code e;
        _folder = stdfs::is_directory(source, e) ? source : source.parent_path();
        if (const auto id = fs::findFile(_folder, "DISK.ID"); id && marked(read(*id)))
            return true;
        for (const stdfs::path &file : discImagesIn(_folder)) {
            auto image = std::make_shared<IsoImage>();
            if (image->openFile(file))
                continue;
            std::vector<uint8_t> bytes;
            const IsoFile *id = image->find("DISK.ID");
            if (id && !image->readAll(*id, bytes, 64) && marked(std::string(bytes.begin(), bytes.end()))) {
                _image = std::move(image);
                return true;
            }
        }
        return false;
    }

    // The file at `onCd` copied to `to`; none if it isn't there.
    std::optional<ImportPlan::File> file(const std::string &onCd, const std::string &to) const {
        if (_image) {
            const IsoFile *f = _image->find(onCd);
            return f ? std::optional(fromImage(*f, to)) : std::nullopt;
        }
        const auto path = fs::findFile(_folder, onCd);
        if (!path)
            return std::nullopt;
        return ImportPlan::File{*path, to, sizeOf(*path)};
    }

    // Every file at the disc's top, each into `to`. Its folders (DirectX's
    // installer) the game doesn't use.
    std::vector<ImportPlan::File> topFiles(const std::string &to) const {
        std::vector<ImportPlan::File> out;
        if (_image) {
            for (const IsoFile &f : _image->files())
                if (f.path.find('/') == std::string::npos)
                    out.push_back(fromImage(f, to + f.path));
            return out;
        }
        std::error_code e;
        for (const stdfs::directory_entry &entry : stdfs::directory_iterator(_folder, e))
            if (entry.is_regular_file(e))
                out.push_back({entry.path(), to + entry.path().filename().string(), sizeOf(entry.path())});
        // Taken in name order, so an import's order is the same everywhere.
        std::stable_sort(out.begin(), out.end(),
                         [](const ImportPlan::File &a, const ImportPlan::File &b) { return a.to < b.to; });
        return out;
    }

private:
    static bool marked(const std::string &id) { return id.starts_with(kDiskId); }

    static std::string read(const stdfs::path &p) {
        std::ifstream in(p, std::ios::binary);
        std::string s(64, '\0');
        in.read(s.data(), std::streamsize(s.size()));
        s.resize(size_t(in.gcount()));
        return s;
    }

    ImportPlan::File fromImage(const IsoFile &f, const std::string &to) const {
        ImportPlan::File out{_image->track().file, to, f.size};
        out.disc = _image->track();
        out.discSector = f.sector;
        return out;
    }

    stdfs::path _folder;
    std::shared_ptr<const IsoImage> _image;
};

const std::string kNeedsCd = "Fable reads its speech, scenery and movies from its CD as it plays: add the CD with "
                             "\"Add Disc...\" (the CD, a copy of it or its image).";

void addCd(ImportPlan &plan, const Disc &cd) {
    for (ImportPlan::File &f : cd.topFiles(std::string(kCdFolder) + "/"))
        plan.files.push_back(std::move(f));
    plan.incomplete.clear();
    plan.addFolderLabel.clear();
}

bool hasCd(const ImportPlan &plan) {
    const std::string prefix = std::string(kCdFolder) + "/";
    return std::ranges::any_of(plan.files, [&](const ImportPlan::File &f) { return f.to.starts_with(prefix); });
}

// The [PROGRAM] part of the game's settings, as its setup wrote it: the
// language and the install's type, whose values aren't known; this
// release's own when there's none.
std::string programSettings(const stdfs::path &game) {
    std::string out = "[PROGRAM]\r\nLanguage    = 3\r\nType        = 3\r\n";
    const auto cfg = fs::findFile(game, "FABLE.CFG");
    if (!cfg)
        return out;
    std::ifstream in(*cfg, std::ios::binary);
    std::string line;
    std::string kept;
    bool inProgram = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.starts_with("["))
            inProgram = line.starts_with("[PROGRAM]");
        if (inProgram && !line.empty())
            kept += line + "\r\n";
    }
    return kept.empty() ? out : kept;
}

} // namespace

std::vector<DetectedGame> detect(const stdfs::path &dir) {
    return detectFromTable("dos", kVariants, dir);
}

std::string missingParts(const stdfs::path &dir) {
    const auto cd = fs::findDirectory(dir, kCdFolder);
    for (const CdFile &f : kCdFiles)
        if (!cd || !fs::findFile(*cd, f.name))
            return kNeedsCd;
    return {};
}

std::vector<ImportPlan> planImport(const stdfs::path &source) {
    ImportPlan plan;
    plan.addPatchLabel.clear();
    plan.addFolderLabel = "Add Disc...";
    plan.addFolderTooltip = "Copy the game's CD, which it reads as it plays (the CD, a copy of it or its image)";
    Disc cd;
    if (cd.open(source)) {
        for (const InstallFile &f : kInstall)
            if (std::optional<ImportPlan::File> file = cd.file(f.onCd, f.installed))
                plan.files.push_back(std::move(*file));
        if (plan.files.size() != kInstall.size())
            return {};
        plan.game = {"dos", kGameId, kVariants[0].description, "en", "dos"};
        addCd(plan, cd);
        plan.notes = {"The game from its CD, as its setup installs it, and the CD's files for it to read as it plays."};
        return {std::move(plan)};
    }
    std::error_code e;
    const stdfs::path folder = stdfs::is_directory(source, e) ? source : source.parent_path();
    std::vector<DetectedGame> found = detect(folder);
    if (found.empty())
        return {};
    plan.game = std::move(found[0]);
    addFolderToImport(plan, folder);
    if (missingParts(folder).empty()) {
        plan.addFolderLabel.clear();
        plan.notes = {"The installed game, with its CD's files."};
    } else {
        plan.incomplete = kNeedsCd;
        plan.notes = {"The installed game, with any games saved in it."};
    }
    return {std::move(plan)};
}

bool addToImport(ImportPlan &plan, const stdfs::path &source, std::string &message) {
    if (plan.game.gameId != kGameId)
        return false;
    Disc cd;
    if (!cd.open(source)) {
        message = "That isn't Fable's CD: there's no DISK.ID of the English release in it, nor an image of the CD.";
        return false;
    }
    if (hasCd(plan)) {
        message = "Fable's CD is in the import already.";
        return false;
    }
    addCd(plan, cd);
    message = "Fable's CD added.";
    return true;
}

Error verifyGameFiles(const stdfs::path &dir) {
    std::vector<FileCheck> checks = releaseChecks(kVariants, kGameId, dir);
    checks.push_back({"HMIDRV.386", {}});
    for (const CdFile &f : kCdFiles)
        checks.push_back({std::string(kCdFolder) + "/" + f.name, [size = f.size](const stdfs::path &file) {
                              return sizeOf(file) == size ? std::string()
                                                          : std::string("isn't the CD's: its size differs");
                          }});
    return verifyFiles(dir, checks);
}

namespace {

// The machine's card as its setup writes it, by HMI's driver IDs in
// HMIDRV.386: the SB16's for 16-bit stereo, which moves its samples on
// the one channel it's given, so the high one; the Pro's 8-bit stereo,
// and the Sound Blaster's, as SETUP.INI names them; -1 for none.
std::string digitalSettings(const std::optional<pc::SoundBlaster::Settings> &card) {
    if (!card)
        return "[DIGITAL]\r\nDeviceName  = No Digital Device\r\nDeviceIRQ   = 0\r\nDeviceDMA   = 0\r\n"
               "DevicePort  = 0x0\r\nDeviceID    = -1\r\n";
    using Model = pc::SoundBlaster::Model;
    const bool sixteen = card->model == Model::kSb16;
    const bool pro = card->model == Model::kSbPro || card->model == Model::kSbPro2;
    std::ostringstream s;
    s << "[DIGITAL]\r\nDeviceName  = "
      << (sixteen ? "Sound Blaster 16"
          : pro   ? "Sound Blaster Pro"
                  : "Sound Blaster")
      << "\r\nDeviceIRQ   = " << card->irq << "\r\nDeviceDMA   = " << (sixteen ? card->highDma : card->dma)
      << "\r\nDevicePort  = 0x" << std::hex << card->base << "\r\nDeviceID    = 0x"
      << (sixteen ? 0xe018
          : pro   ? 0xe001
                  : 0xe000)
      << "\r\n";
    return s.str();
}

} // namespace

Error hostOptions(const stdfs::path &game, const stdfs::path &saves, HostOptions &options) {
    const auto cd = fs::findDirectory(game, kCdFolder);
    if (!cd)
        return Error::fail(kNeedsCd);
    options.drives = {{'C', game}, {'D', *cd}};
    options.cdDrives = "D";
    options.labels = {{'D', kLabel}};
    options.saves = saves;
    options.program = "C:\\FABLE.EXE";
    options.environment = {"PATH=C:\\", "COMSPEC=C:\\COMMAND.COM"};
    const stdfs::path written = saves / "C";
    std::error_code e;
    stdfs::create_directories(written, e);
    std::ofstream out(written / "FABLE.CFG", std::ios::binary | std::ios::trunc);
    out << "\r\n" << programSettings(game) << "\r\n" << digitalSettings(options.soundBlaster);
    if (!out)
        return Error::fail("Can't write the game's settings in " + written.string() + ".");
    return {};
}

} // namespace reluva::dos::fable
