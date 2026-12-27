// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// Microsoft cabinets (.cab, "MSCF"), as Windows Installer's setups keep
// their files, a set of them across discs or files. See
// docs/common/cabinet.md.

#include "common/iso9660.h"
#include "common/lzx.h"
#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace reluva {

/** Where one cabinet of a set is: a file, a file on a disc's image, or bytes in memory. */
struct CabinetVolume {
    /** Its file name, as the cabinet before it names it ("Data11.cab"): checked against that. */
    std::string name;
    /** The cabinet; on a disc's image, the image file. */
    std::filesystem::path file;
    /** On a disc's image: its data track, and the cabinet's first sector there. */
    std::optional<IsoTrack> disc;
    uint32_t discSector = 0;
    /** Its bytes. */
    uint64_t size = 0;
    /**
     * When it's held in memory (a stream of a Windows Installer database):
     * its bytes, `size` of them; `file` then only names it in messages.
     */
    std::shared_ptr<const std::vector<uint8_t>> bytes;
};

/** A folder: files packed together, one after another, in one run of data blocks. */
struct CabinetFolder {
    /** How it's packed, as stored: the method in the low 4 bits (0 none, 1 MSZIP, 2 Quantum, 3 LZX). */
    uint16_t compression = 0;
    /** Its blocks in one cabinet: a folder going on into the next cabinet has a part in each. */
    struct Part {
        size_t volume = 0;
        uint64_t offset = 0; ///< of its first block, in the cabinet
        uint32_t blocks = 0;
    };
    std::vector<Part> parts;
};

/** A file of the set. */
struct CabinetFile {
    /** As stored, in UTF-8, '\' between folders. */
    std::string name;
    uint32_t size = 0;
    /** Where it starts in its folder's unpacked data. */
    uint32_t offset = 0;
    /** Its folder, by index in the set's. */
    size_t folder = 0;
    uint16_t date = 0;
    uint16_t time = 0;
    uint16_t attributes = 0;
};

/**
 * A set of cabinets read as one: their folders, a folder that runs on from
 * one cabinet into the next joined, and their files, each listed once.
 */
struct CabinetSet {
    std::vector<CabinetVolume> volumes;
    /** Bytes kept free in each data block's header, by volume. */
    std::vector<uint8_t> blockReserve;
    std::vector<CabinetFolder> folders;
    /** In the order the cabinets list them. */
    std::vector<CabinetFile> files;

    /** The first file named `name`, exactly; -1 if none. */
    long find(std::string_view name) const;
};

/**
 * Reads the headers, folders and file lists of a set of cabinets, given
 * in order, as Microsoft's cabinet format lays them out. Fails if one
 * isn't a cabinet, they aren't one set in that order (its set number, its
 * index, the names each gives the next), or the set has a cabinet before
 * the first or after the last given: their files couldn't be unpacked.
 */
Error readCabinetSet(std::vector<CabinetVolume> volumes, CabinetSet &out);

/**
 * Unpacks a set's files, each straight to a sink, a block at a time: for
 * files one after another in a folder, the folder is unpacked once, never
 * held whole. A file before the last one in the folder starts it again.
 * Uncompressed, MSZIP and LZX folders are read; Quantum ones aren't.
 * Every block's checksum is checked where it has one.
 */
class CabinetReader {
public:
    explicit CabinetReader(std::shared_ptr<const CabinetSet> set) : _set(std::move(set)) {}

    /**
     * File `index`'s bytes, given to `sink` in pieces, in order; an error
     * from `sink` stops it and is returned.
     */
    Error extract(size_t index, const std::function<Error(const uint8_t *data, size_t size)> &sink);

private:
    // Reads `n` bytes at `at` in a volume, opening it the first time.
    Error readVolume(size_t volume, uint64_t at, uint8_t *out, size_t n);
    // One data block's raw bytes, a block cut between cabinets joined.
    Error readBlock(std::vector<uint8_t> &data, uint16_t &unpacked);
    Error nextBlock();
    Error start(size_t folder);

    struct Open {
        std::ifstream file;
        IsoTrackReader disc;
        bool open = false;
    };

    std::shared_ptr<const CabinetSet> _set;
    std::vector<std::unique_ptr<Open>> _open;
    size_t _folder = SIZE_MAX;
    size_t _part = 0;
    uint32_t _block = 0;  // the next one, in its part
    uint64_t _offset = 0; // of the next block, in the part's cabinet
    uint64_t _end = 0;    // in the folder's unpacked data: where the last block unpacked ends
    size_t _blockSize = 0;
    // The last block unpacked, after what it may copy from (MSZIP's 32 KiB
    // before; an LZX folder's decoder keeps its own).
    std::vector<uint8_t> _window;
    std::unique_ptr<LzxDecoder> _lzx;
    int _lzxWindowBits = 0;
};

/** A file of the set unpacked whole into memory, for a small one. */
Error extractCabinetFile(const std::shared_ptr<const CabinetSet> &set, size_t index, std::vector<uint8_t> &out);

} // namespace reluva
