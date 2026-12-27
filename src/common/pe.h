// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace reluva {

/**
 * A Windows executable or DLL (the PE/COFF format, from Microsoft's
 * published specification): what's needed to see what it holds and
 * needs, and to load it. 32-bit images (PE32) in full; 64-bit ones (PE32+)
 * as far as their headers. Addresses in it are RVAs (relative to the image
 * base) unless named otherwise.
 */
struct PeImage {
    uint16_t machine = 0; // 0x14c: x86
    uint16_t characteristics = 0;
    uint32_t timestamp = 0;
    bool pe32Plus = false;
    uint64_t imageBase = 0;
    uint32_t entryPoint = 0; // an RVA (relative to the image base); 0 if none
    uint32_t imageSize = 0;
    uint32_t headersSize = 0;
    uint32_t sectionAlignment = 0;
    uint32_t fileAlignment = 0;
    uint16_t subsystem = 0;
    std::string linkerVersion;

    /** A section of the image (.text, .data...): where it goes, and where its data is in the file. */
    struct Section {
        std::string name;
        uint32_t virtualAddress = 0;
        uint32_t virtualSize = 0;
        uint32_t rawOffset = 0;
        uint32_t rawSize = 0;
        uint32_t characteristics =
            0; // 0x20 code, 0x40 data, 0x80 bss; 0x20000000 exec, 0x40000000 read, 0x80000000 write
    };
    std::vector<Section> sections;

    /** A function or value the DLL exports. */
    struct Export {
        std::string name; // empty: by ordinal only
        uint32_t ordinal = 0;
        uint32_t rva = 0;
        std::string forwarder; // "DLL.Function" if it's forwarded elsewhere
    };
    std::string exportName; // the DLL's own name, as its export directory gives it
    std::vector<Export> exports;

    /** A function imported from a DLL. */
    struct Import {
        std::string name; // empty: by ordinal
        uint32_t ordinal = 0;
        uint32_t hint = 0;
        uint32_t iatRva = 0; // where the loader writes its address
    };
    /** A DLL the image needs, and what it takes from it. */
    struct ImportedDll {
        std::string name;
        std::vector<Import> functions;
    };
    std::vector<ImportedDll> imports;

    uint32_t relocationCount = 0;      // base relocations (to load it at another address)
    std::vector<uint32_t> relocations; // the RVAs of the 32-bit ones (HIGHLOW), which are all a PE32 has
    bool hasTls = false;               // thread-local storage callbacks
    // the resource directory
    uint32_t resourceRva = 0;
    uint32_t resourceSize = 0;
    std::vector<std::string> otherDirectories; // data directories present besides those above

    /** The file offset of an RVA, or -1 if it's in no section's file data. */
    int64_t fileOffset(uint32_t rva) const;
};

/** Reads an executable's headers and tables; fails if it isn't a PE image. */
Error parsePe(const std::vector<uint8_t> &file, PeImage &out);

/**
 * The data of the first resource of a type (16: the version information),
 * whatever its name and language; empty if there's none.
 */
std::vector<uint8_t> findResource(const PeImage &pe, const std::vector<uint8_t> &file, uint32_t type);

/**
 * The image's string table resources (type 6: blocks of 16 strings, block
 * n holding the ids (n - 1) * 16 to n * 16 - 1), by id, in UTF-8; the
 * first language of each block. Empty strings are left out.
 */
Error readPeStrings(const std::vector<uint8_t> &file, const PeImage &image, std::map<uint32_t, std::string> &out);

/** A resource by its type and its name, both numbers (RT_DIALOG is 5; a dialog's number). */
using PeResourceId = std::pair<uint32_t, uint32_t>;

/**
 * The data of every resource the image names by number, by type and name,
 * in its first language (as Windows' lookups fall back to it).
 */
Error readPeResources(const std::vector<uint8_t> &file, const PeImage &image,
                      std::map<PeResourceId, std::vector<uint8_t>> &out);

/**
 * `file` with the resources in `data` holding that data instead, in every
 * language they have (T30). The resource directory is written again in a
 * section of its own added at the file's end, which the image's directory
 * then points to; the new data is there, the rest still where it was. Fails
 * for a resource the image hasn't, or no room in its headers for another
 * section.
 */
Error replacePeResources(const std::vector<uint8_t> &file, const std::map<PeResourceId, std::vector<uint8_t>> &data,
                         std::vector<uint8_t> &out);

/**
 * The string tables (RT_STRING, 6) that hold the strings `strings` has
 * ids for, each written again with those (UTF-8) and its others kept: for
 * replacePeResources. Fails for a string whose table the image hasn't.
 */
Error peStringTables(const std::vector<uint8_t> &file, const PeImage &image,
                     const std::map<uint32_t, std::string> &strings, std::map<PeResourceId, std::vector<uint8_t>> &out);

/**
 * `file` with its string tables' strings that `strings` has ids for
 * replaced by those (UTF-8), the others kept (T28): the tables changed
 * written again as replacePeResources does. Fails for a string whose table
 * the image hasn't.
 */
Error replacePeStrings(const std::vector<uint8_t> &file, const std::map<uint32_t, std::string> &strings,
                       std::vector<uint8_t> &out);

} // namespace reluva
