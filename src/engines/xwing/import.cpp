// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/xwing/import.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/md5.h"
#include "engines/xwing/detection.h"

#include <algorithm>
#include <memory>
#include <system_error>

namespace reluva::xwing {

namespace {

namespace stdfs = std::filesystem;

/** A CD to import from: a folder of its files, or its image. */
class Disc {
public:
    /**
     * CD `wanted` (0 for either) from `source`: the CD, a copy of it, its
     * image, or a folder of images, which may hold both CDs'.
     */
    Disc(const stdfs::path &source, int wanted) {
        std::error_code ec;
        const bool isFolder = stdfs::is_directory(source, ec);
        // A chosen image is that CD, whatever else is beside it.
        if (!isFolder && openImage(source, 0)) {
            if (wanted && _number != wanted)
                _number = 0;
            return;
        }
        _folder = isFolder ? source : source.parent_path();
        _number = cdNumber(folderLookup(_folder));
        if (_number && (!wanted || _number == wanted))
            return;
        _number = 0;
        for (const stdfs::path &file : discImagesIn(_folder))
            if (openImage(file, wanted))
                return;
    }

    /** Which CD it is: 1 or 2, or 0 for neither. */
    int number() const { return _number; }

    FileLookup lookup() const { return _image ? imageLookup(_image) : folderLookup(_folder); }

    /** Adds the file at `onCd` to `plan`, into the folder `to` ("" or ending in '/'), if it's there. */
    void addFile(ImportPlan &plan, const std::string &onCd, const std::string &to) const {
        const std::string name = onCd.substr(onCd.find_last_of('/') + 1);
        if (_image) {
            if (const IsoFile *f = _image->find(onCd))
                addFromImage(plan, *f, to + name);
        } else if (const auto path = fs::findFile(_folder, onCd)) {
            std::error_code ec;
            plan.files.emplace_back(*path, to + name, stdfs::file_size(*path, ec));
        }
    }

    /**
     * Adds everything under the folder `onCd` to `plan`, into the folder `to`.
     * @return How many files.
     */
    size_t addFolder(ImportPlan &plan, const std::string &onCd, const std::string &to) const {
        if (!_image) {
            const auto folder = fs::findDirectory(_folder, onCd);
            return folder ? addFolderToImport(plan, *folder, to) : 0;
        }
        const std::string prefix = fs::toLower(onCd) + "/";
        size_t added = 0;
        for (const IsoFile &f : _image->files()) {
            if (fs::toLower(f.path).rfind(prefix, 0) != 0)
                continue;
            addFromImage(plan, f, (to.empty() ? "" : to + "/") + f.path.substr(prefix.size()));
            ++added;
        }
        return added;
    }

private:
    static FileLookup imageLookup(std::shared_ptr<const IsoImage> image) {
        return [image = std::move(image)](const std::string &name) -> std::optional<FoundFile> {
            const IsoFile *f = image->find(name);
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

    // Whether `file` is the image of CD `wanted` (0 for either); kept if so.
    bool openImage(const stdfs::path &file, int wanted) {
        auto image = std::make_shared<IsoImage>();
        if (image->openFile(file))
            return false;
        const int number = cdNumber(imageLookup(image));
        if (number == 0 || (wanted && number != wanted))
            return false;
        _image = std::move(image);
        _number = number;
        return true;
    }

    void addFromImage(ImportPlan &plan, const IsoFile &f, const std::string &to) const {
        ImportPlan::File out(_image->track().file, to, f.size);
        out.disc = _image->track();
        out.discSector = f.sector;
        plan.files.push_back(std::move(out));
    }

    stdfs::path _folder;
    std::shared_ptr<const IsoImage> _image;
    int _number = 0;
};

// What the game reads from the CD in the drive, kept with the CD's own
// paths, where findCds looks for them.
void addCdFiles(ImportPlan &plan, const Disc &cd) {
    const std::string number = std::to_string(cd.number());
    const std::string to = "cd" + number;
    cd.addFile(plan, "DISK" + number + ".ID", to + "/");
    cd.addFolder(plan, "WAVE", to + "/WAVE");
    cd.addFolder(plan, "MOVIES", to + "/MOVIES");
}

bool hasCd(const ImportPlan &plan, int number) {
    const std::string prefix = "cd" + std::to_string(number) + "/";
    return std::any_of(plan.files.begin(), plan.files.end(),
                       [&](const ImportPlan::File &f) { return f.to.rfind(prefix, 0) == 0; });
}

// Adds each CD the plan hasn't that `source` is or holds an image of; false
// if there's none.
bool addMissingCds(ImportPlan &plan, const stdfs::path &source) {
    bool added = false;
    for (int number = 1; number <= kCdCount; ++number) {
        if (hasCd(plan, number))
            continue;
        if (const Disc cd(source, number); cd.number() == number) {
            addCdFiles(plan, cd);
            added = true;
        }
    }
    return added;
}

// The import waits for both CDs: without one the game asks for it, and goes
// no further.
void offerMissingCds(ImportPlan &plan) {
    std::string missing;
    if (!hasCd(plan, 1))
        missing = "CD 1 for the prologue";
    if (!hasCd(plan, 2))
        missing += (missing.empty() ? "" : " and ") + std::string("CD 2 for battles 1 to 7");
    plan.addPatchLabel.clear();
    plan.addFolderLabel = missing.empty() ? "" : "Add Other Disc...";
    plan.addFolderTooltip = "Copy the other CD's speech and movies too, from the CD, a copy of it or its image";
    if (missing.empty())
        plan.incomplete.clear();
    else
        plan.incomplete = "The game reads its speech and movies from " + missing +
                          ": add it with \"Add Other Disc...\" (the CD, a copy of it or its image).";
}

} // namespace

std::vector<ImportPlan> planImport(const stdfs::path &source) {
    ImportPlan plan;
    std::error_code ec;
    if (const Disc cd(source, 1); cd.number() == 1) {
        const std::vector<DetectedGame> found = detectCd(cd.lookup());
        if (found.empty())
            return {};
        plan.game = found.front();
        cd.addFolder(plan, "ALLIANCE", "");
        std::string missing;
        for (const char *folder : {"FLIGHTMODELS", "MISSIONS", "RESDATA"})
            if (cd.addFolder(plan, folder, folder) == 0)
                missing += (missing.empty() ? "" : ", ") + std::string(folder);
        for (const char *document : {"README.TXT", "ALLIANCE.TXT", "ALLIANCE.RTF", "LICENSE.TXT"})
            cd.addFile(plan, std::string("INSTALL/") + document, "");
        if (!missing.empty())
            plan.notes.push_back("Not on this copy of the CD, so the game won't run: " + missing);
    } else if (stdfs::is_directory(source, ec)) {
        const std::vector<DetectedGame> found = detectGames(source);
        if (found.empty())
            return {};
        plan.game = found.front();
        addFolderToImport(plan, source, "", {"cd1", "cd2"});
        for (const stdfs::path &cd : findCds(source, {}))
            if (!cd.empty())
                addMissingCds(plan, cd);
    } else {
        return {};
    }
    addMissingCds(plan, source);
    offerMissingCds(plan);
    return {plan};
}

bool addToImport(ImportPlan &plan, const stdfs::path &source, std::string &message) {
    if (!addMissingCds(plan, source)) {
        const int number = Disc(source, 0).number();
        message = number ? "CD " + std::to_string(number) + " is being copied already"
                         : "not one of X-Wing Alliance's CDs, nor a copy of one";
        return false;
    }
    offerMissingCds(plan);
    return true;
}

} // namespace reluva::xwing
