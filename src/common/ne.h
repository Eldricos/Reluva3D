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
    uint16_t flags = 0;      // 0x8000: a library
    uint16_t windowsVersion = 0;
    uint8_t targetSystem = 0; // 2: Windows
    /** Whether it's a library rather than a program. */
    bool isLibrary() const { return flags & 0x8000; }

    /** A code or data segment. */
    struct Segment {
        uint32_t offset = 0; // 0: nothing in the file, all zeros
        uint32_t size = 0;   // in the file
        uint32_t memorySize = 0;
        uint16_t flags = 0; // 1: data, 0x100: has relocations
    };
    std::vector<Segment> segments;
    std::vector<std::string> modules; // the modules it imports from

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
    };
    std::vector<Resource> resources;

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
 * Reads an executable's headers, segments and resources; fails if it isn't
 * an NE file, or its tables run past its end. A resource whose data does is
 * left out.
 */
Error parseNe(const std::vector<uint8_t> &file, NeImage &out);

/** A resource's bytes, in `file`, which has to outlive them. */
std::span<const uint8_t> neResourceData(const std::vector<uint8_t> &file, const NeImage::Resource &resource);

/** The string table resources, by string id, in UTF-8. Empty strings are left out. */
std::map<uint16_t, std::string> readNeStrings(const std::vector<uint8_t> &file, const NeImage &image);

} // namespace reluva
