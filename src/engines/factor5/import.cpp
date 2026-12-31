// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/factor5/import.h"

#include "common/fs.h"
#include "common/iso9660.h"
#include "common/text.h"
#include "engines/factor5/detection.h"

#include <memory>
#include <string_view>
#include <system_error>

namespace reluva::factor5 {

namespace {

namespace stdfs = std::filesystem;

/** The game's CD, or anything with its two bundles, to copy from: a folder, or an image. */
class Disc {
public:
    explicit Disc(const stdfs::path &source) {
        std::error_code ec;
        const bool isFolder = stdfs::is_directory(source, ec);
        // A chosen image is the CD, whatever else is beside it.
        if (!isFolder && openImage(source))
            return;
        _folder = isFolder ? source : source.parent_path();
        _data = cdDataFolder(folderLookup(_folder));
        if (!_data.empty())
            return;
        for (const stdfs::path &file : discImagesIn(_folder))
            if (openImage(file))
                return;
    }

    /** Whether it has the two bundles. */
    bool found() const { return !_data.empty(); }

    FileLookup lookup() const { return _image ? imageLookup(_image) : folderLookup(_folder); }

    /** Adds the file at `onCd` to `plan` as `to`, if it's there. */
    void addFile(ImportPlan &plan, const std::string &onCd, const std::string &to) const {
        if (_image) {
            if (const IsoFile *f = _image->find(onCd))
                addFromImage(plan, *f, to);
        } else if (const auto path = fs::findFile(_folder, onCd)) {
            std::error_code ec;
            plan.files.emplace_back(*path, to, stdfs::file_size(*path, ec));
        }
    }

    /** Adds the two bundles to `plan`. */
    void addData(ImportPlan &plan) const {
        for (const char *bundle : {"/BUNDLE.000", "/BUNDLE.001"})
            addFile(plan, _data + bundle, std::string(kCdData) + bundle);
    }

    /** Adds what the installer copies of the CD's `ROGUE` folder to `plan`. */
    void addInstall(ImportPlan &plan) const {
        const auto installed = [](const std::string &relative) {
            const std::string_view name = fs::withoutIsoVersion(relative);
            return !text::equalsIgnoreCase(name, "DATA/BUNDLE.000") && !text::equalsIgnoreCase(name, "DATA/BUNDLE.001");
        };
        if (_image) {
            const std::string prefix = "rogue/";
            for (const IsoFile &f : _image->files())
                if (fs::toLower(f.path).rfind(prefix, 0) == 0 && installed(f.path.substr(prefix.size())))
                    addFromImage(plan, f, f.path.substr(prefix.size()));
        } else if (const auto folder = fs::findDirectory(_folder, "ROGUE")) {
            addFolderToImport(plan, *folder, "", {}, installed);
        }
        for (ImportPlan::File &f : plan.files)
            if (text::equalsIgnoreCase(f.to, kRogueProgram))
                f.to = kRogueProgram;
    }

private:
    bool openImage(const stdfs::path &file) {
        auto image = std::make_shared<IsoImage>();
        if (image->openFile(file))
            return false;
        _data = cdDataFolder(imageLookup(image));
        if (_data.empty())
            return false;
        _image = std::move(image);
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
    std::string _data; // cdDataFolder's answer for it
};

bool hasCdData(const ImportPlan &plan) {
    return !cdDataFolder([&plan](const std::string &name) -> std::optional<FoundFile> {
                for (const ImportPlan::File &f : plan.files)
                    if (text::equalsIgnoreCase(f.to, name))
                        return FoundFile{f.size, {}};
                return std::nullopt;
            }).empty();
}

// The import waits for the CD's bundles: the game won't start without them.
void offerCd(ImportPlan &plan) {
    const bool complete = hasCdData(plan);
    plan.addPatchLabel.clear();
    plan.addFolderLabel = complete ? "" : "Add Disc...";
    plan.addFolderTooltip = "Copy what the installer left on the CD too, from the CD, a copy of it or its image";
    plan.incomplete = complete ? ""
                               : "The game reads its menus' pictures from its CD: add it with \"Add Disc...\" (the "
                                 "CD, a copy of it or its image).";
}

} // namespace

std::vector<ImportPlan> planImport(const stdfs::path &source) {
    ImportPlan plan;
    const Disc cd(source);
    std::error_code ec;
    // An install first, for the players it has, even with the CD's image beside its files.
    if (stdfs::is_directory(source, ec) && !detectGames(source).empty()) {
        plan.game = detectGames(source).front();
        addFolderToImport(plan, source);
        if (!hasCdData(plan)) {
            if (cd.found())
                cd.addData(plan);
            else if (const stdfs::path data = findCdData(source, {}); !data.empty())
                Disc(data.parent_path()).addData(plan);
        }
    } else if (cd.found() && !detectCd(cd.lookup()).empty()) {
        plan.game = detectCd(cd.lookup()).front();
        cd.addInstall(plan);
        cd.addData(plan);
        // Named as the installer names them; it leaves the last on the CD.
        cd.addFile(plan, "ROGUE.EXE", "ROGUE.EXE");
        cd.addFile(plan, "INSTALL/README.TXT", "README.TXT");
        cd.addFile(plan, "INSTALL/LICENSE.TXT", "License.txt");
        cd.addFile(plan, "INSTALL/ROGUE.DOC", "ROGUE.DOC");
    } else {
        return {};
    }
    offerCd(plan);
    return {plan};
}

bool addToImport(ImportPlan &plan, const stdfs::path &source, std::string &message) {
    if (hasCdData(plan)) {
        message = "the CD's files are being copied already";
        return false;
    }
    const Disc cd(source);
    if (!cd.found()) {
        message = "not Rogue Squadron 3D's CD, nor a copy of it or its image";
        return false;
    }
    cd.addData(plan);
    offerCd(plan);
    return true;
}

} // namespace reluva::factor5
