// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once
// Every installer and disc image an import reads, as an Archive
// (docs/common/install-archives.md): a folder, a .zip, a disc's image, an
// InstallShield cabinet or .Z archive, a Wise or Setup Factory installer,
// or one of COMPRESS.EXE's files, opened by openInstallArchive() whichever
// it is, so that an import takes its files the one way.
#include "common/archive.h"
#include "common/iso9660.h"
#include "common/types.h"
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>

namespace reluva {

/** An installer's or an image's files, with their sizes. */
class InstallArchive : public Archive {
public:
    /** What it is: "folder", "zip", "disc", "installshield", "installshield-z", "wise", "setup-factory", "compress". */
    virtual const char *kind() const = 0;
    /** A file's size once unpacked; none if it hasn't the file. */
    virtual std::optional<uint64_t> size(std::string_view name) const = 0;
    /**
     * Writes a file to `out`, telling `progress` the bytes written so far;
     * false from it stops. Whole, unless the format can give it in pieces.
     */
    virtual Error copyTo(std::string_view name, std::ostream &out,
                         const std::function<bool(uint64_t written)> &progress = {}) const;
};

/** How a file is opened: which names a disc image's files go by. */
struct InstallArchiveOptions {
    IsoImage::Names discNames = IsoImage::Names::kLong;
    /** The largest installer read whole to look in it (a Setup Factory one). */
    uint64_t wholeLimit = uint64_t(256) << 20;
};

/**
 * Opens `path` as whichever it is, by its name and its first bytes: a
 * folder, a .zip or .pk3, a .cue or .iso, an InstallShield header (.hdr)
 * or .Z, a Wise or Setup Factory installer, a COMPRESS.EXE file.
 */
Error openInstallArchive(const std::filesystem::path &path, std::unique_ptr<InstallArchive> &out,
                         const InstallArchiveOptions &options = {});

} // namespace reluva
