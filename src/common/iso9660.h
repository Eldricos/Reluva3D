// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/code_page.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/**
 * Where a disc image's data track is: the image file, the track's first
 * sector in it, and how each sector holds its 2048 bytes of data.
 */
struct IsoTrack {
    std::filesystem::path file;
    uint64_t offset = 0;   // bytes to the track's first sector
    int sectorSize = 2048; // 2048, or 2352 (raw) or 2336 (mode 2)
    int dataOffset = 0;    // the data's place in a sector: 16 in a raw mode 1 sector, 24 in mode 2
    uint64_t size = 0;     // bytes in the track, or zero to use the rest of the file
};

/** A file on a disc's data track. */
struct IsoFile {
    std::string path; // from the disc's root, in UTF-8, '/' between folders, without ";1"
    uint64_t size = 0;
    uint32_t sector = 0; // its first, counted from the track's
};

/** Reads a data track's sectors, a file's bytes at a time. */
class IsoTrackReader {
public:
    /**
     * Opens the track's file; it fails if the file can't be read or the
     * track doesn't fit in it, or its data doesn't fit in a sector.
     */
    Error open(const IsoTrack &track);
    /** Whether the extent fits in the data track. */
    bool contains(uint32_t sector, uint64_t size) const;
    /** `n` bytes of the data from `at` on, in the sectors from `sector` on. */
    Error read(uint32_t sector, uint64_t at, void *out, size_t n);

private:
    IsoTrack _track;
    std::ifstream _in;
    uint64_t _sectors = 0;
};

/**
 * A disc image's data track and its files (ISO 9660), for taking a game's
 * files off its CD's image without the CD. The names are the primary
 * volume's (8.3 capitals on most discs) unless long ones are asked for.
 * Files over several extents (larger than 4 GB) aren't read.
 */
class IsoImage {
public:
    /** Which names a file goes by where the disc has two. */
    enum class Names {
        kPrimary, ///< The primary volume's.
        kLong,    ///< Joliet's, as Windows 95 and later show them; the primary's on a disc without.
    };

    /**
     * Reads the file system of `track`.
     * @param codePage What the primary volume's names are written in: ISO 9660 allows them ASCII alone, but a
     *        Japanese disc can have its own characters there. Joliet's need none.
     */
    Error open(const IsoTrack &track, Names names = Names::kPrimary,
               text::CodePage codePage = text::CodePage::kWestern);
    /**
     * The same, of the first data track of a cue sheet (.cue) whose
     * images are beside it, or of an image of 2048-byte sectors (.iso).
     */
    Error openFile(const std::filesystem::path &cueOrIso, Names names = Names::kPrimary,
                   text::CodePage codePage = text::CodePage::kWestern);

    /** The data track it was opened on (a .cue's or .iso's, as found). */
    const IsoTrack &track() const { return _track; }
    /** The volume's name ("SITH"), in UTF-8. */
    const std::string &volume() const { return _volume; }
    /** Every file, folders left out, in the order of the disc's folders. */
    const std::vector<IsoFile> &files() const { return _files; }
    /** The file at `path` ('/' or '\' between folders), in any case; null if none. */
    const IsoFile *find(std::string_view path) const;
    /** The files directly in `folder` (in any case), by name. */
    std::vector<const IsoFile *> filesIn(std::string_view folder) const;
    /** All of a small file, up to `limit` bytes. */
    Error readAll(const IsoFile &file, std::vector<uint8_t> &out, uint64_t limit = 1u << 20) const;

private:
    // How a disc's folders are being read: those the one read is in, and
    // the bytes of all of them so far.
    struct Walk {
        std::set<uint32_t> ancestors;
        uint64_t bytes = 0;
    };
    Error readFolder(IsoTrackReader &reader, uint32_t sector, uint32_t size, const std::string &prefix, int depth,
                     Walk &walk);

    IsoTrack _track;
    std::string _volume;
    bool _joliet = false;                                // the names being read are Joliet's
    text::CodePage _codePage = text::CodePage::kWestern; // the primary volume's names'
    std::vector<IsoFile> _files;
};

/** The disc images in `folder`, by name: its cue sheets and .iso files. */
std::vector<std::filesystem::path> discImagesIn(const std::filesystem::path &folder);

} // namespace reluva
