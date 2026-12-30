// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <map>
#include <span>
#include <string>
#include <vector>

namespace reluva {

/**
 * A 16-bit Windows executable, DLL or font file (the NE format, from
 * Microsoft's published description; docs/common/ne.md): what it's made of,
 * and its resources. Offsets are from the file's start.
 */
struct NeImage {
    std::string name;        // the module's, from its resident names
    std::string description; // from its non-resident names; often empty
    uint16_t flags = 0;      // 1: one automatic data segment, 2: one for each instance, 0x8000: a library
    uint16_t windowsVersion = 0;
    uint8_t targetSystem = 0; // 2: Windows
    /** Whether it's a library rather than a program. */
    bool isLibrary() const { return flags & 0x8000; }

    /** A code or data segment. */
    struct Segment {
        uint32_t offset = 0; // 0: nothing in the file, all zeros
        uint32_t size = 0;   // in the file
        uint32_t memorySize = 0;
        uint16_t flags = 0; // 1: data, 8: iterated, 0x100: has relocations
        /** Whether it's data rather than code. */
        bool isData() const { return flags & 1; }
    };
    std::vector<Segment> segments;
    std::vector<std::string> modules; // the modules it imports from
    uint32_t importedNames = 0;       // where their names, and those of what it imports, are

    // How it starts. Segments are numbered from 1, 0 being none.
    uint16_t autoData = 0;    // the segment with its variables, stack and local heap
    uint16_t heapSize = 0;    // bytes to add to it
    uint16_t stackSize = 0;   // and these before them
    uint16_t codeSegment = 0; // where it starts, or a library is initialised
    uint16_t codeOffset = 0;
    uint16_t stackSegment = 0;
    uint16_t stackOffset = 0; // 0: the end of the stack in the automatic data segment

    /** A place in it that others may call, by ordinal. */
    struct Entry {
        uint16_t ordinal = 0; // from 1
        uint8_t segment = 0;
        uint8_t flags = 0; // 1: exported, 2: it uses the one automatic data segment
        uint16_t offset = 0;
        /** Whether it's exported, and not just called from another segment. */
        bool isExported() const { return flags & 1; }
    };
    std::vector<Entry> entries;                 // by ordinal, which may skip some
    std::map<std::string, uint16_t> exportedAs; // ordinals by name, as written
    /** The entry with an ordinal, or null. */
    const Entry *entry(uint16_t ordinal) const;

    /** A resource's type or name: a number, or else a name. */
    struct Id {
        uint16_t number = 0;
        std::string name; // empty: a number
        /** Whether it's the number `n`. */
        bool is(uint16_t n) const { return name.empty() && number == n; }
        /** Equal when both are the same number, or the same name, letters' case included. */
        bool operator==(const Id &) const = default;
    };
    /** A resource, and where its data is. Its size may take in padding: sizes are in whole units. */
    struct Resource {
        Id type;
        Id id;
        uint32_t offset = 0;
        uint32_t size = 0;
        uint32_t entry = 0; ///< where its entry in the resource table is, in the file
    };
    std::vector<Resource> resources;
    uint16_t resourceShift = 0; ///< resources' places and sizes are in units of 1 << this

    /** The first resource of a type and number, or null. */
    const Resource *find(uint16_t type, uint16_t id) const;
};

/** Windows' resource types, as numbered in NE and PE files. */
enum ResourceType : uint16_t {
    kResourceCursor = 1,
    kResourceBitmap = 2,
    kResourceIcon = 3,
    kResourceString = 6,
    kResourceFont = 8,
    kResourceGroupCursor = 12,
    kResourceGroupIcon = 14,
};

/**
 * Reads an executable's headers, segments, entry points and resources; fails
 * if it isn't an NE file, or its tables run past its end. A resource whose
 * data does is left out, and so are entry points and names that do.
 */
Error parseNe(const std::vector<uint8_t> &file, NeImage &out);

/** Something in a segment for the loader to fill in with an address. */
struct NeRelocation {
    /** How much of the address goes there. */
    enum class Source : uint8_t { kLowByte = 0, kSegment = 2, kPointer = 3, kOffset = 5 };
    /** What it's the address of. */
    enum class Target : uint8_t { kInternal = 0, kOrdinal = 1, kName = 2, kFloatingPoint = 3 };
    Source source = Source::kOffset;
    Target target = Target::kInternal;
    // Added to what's there. If not, what's there is the offset of the next
    // place to get the same, up to 0xffff.
    bool additive = false;
    uint16_t offset = 0; // in the segment, of the first place

    uint16_t segment = 0; // kInternal: from 1, and the offset in it
    uint16_t segmentOffset = 0;
    std::string module;   // kOrdinal and kName: whose
    uint16_t ordinal = 0; // kOrdinal
    std::string name;     // kName
};

/**
 * A segment's bytes as they're loaded, iterated ones written out; no longer
 * than 64 KB, and without the zeros after them that its memory has.
 * @param number From 1.
 */
Error readNeSegment(const std::vector<uint8_t> &file, const NeImage &image, uint16_t number, std::vector<uint8_t> &out);

/**
 * A segment's relocations; none if it has none. Fails if they run past the
 * file's end, or one is of a kind not known or leads nowhere.
 * @param number From 1.
 */
Error readNeRelocations(const std::vector<uint8_t> &file, const NeImage &image, uint16_t number,
                        std::vector<NeRelocation> &out);

/** A resource's bytes, in `file`, which has to outlive them. */
/**
 * The file with `resource`'s data replaced by `data`: put at its end, on a
 * unit of the resource table's, and its entry pointed there; the old data
 * is left where it was, unused. Fails, leaving the file as it was, past
 * where the table's units reach.
 */
Error replaceNeResource(std::vector<uint8_t> &file, const NeImage &image, const NeImage::Resource &resource,
                        std::span<const uint8_t> data);

std::span<const uint8_t> neResourceData(const std::vector<uint8_t> &file, const NeImage::Resource &resource);

/** The string table resources, by string id, in UTF-8. Empty strings are left out. */
std::map<uint16_t, std::string> readNeStrings(const std::vector<uint8_t> &file, const NeImage &image);

} // namespace reluva
