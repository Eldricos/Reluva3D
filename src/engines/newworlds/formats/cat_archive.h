// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

#include "common/types.h"

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace reluva::newworlds {

class GameFiles;

// Chunk tags in .cat archives. See docs/engines/newworlds/formats/cat.md.
namespace cattag {
constexpr uint16_t kGroup = 0x00; // container, purpose unknown
constexpr uint16_t kRoot = 0x01;
constexpr uint16_t kTable = 0x05;
constexpr uint16_t kGmf = 0x11;        // .gmf
constexpr uint16_t kTexture = 0x16;    // .lbp .mp0-.mp4 .eb0 .eb1 .fbp
constexpr uint16_t kGeometry = 0x17;   // .geo
constexpr uint16_t kArf = 0x25;        // .arf
constexpr uint16_t kFif = 0x26;        // .fif glyph table
constexpr uint16_t kFontPart = 0x27;   // container inside FontSet: a .fif and its .fbp image
constexpr uint16_t kFontSet = 0x28;    // container: one font
constexpr uint16_t kTextureSet = 0x29; // container: .mmb + texture levels
constexpr uint16_t kMmb = 0x2a;        // .mmb
constexpr uint16_t kMdl = 0x2c;        // .mdl
constexpr uint16_t kStrings = 0x32;    // .stb
constexpr uint16_t kWave = 0x33;       // .wav
} // namespace cattag

bool isContainerTag(uint16_t tag);

struct CatEntry {
    std::string name;         // normalized: lower case, '/' separators, build prefix removed
    std::string originalPath; // as stored, e.g. c:\prjs\game\stc\bin\rsc\dat\pc_win32\str\eng\miss\rom01.stb
    uint32_t id = 0;          // resource id the executable refers to it by: archive number << 24 | sequence
    uint16_t tag = 0;
    uint32_t size = 0;   // payload size
    uint64_t offset = 0; // absolute file position of the payload
    int parent = -1;     // index of the containing container entry, or -1
    bool container = false;
    uint32_t modified = 0; // Unix time from the stored metadata
};

class CatArchive {
public:
    Error open(const std::filesystem::path &path);

    const std::vector<CatEntry> &entries() const { return _entries; }
    const std::filesystem::path &path() const { return _path; }
    // Look up a file by normalized name, ignoring case and slash direction.
    const CatEntry *find(std::string_view name) const;
    // Look up an entry, containers included, by the resource id the executable uses.
    const CatEntry *findById(uint32_t id) const;
    // The archive's number in resource ids (their top byte; misc.cat is 0, glblgame.cat 23); -1 if empty.
    int number() const { return _entries.empty() ? -1 : int(_entries.front().id >> 24); }
    Error read(const CatEntry &entry, std::vector<uint8_t> &out);
    // A mod's files over the members (GameFiles::findMember): read reads
    // a member's file of its name in their place, its number kept. Kept
    // by pointer: `files` outlives the archive's reads.
    void setFiles(const GameFiles *files) { _files = files; }

    // "c:\prjs\game\stc\bin\rsc\dat\pc_win32\str\eng\miss\rom01.stb" -> "str/eng/miss/rom01.stb"
    static std::string normalizeName(std::string_view originalPath);

private:
    std::filesystem::path _path;
    std::ifstream _file;
    std::vector<CatEntry> _entries;
    std::unordered_map<std::string, size_t> _byName;
    std::unordered_map<uint32_t, size_t> _byId;
    const GameFiles *_files = nullptr;
};

} // namespace reluva::newworlds
