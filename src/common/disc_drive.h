// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors
#pragma once
// A drive whose files are a disc image's (docs/common/disc-drive.md): the
// disc's folders laid out in a folder of this machine, each file there at
// its size, its bytes read off the image the first time it's opened, so
// that the file layers, which work on this machine's files, serve a disc
// they'd otherwise need copied out whole.
#include "common/iso9660.h"
#include "common/types.h"
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>

namespace reluva {

/** A disc image's files, as a folder of this machine's the file layers can serve. */
class DiscDrive {
public:
    /**
     * Opens `image` (a cue sheet or an .iso) and lays its files out in
     * `cache`, made if need be: in a folder of its own there, emptied of
     * any disc laid out before. It fails for a `cache` that holds other
     * files than a disc's laid out by this.
     */
    Error open(const std::filesystem::path &image, const std::filesystem::path &cache,
               IsoImage::Names names = IsoImage::Names::kPrimary);
    /** The disc's files, each its size; a file's bytes are there once fetch() has read them. */
    const std::filesystem::path &folder() const { return _folder; }
    /** The disc's file system. */
    const IsoImage &image() const { return _image; }
    /**
     * Reads the disc's file at `host` (a path in folder()) off the image,
     * unless it has been already; any other path is left alone. Safe from
     * any thread.
     * @return False if it's one of the disc's files and couldn't be read.
     */
    bool fetch(const std::filesystem::path &host) const;
    /** How many of the disc's files have been read off it. */
    size_t fetched() const;

private:
    IsoImage _image;
    std::filesystem::path _folder;
    std::map<std::string, const IsoFile *> _files; // by their path in folder(), '/' between
    mutable std::mutex _mutex;
    mutable std::set<std::string> _fetched;
    mutable std::unique_ptr<IsoTrackReader> _reader;
};

} // namespace reluva
