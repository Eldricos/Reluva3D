// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Recognising Phantom of the Knight, and importing it from its CD, an
// image of the CD, or an install
// (docs/engines/terraglyph/games/phantom/systems/game-files.md).

#include "engines/terraglyph/detection.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/md5.h"
#include "common/text.h"

#include <algorithm>
#include <cstdio>
#include <memory>
#include <optional>
#include <system_error>

namespace reluva::terraglyph {

namespace {

namespace stdfs = std::filesystem;

// By the program and its rooms' objects, the same on the CD and in an
// install.
const std::vector<GameVariant> kVariants = {
    {kPhantomId,
     "Scooby-Doo! Phantom of the Knight (English)",
     "en",
     "windows",
     {{"Scooby.exe", "c36473c3204c10d75eebf0241e35aee8", 483377},
      {"object.ini", "aafe695ae3f6c2db91858661e28e1c6c", 28788}}},
};

// The same game by its files' names alone, for releases not in kVariants:
// used only when nothing there matches. object.ini tells it from Jinx at
// the Sphinx, whose program is Scooby.exe too.
const std::vector<GameVariant> kFallback = {
    {kPhantomId,
     "Scooby-Doo! Phantom of the Knight (unknown release)",
     "",
     "windows",
     {{"Scooby.exe", "", -1}, {"object.ini", "", -1}}},
};

// What the installer copies from the CD's Scooby folder that the game reads.
const char *const kGameFiles[] = {"Scooby.exe", "binkw32.dll", "object.ini"};

// The CD's Scooby folder, where the program reads the rest (0x42e740).
constexpr const char *kCdGameFolder = "Scooby/";

// What it reads there besides the films. The pictures may be split, as
// TGIFILE1.ART to TGIFILE5.ART (0x433618), and the strings are in one
// file for each language (0x43cf0b); each is taken where a release has it.
const char *const kCdFiles[] = {"MUSIC.DAT",    "SFX.DAT",      "VOICE.DAT",    "TGIFILE.ART",  "TGIFILE1.ART",
                                "TGIFILE2.ART", "TGIFILE3.ART", "TGIFILE4.ART", "TGIFILE5.ART", "object.ini"};

// The languages' endings, as the program's table at 0x46ff68 has them,
// in capitals as the CD has them.
const char *const kLanguages[] = {"CHI", "DAN", "DUT", "ENG", "FIN", "FRE", "GER", "ITA",
                                  "JAP", "KOR", "NOR", "POL", "POR", "RUS", "SPA", "SWE"};

// The films are BK.001 to BK.999 (0x437348); this CD skips some numbers.
constexpr int kLastFilm = 999;

// The empty file at the CD's root the program finds its drive by (0x43fee0).
constexpr const char *kCdMarker = "Phantom.CD";

uint64_t sizeOf(const stdfs::path &file) {
    std::error_code ec;
    const auto n = stdfs::file_size(file, ec);
    return ec ? 0 : uint64_t(n);
}

stdfs::path folderOf(const stdfs::path &source) {
    std::error_code ec;
    return stdfs::is_directory(source, ec) ? source : source.parent_path();
}

bool planned(const ImportPlan &plan, const std::string &to) {
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [&](const ImportPlan::File &f) { return text::equalsIgnoreCase(f.to, to); });
}

std::string filmName(int number) {
    char name[16];
    std::snprintf(name, sizeof name, "BK.%03d", number);
    return name;
}

// A tree of files to take the game from: a folder, or a disc's image.
class Medium {
public:
    explicit Medium(stdfs::path folder) : _folder(std::move(folder)) {}
    explicit Medium(std::shared_ptr<const IsoImage> image) : _image(std::move(image)) {}

    bool has(const std::string &path) const { return file(path, path).has_value(); }

    // `path` copied to `to`; none if it isn't there.
    std::optional<ImportPlan::File> file(const std::string &path, const std::string &to) const {
        if (_image) {
            const IsoFile *f = _image->find(path);
            if (!f)
                return std::nullopt;
            ImportPlan::File out{_image->track().file, to, f->size, std::nullopt, std::nullopt};
            out.disc = _image->track();
            out.discSector = f->sector;
            return out;
        }
        const auto found = fs::findFile(_folder, path);
        if (!found)
            return std::nullopt;
        return ImportPlan::File{*found, to, sizeOf(*found), std::nullopt, std::nullopt};
    }

    // Detection's view of the files under `prefix` ("" or "Scooby/").
    FileLookup lookup(const std::string &prefix) const {
        if (!_image)
            return folderLookup(prefix.empty() ? _folder : _folder / prefix);
        return [image = _image, prefix](const std::string &name) -> std::optional<FoundFile> {
            const IsoFile *f = image->find(prefix + name);
            if (!f)
                return std::nullopt;
            return FoundFile{f->size, [image, file = *f]() -> std::optional<std::string> {
                                 IsoTrackReader reader;
                                 std::vector<uint8_t> bytes(size_t(std::min<uint64_t>(file.size, kDetectionHashBytes)));
                                 if (reader.open(image->track()) ||
                                     reader.read(file.sector, 0, bytes.data(), bytes.size()))
                                     return std::nullopt;
                                 Md5 md5;
                                 md5.update(bytes.data(), bytes.size());
                                 return md5.hexDigest();
                             }};
        };
    }

private:
    stdfs::path _folder;
    std::shared_ptr<const IsoImage> _image;
};

// The two parts of the game a source can hold: the program and its files
// (an install, or the CD's Scooby folder), and the CD.
struct Parts {
    std::optional<std::pair<Medium, std::string>> game; // and the folder in it, "" or "Scooby/"
    std::optional<Medium> cd;
};

bool hasGame(const Medium &m, const std::string &prefix) {
    return m.has(prefix + "Scooby.exe") && m.has(prefix + "object.ini");
}

void look(Parts &parts, const Medium &m) {
    const bool cd = m.has(kCdMarker) && hasGame(m, kCdGameFolder);
    if (!parts.game) {
        if (hasGame(m, ""))
            parts.game.emplace(m, "");
        else if (cd)
            parts.game.emplace(m, kCdGameFolder);
    }
    if (!parts.cd && cd)
        parts.cd.emplace(m);
}

// What `source` holds: itself, the folders directly in it (an install and
// a copy of the CD side by side), and the images of a CD in it, the
// first of each part found.
Parts findParts(const stdfs::path &source) {
    Parts parts;
    const stdfs::path folder = folderOf(source);
    std::error_code ec;
    if (!stdfs::is_directory(folder, ec))
        return parts;
    look(parts, Medium(folder));
    std::vector<stdfs::path> children;
    for (const auto &entry : stdfs::directory_iterator(folder, ec))
        if (entry.is_directory(ec))
            children.push_back(entry.path());
    std::sort(children.begin(), children.end(), [](const stdfs::path &a, const stdfs::path &b) {
        return fs::windowsNameLess(a.filename().string(), b.filename().string());
    });
    for (const stdfs::path &child : children)
        look(parts, Medium(child));
    for (const stdfs::path &file : discImagesIn(folder)) {
        if (parts.game && parts.cd)
            break;
        auto image = std::make_shared<IsoImage>();
        if (!image->openFile(file))
            look(parts, Medium(std::move(image)));
    }
    return parts;
}

void add(ImportPlan &plan, const Medium &medium, const std::string &from, const std::string &to) {
    if (!planned(plan, to))
        if (auto f = medium.file(from, to))
            plan.files.push_back(std::move(*f));
}

// Adds the parts' files the plan hasn't yet; how many it added.
size_t addParts(ImportPlan &plan, const Parts &parts) {
    const size_t before = plan.files.size();
    if (parts.game) {
        const auto &[medium, prefix] = *parts.game;
        for (const char *name : kGameFiles)
            add(plan, medium, prefix + name, name);
    }
    if (parts.cd) {
        const std::string cd = kCdFolder;
        const std::string game = cd + kCdGameFolder;
        add(plan, *parts.cd, kCdMarker, cd + kCdMarker);
        for (const char *name : kCdFiles)
            add(plan, *parts.cd, std::string(kCdGameFolder) + name, game + name);
        for (const char *language : kLanguages) {
            const std::string name = std::string("SCOOBY.") + language;
            add(plan, *parts.cd, kCdGameFolder + name, game + name);
        }
        for (int film = 1; film <= kLastFilm; ++film)
            add(plan, *parts.cd, kCdGameFolder + filmName(film), game + filmName(film));
    }
    return plan.files.size() - before;
}

void noteImport(ImportPlan &plan) {
    plan.notes.clear();
    plan.incomplete.clear();
    const bool game = planned(plan, "Scooby.exe") && planned(plan, "object.ini");
    const bool cd = planned(plan, std::string(kCdFolder) + kCdMarker);
    if (!game)
        plan.incomplete = "Add Phantom of the Knight's CD, or the folder it was installed to, to import it.";
    else if (!cd)
        plan.incomplete = "Add Phantom of the Knight's CD (or a copy of it, or its image) to import it: the "
                          "game reads it as it plays.";
    if (!game)
        plan.notes.push_back("The game's own files aren't here: add its CD (or a copy of it), or the folder it "
                             "was installed to (the one with Scooby.exe).");
    if (!cd)
        plan.notes.push_back("The CD's own files (its pictures, sounds and films, in its Scooby folder) aren't "
                             "here: add the CD, a copy of it or its image. The game reads them from the CD as it "
                             "plays.");
    if (plan.notes.empty())
        plan.notes.push_back("The game's files and its CD's: everything the game needs.");
}

} // namespace

std::vector<DetectedGame> detectGame(const std::string &engineId, const stdfs::path &dir) {
    std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, dir);
    return found.empty() ? detectFromTable(engineId, kFallback, dir) : found;
}

std::vector<ImportPlan> planImport(const std::string &engineId, const stdfs::path &source) {
    const Parts parts = findParts(source);
    if (!parts.game && !parts.cd)
        return {};
    ImportPlan plan;
    plan.game = DetectedGame{engineId, kPhantomId, kFallback[0].description, "en", "windows"};
    if (parts.game) {
        const auto &[medium, prefix] = *parts.game;
        std::vector<DetectedGame> found = detectFromTable(engineId, kVariants, medium.lookup(prefix));
        if (found.empty())
            found = detectFromTable(engineId, kFallback, medium.lookup(prefix));
        if (!found.empty())
            plan.game = found[0];
    }
    addParts(plan, parts);
    noteImport(plan);
    plan.addPatchLabel.clear(); // no patch for the game is known
    plan.addFolderLabel = "Add CD or Installed Game...";
    plan.addFolderTooltip = "Copy the game's CD too (a copy of it, or its image), or the game as its installer left it";
    return {plan};
}

bool addToImport(ImportPlan &plan, const stdfs::path &source, std::string &message) {
    const Parts parts = findParts(source);
    if (!parts.game && !parts.cd) {
        message = "not Phantom of the Knight's CD, nor the game as its installer left it";
        return false;
    }
    if (addParts(plan, parts) == 0) {
        message = "its files are being copied already";
        return false;
    }
    noteImport(plan);
    return true;
}

} // namespace reluva::terraglyph
