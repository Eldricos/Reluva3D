// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <optional>
#include <functional>
#include <span>
#include <string>
#include <vector>

namespace reluva {

/**
 * A 32-bit program in the LE or LX format (the Linear Executable of OS/2 2
 * and of DOS extenders such as DOS/4GW; docs/common/le.md): its header and
 * tables, as the file has them. Offsets are from the file's start.
 */
struct LeImage {
    bool lx = false;     // LX rather than LE
    uint32_t stub = 0;   // the MZ stub whose e_lfanew leads to the header; 0 without one
    uint32_t header = 0; // where the header is
    uint16_t cpu = 0;    // 1: 286, 2: 386, 3: 486
    uint16_t system = 0; // 1: OS/2, 2: Windows, 3: DOS 4, 4: Windows 386
    uint32_t moduleVersion = 0;
    uint32_t moduleFlags = 0;
    uint32_t pageSize = 0;
    // LE: the size of the last page, the others being pageSize. LX: the
    // shift that turns a page's place into bytes.
    uint32_t lastPageOrShift = 0;
    uint32_t dataPages = 0; // where the pages are; the header's field is from the stub
    uint32_t autoData = 0;  // the object with the automatic data, from 1; 0 for none
    uint32_t heapSize = 0;
    uint32_t stackSize = 0; // LX only

    // Where it starts and its stack: an object from 1 (0: none) and an offset in it.
    uint32_t eipObject = 0;
    uint32_t eip = 0;
    uint32_t espObject = 0;
    uint32_t esp = 0;

    /** A part of it, loaded as one: code or data. */
    struct Object {
        uint32_t size = 0; // in memory
        uint32_t base = 0; // where it asks to be
        uint32_t flags = 0;
        uint32_t firstPage = 0; // in the page table, from 1
        uint32_t pageCount = 0;
        /** What the flags say: readable 1, writable 2, executable 4, zero-filled 0x100, 32-bit 0x2000. */
        ///@{
        bool isReadable() const { return flags & 1; }
        bool isWritable() const { return flags & 2; }
        bool isCode() const { return flags & 4; }
        bool is32Bit() const { return flags & 0x2000; }
        ///@}
    };
    std::vector<Object> objects;

    /** A page of an object, and where its bytes are. */
    struct Page {
        enum Kind : uint16_t {
            kStored = 0,
            kIterated = 1,
            kInvalid = 2,
            kZeroFilled = 3,
            kRange = 4,
            kCompressed = 5, // LX's later "iterated 2"
        };
        uint16_t kind = kStored; // a value not among those is kept as it is
        uint32_t offset = 0;     // in the file; 0 for none (an LE page number of 0)
        uint32_t size = 0;       // in the file
    };
    std::vector<Page> pages;

    /** A name, and the entry it's for. */
    struct Name {
        std::string name;
        uint16_t ordinal = 0;
    };
    std::string name;                     // the module's, from its resident names
    std::string description;              // from its non-resident names; often empty
    std::vector<Name> residentNames;      // but the module's own
    std::vector<Name> nonResidentNames;   // but the description
    std::vector<std::string> importNames; // the modules it imports from, from 1

    /** A place in it that others may call, by ordinal. */
    struct Entry {
        enum Kind : uint8_t { k16Bit = 1, kCallGate = 2, k32Bit = 3, kForwarder = 4 };
        uint16_t ordinal = 0;
        uint8_t kind = k32Bit;
        uint8_t flags = 0;   // 1: exported, 2: shared data
        uint16_t object = 0; // from 1; for a forwarder, the module it's in, from 1
        uint32_t offset = 0; // for a forwarder, the ordinal or where the name is
    };
    std::vector<Entry> entries;
    /** The entry with an ordinal, or null. */
    const Entry *entry(uint16_t ordinal) const;

    // The fixups: for each page and one more, where its records start in the
    // records' table.
    std::vector<uint32_t> fixupPages;
    uint32_t fixupRecords = 0;
    uint32_t importProcedures = 0; // where the imported procedures' names are

    /** The address an object and an offset in it come to, where the objects ask to be. */
    uint32_t address(uint32_t object, uint32_t offset) const;
};

/**
 * Where a program's LE or LX header is, and the MZ stub that leads to it (0
 * without one), as parseLe finds them, without reading any further; false
 * if there's none.
 */
bool findLeHeader(std::span<const uint8_t> file, uint32_t &stub, uint32_t &header);

/**
 * Finds a program's LE or LX header, either at its start or by an MZ stub
 * whose e_lfanew leads to one (the first such, as a program bound to its
 * DOS extender has the extender first), and reads its tables. Fails if
 * there's none, it's packed (naming the packer where it's known), or its
 * object or page tables run past the end. Names and entries that do are
 * left out.
 */
Error parseLe(std::span<const uint8_t> file, LeImage &out);

/** One fixup: a place in a page, and what goes there. */
struct LeFixup {
    /** What goes there: the low four bits of the record's first byte. */
    enum Source : uint8_t {
        kByte = 0,
        kSelector = 2,
        kPointer16 = 3, // 16-bit offset and selector
        kOffset16 = 5,
        kPointer32 = 6, // 32-bit offset and selector
        kOffset32 = 7,
        kRelative32 = 8, // from the end of the four bytes
    };
    /** What it's the address of: the low two bits of the record's second byte. */
    enum Target : uint8_t { kInternal = 0, kImportOrdinal = 1, kImportName = 2, kEntry = 3 };

    uint32_t page = 0;  // in the page table, from 0
    int16_t offset = 0; // in the page; one that crosses into the next page is listed in both
    uint8_t sourceByte = 0;
    uint8_t flags = 0;
    /** The parts of the two bytes. */
    ///@{
    Source source() const { return Source(sourceByte & 0x0f); }
    Target target() const { return Target(flags & 3); }
    bool isAlias() const { return sourceByte & 0x10; }
    ///@}
    // kInternal: an object from 1. Imports: a module from 1. kEntry: an ordinal.
    uint16_t object = 0;
    // kInternal: the offset in the object (none for kSelector). kImportOrdinal:
    // the ordinal. kImportName: where the name is in the procedures' names.
    uint32_t targetOffset = 0;
    uint32_t additive = 0; // added to an import's or entry's address
};

/**
 * Every fixup, page by page and in the file's order, a record with a list
 * of places being one for each. None if the header gives no fixup page
 * table. Fails if the tables run past the end, or an internal fixup's
 * object isn't there.
 */
Error readLeFixups(std::span<const uint8_t> file, const LeImage &image, std::vector<LeFixup> &out);

/**
 * An object's bytes as the file has them, before fixups, as long as its
 * size in memory: the pages after the file's last are zeros, as are invalid
 * and zero-filled pages, and bytes after a page's end. Fails for iterated
 * and compressed pages, which aren't read.
 * @param number From 1.
 */
Error readLeObject(std::span<const uint8_t> file, const LeImage &image, uint32_t number, std::vector<uint8_t> &out);

/** An object as loaded: its bytes, at an address. */
struct LeLoadedObject {
    uint32_t address = 0;
    std::vector<uint8_t> bytes;
};

/** Where to load a program's objects. */
struct LeLoadOptions {
    // Each object's address, by number from 1 at [0]; empty: where they ask to be.
    std::vector<uint32_t> addresses;
    // Each object's selector, for fixups that want one; empty: such fixups fail.
    std::vector<uint16_t> selectors;
    // Each object's selector's base: a 16-bit offset to the object (and a
    // 16:16 pointer's) is written from there, as a 16-bit object in a
    // segment of its own wants; a 32-bit one is still its address. Empty:
    // all 0, as a flat program's.
    std::vector<uint32_t> bases;
    /**
     * An imported procedure's address: from `module` (as the file names it),
     * by its ordinal or, where `name` isn't empty, its name. Unset, or
     * nullopt, the load fails, as DOS has no modules of its own.
     */
    std::function<std::optional<uint32_t>(const std::string &module, uint32_t ordinal, const std::string &name)> import;
};

/**
 * Loads every object and applies the fixups, for the objects at the
 * addresses given. Fails as readLeObject and readLeFixups do, or for a fixup
 * to an import `options.import` doesn't give, or that wants its selector,
 * to an entry that isn't there, or wanting a selector without one.
 */
Error loadLe(std::span<const uint8_t> file, const LeImage &image, const LeLoadOptions &options,
             std::vector<LeLoadedObject> &out);

} // namespace reluva
