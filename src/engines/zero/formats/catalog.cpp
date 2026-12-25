// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/catalog.h"

#include "common/fs.h"

#include <algorithm>
#include <fstream>
#include <system_error>

namespace reluva::zero {

namespace {

namespace stdfs = std::filesystem;

// Enough of a chunk for its name, which comes first or, in a class, second.
constexpr size_t kPeek = 256;

// Sets an entry's name from the start of its chunk, and its hash, which is all some kinds keep.
void takeName(const UcfbChunk &chunk, CatalogEntry &out) {
    bool hashed = false;
    switch (chunk.tag) {
    case tag("sky_"):
    case tag("bnd_"):
    case tag("prp_"):
    case tag("fx__"):
        hashed = true;
        break;
    default:
        break;
    }
    UcfbReader reader(chunk);
    UcfbChunk c;
    while (reader.next(c)) {
        if (hashed && c.tag == tag("NAME")) {
            out.hash = c.u32(0);
            return;
        }
        const bool inInfo = chunk.tag == tag("skel") || chunk.tag == tag("prim");
        if (inInfo ? c.tag == tag("INFO") : c.tag == tag("NAME") || c.tag == tag("TYPE")) {
            out.name = c.text();
            out.hash = out.name.empty() ? 0 : hashName(out.name);
            return;
        }
    }
}

std::string folderOf(const std::string &file) {
    const size_t slash = file.rfind('/');
    return slash == std::string::npos ? std::string() : file.substr(0, slash);
}

} // namespace

Error Catalog::open(const stdfs::path &dir) {
    *this = {};
    _dir = dir;
    std::error_code ec;
    for (stdfs::recursive_directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec))
        if (std::error_code unreadable;
            it->is_regular_file(unreadable) && fs::toLower(it->path().extension().string()) == ".lvl")
            _files.push_back(it->path().lexically_relative(dir).generic_string());
    if (ec || _files.empty())
        return Error::fail("No .lvl files could be read in " + dir.string());
    std::stable_sort(_files.begin(), _files.end());
    for (size_t i = 0; i < _files.size(); ++i)
        scan(i);
    for (size_t i = 0; i < _entries.size(); ++i) {
        _byName.emplace(std::pair(_entries[i].tag, fs::toLower(_entries[i].name)), i);
        if (_entries[i].hash)
            _byHash.emplace(std::pair(_entries[i].tag, _entries[i].hash), i);
    }
    return Error::success();
}

void Catalog::scan(size_t file) {
    const stdfs::path path = _dir / _files[file];
    std::ifstream in(path, std::ios::binary);
    std::error_code ec;
    const uint64_t size = stdfs::file_size(path, ec);
    uint8_t header[8] = {};
    if (ec || !in.read(reinterpret_cast<char *>(header), sizeof header) || readLE32(header) != tag("ucfb")) {
        _problems.push_back(_files[file] + ": not a ucfb file");
        return;
    }
    uint32_t level = 0;
    uint64_t levelEnd = 0;
    for (uint64_t at = 8; at + 8 <= size;) {
        in.seekg(std::streamoff(at));
        if (!in.read(reinterpret_cast<char *>(header), sizeof header))
            break;
        CatalogEntry entry{readLE32(header), {}, file, at + 8, readLE32(header + 4)};
        if (entry.size > size - entry.offset) {
            _problems.push_back(_files[file] + ": it's cut short");
            return;
        }
        if (entry.tag == tag("lvl_")) {
            at = entry.offset + 8; // what's in it is listed with the file's own
            uint8_t name[4] = {};
            in.read(reinterpret_cast<char *>(name), sizeof name);
            level = readLE32(name);
            levelEnd = entry.offset + entry.size;
            continue;
        }
        if (entry.offset < levelEnd)
            entry.level = level;
        std::vector<uint8_t> start(std::min<size_t>(entry.size, kPeek));
        in.read(reinterpret_cast<char *>(start.data()), std::streamsize(start.size()));
        takeName({entry.tag, start.data(), start.size()}, entry);
        at = (entry.offset + entry.size + 3) & ~uint64_t(3);
        _entries.push_back(std::move(entry));
    }
}

template<typename Range>
const CatalogEntry *Catalog::nearest(const Range &range, size_t file) const {
    const CatalogEntry *best = nullptr;
    int nearest = -1;
    for (auto it = range.first; it != range.second; ++it) {
        const CatalogEntry &e = _entries[it->second];
        const int near = e.file == file ? 2 : folderOf(_files[e.file]) == folderOf(_files[file]) ? 1 : 0;
        if (near > nearest) {
            best = &e;
            nearest = near;
        }
    }
    return best;
}

const CatalogEntry *Catalog::find(uint32_t wanted, const std::string &name, size_t file) const {
    return nearest(_byName.equal_range(std::pair(wanted, fs::toLower(name))), file);
}

const CatalogEntry *Catalog::findHashed(uint32_t wanted, uint32_t name, size_t file) const {
    return nearest(_byHash.equal_range(std::pair(wanted, name)), file);
}

Error Catalog::load(const CatalogEntry &entry, LoadedChunk &out) const {
    std::ifstream in(_dir / _files[entry.file], std::ios::binary);
    out.tag = entry.tag;
    out.bytes.resize(entry.size);
    if (!in.seekg(std::streamoff(entry.offset)) ||
        !in.read(reinterpret_cast<char *>(out.bytes.data()), std::streamsize(out.bytes.size())))
        return Error::fail("Couldn't read " + _files[entry.file]);
    return Error::success();
}

} // namespace reluva::zero
