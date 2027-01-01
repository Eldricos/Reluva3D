// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace reluva::newworlds {

// The game's executable (STNW.exe, a 32-bit Windows PE) mapped as it is
// in memory, so its tables can be read at the addresses its code uses.
// See docs/engines/newworlds/formats/exe-tables.md.
class ExeImage {
public:
    struct Section {
        std::string name;      // ".text", ".data", ...
        uint32_t va = 0;       // first address
        uint32_t size = 0;     // in memory
        uint32_t fileSize = 0; // initialized bytes; the rest reads as 0
        bool code = false;
    };

    Error load(const std::filesystem::path &path);
    /** As load, from the file's bytes; `name` for its errors. */
    Error load(const std::vector<uint8_t> &file, const std::string &name);

    uint32_t imageBase() const { return _base; }
    const std::vector<Section> &sections() const { return _sections; }
    const Section *section(const std::string &name) const;
    // Whether va is inside a section (initialized or not).
    bool mapped(uint32_t va) const { return va >= _base && va - _base < _image.size(); }
    bool inCode(uint32_t va) const;

    // Bytes at va; reading past the image gives 0.
    uint8_t u8(uint32_t va) const { return mapped(va) ? _image[va - _base] : 0; }
    uint16_t u16(uint32_t va) const { return uint16_t(u8(va) | u8(va + 1) << 8); }
    uint32_t u32(uint32_t va) const { return uint32_t(u16(va)) | uint32_t(u16(va + 2)) << 16; }
    int32_t i32(uint32_t va) const { return int32_t(u32(va)); }
    float f32(uint32_t va) const;
    const uint8_t *data(uint32_t va) const { return mapped(va) ? _image.data() + (va - _base) : nullptr; }
    // Bytes from va to the end of the image.
    size_t available(uint32_t va) const { return mapped(va) ? _image.size() - (va - _base) : 0; }

    // A NUL-terminated string at va (Latin-1 or UTF-16LE), at most max
    // characters; empty if va isn't mapped.
    std::string cstr(uint32_t va, size_t max = 512) const;
    std::string wstr(uint32_t va, size_t max = 512) const; // as UTF-8
    // Whether va starts a printable string of at least minLen characters.
    bool looksLikeCstr(uint32_t va, size_t minLen = 2) const;
    bool looksLikeWstr(uint32_t va, size_t minLen = 2) const;

    // A resource's bytes (its first language's), by numeric type and id:
    // type 2 a bitmap (a DIB without its file header), 5 a dialog; empty if
    // the image has none.
    std::vector<uint8_t> resource(uint32_t type, uint32_t id) const;

private:
    uint32_t _base = 0;
    std::vector<uint8_t> _image; // from imageBase, every section at its address
    std::vector<Section> _sections;
    uint32_t _resources = 0; // the resource directory's address; 0 if none
};

} // namespace reluva::newworlds
