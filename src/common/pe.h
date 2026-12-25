// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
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
    uint64_t stackReserve = 0; // SizeOfStackReserve: the main thread's stack, and a thread's unless it asks for more
    uint64_t stackCommit = 0;  // SizeOfStackCommit: how much of it is committed at first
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
    bool hasTls = false;               // a thread-local storage directory is named (tls: its contents)
    // the resource directory
    uint32_t resourceRva = 0;
    uint32_t resourceSize = 0;
    std::vector<std::string> otherDirectories; // data directories present besides those above

    /**
     * The thread-local storage directory (the specification's ".tls
     * Section"), as the file has it: its addresses are VAs for the image
     * at imageBase, which the loader relocates.
     */
    struct Tls {
        uint32_t directoryRva = 0;
        uint64_t start = 0;     // Raw Data Start VA: the template each thread's block starts as a copy of
        uint64_t end = 0;       // Raw Data End VA: where the template ends (windows.md has why it's one past)
        uint64_t index = 0;     // Address of Index: where the loader writes the module's TLS index
        uint64_t callbacks = 0; // Address of Callbacks: a list of VAs, ending in 0
        uint32_t zeroFill = 0;  // bytes of zeros after the template
        uint32_t characteristics = 0;
        std::vector<uint64_t> callbackList; // the list's VAs, as the file has them; at most 64
        /** The block's alignment, in bytes, by bits 23:20 as IMAGE_SCN_ALIGN_* gives it; 0 if they give none. */
        uint32_t alignment() const;
    };
    std::optional<Tls> tls; // none without a directory, or if it isn't all in the file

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

} // namespace reluva
