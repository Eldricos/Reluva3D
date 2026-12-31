// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/detection.h"
#include "common/iso9660.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>

namespace reluva {

/** A tree of files a game is imported from: a folder, or a disc's image. */
class ImportSource {
public:
    explicit ImportSource(std::filesystem::path folder) : _folder(std::move(folder)) {}
    explicit ImportSource(std::shared_ptr<const IsoImage> image) : _image(std::move(image)) {}

    /** The folder it is; empty for a disc's image. */
    const std::filesystem::path &folder() const { return _folder; }

    /** Whether there's a file at `path` ('/' between folders, in any case). */
    bool has(const std::string &path) const;
    /** `path` copied to `to` in the import; none if it isn't there. */
    std::optional<ImportPlan::File> file(const std::string &path, const std::string &to) const;
    /** The InstallShield cabinet whose header is at `path`; null if there's none Reluva reads. */
    std::shared_ptr<const InstallShieldCabinet> cabinet(const std::string &path) const;
    /** Detection's view of the files under `prefix` ("", or a folder with '/' at its end). */
    FileLookup lookup(const std::string &prefix = {}) const;

private:
    std::filesystem::path _folder;
    std::shared_ptr<const IsoImage> _image;
};

/** File `index` of `cabinet`, unpacked to `to` in the import. */
ImportPlan::File cabinetFile(const std::shared_ptr<const InstallShieldCabinet> &cabinet, size_t index,
                             const std::string &to);

/**
 * Tells `look` each place under `source` a game's files may be: the folder
 * itself (`source`'s own, when it's a file), the folders directly in it,
 * by name (an install and a copy of the CD side by side), then the disc
 * images in it, which are opened as they're come to. Stops once `look`
 * returns false: it has all it wants.
 * @param names which of a disc's names its files go by.
 */
void forEachImportSource(const std::filesystem::path &source, const std::function<bool(const ImportSource &)> &look,
                         IsoImage::Names names = IsoImage::Names::kPrimary);

} // namespace reluva
