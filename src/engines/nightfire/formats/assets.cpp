// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/nightfire/formats/assets.h"

#include "common/md5.h"
#include "common/zip.h"

#include <algorithm>
#include <cstring>
#include <fstream>

namespace reluva::nightfire {

namespace {

// Two u32s, 1 and 3, which Streams.dll's reader requires (0x10006f10, 0x10006f1b).
constexpr uint64_t kHeaderSize = 8;
// The digest's length, 16, then the digest (0x10006ff7).
constexpr uint64_t kTrailerSize = 20;
// Streams.dll's limit on a name; the retail archive's longest is 42.
constexpr uint32_t kMaxName = 255;
// Deflate makes at most about 1032 bytes of each byte it's given, so an
// entry claiming more is damaged, and isn't given the memory it asks for.
constexpr uint64_t kMaxInflation = 1032;
constexpr uint64_t kChunk = 64 * 1024;

uint32_t le32(const uint8_t *p) {
    return p[0] | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
           static_cast<uint32_t>(p[3]) << 24;
}

/**
 * The directory, read from the file as it's parsed (nothing records how
 * long it is), and kept whole for its MD5. It may not reach the trailer.
 */
class DirectoryReader {
public:
    /** `in` is at byte 8; `end` is where the trailer starts. */
    DirectoryReader(std::ifstream &in, uint64_t end) : _in(in), _room(end - kHeaderSize) {}

    /** Where the next field is, in the file. */
    uint64_t offset() const { return kHeaderSize + _pos; }

    /** The next field; false if it would run into the trailer. */
    ///@{
    bool u32(uint32_t &value) {
        if (!need(4))
            return false;
        value = le32(&_bytes[_pos]);
        _pos += 4;
        return true;
    }
    bool u8(uint8_t &value) {
        if (!need(1))
            return false;
        value = _bytes[_pos++];
        return true;
    }
    bool text(uint32_t length, std::string &out) {
        if (!need(length))
            return false;
        out.assign(reinterpret_cast<const char *>(&_bytes[_pos]), length);
        _pos += length;
        return true;
    }
    ///@}

    /** The MD5 of the directory read so far. */
    std::array<uint8_t, 16> digest() const {
        Md5 md5;
        md5.update(_bytes.data(), _pos);
        return md5.digest();
    }

private:
    bool need(uint64_t count) {
        if (count > _room - _pos)
            return false;
        while (_bytes.size() < _pos + count) {
            const uint64_t had = _bytes.size();
            const uint64_t more = std::min(std::max(kChunk, _pos + count - had), _room - had);
            _bytes.resize(had + more);
            _in.read(reinterpret_cast<char *>(_bytes.data() + had), static_cast<std::streamsize>(more));
            if (static_cast<uint64_t>(_in.gcount()) != more) {
                _bytes.resize(had + static_cast<uint64_t>(std::max<std::streamsize>(_in.gcount(), 0)));
                return false;
            }
        }
        return true;
    }

    std::ifstream &_in;
    uint64_t _room; // bytes between the header and the trailer
    std::vector<uint8_t> _bytes;
    uint64_t _pos = 0; // in _bytes
};

/** The directory's folders, depth first, each its own files before its subfolders. */
struct DirectoryParser {
    DirectoryReader &dir;
    uint64_t dataEnd; // where the trailer starts
    std::vector<AssetsArchive::Entry> &entries;
    std::vector<std::string> &folders;
    int depth = 0;
    uint64_t stored = 0; // the stored sizes so far: the next file's data's offset from the directory's end
    std::string why;

    bool fail(std::string message) {
        why = std::move(message);
        return false;
    }

    bool cutShort() { return fail("its directory is cut short at byte " + std::to_string(dir.offset())); }

    // A folder's name or a file's; length 0 is a file list's end, and only
    // `endsList` allows it.
    bool name(std::string &out, bool endsList) {
        const uint64_t at = dir.offset();
        uint32_t length = 0;
        if (!dir.u32(length))
            return cutShort();
        if (length == 0) {
            out.clear();
            return endsList || fail("a folder at byte " + std::to_string(at) + " has no name");
        }
        if (length > kMaxName)
            return fail("the name at byte " + std::to_string(at) + " is " + std::to_string(length) +
                        " characters long, more than " + std::to_string(kMaxName));
        if (!dir.text(length, out))
            return fail("the name at byte " + std::to_string(at) + " runs past the end of the file");
        // A separator in a name would make a path of it, and "." or ".." one outside its folder.
        if (out == "." || out == ".." || out.find_first_of(std::string("/\\\0", 3)) != std::string::npos)
            return fail("the name at byte " + std::to_string(at) + " isn't one a file can have");
        return true;
    }

    bool folder(const std::string &parent, int level) {
        std::string own;
        if (!name(own, false))
            return false;
        // The root's own name (ROOT in the retail archive) isn't part of the paths.
        const std::string path = level == 0 ? std::string() : parent.empty() ? own : parent + "/" + own;
        const std::string called = level == 0 ? "the root folder" : "folder " + path;
        if (level > AssetsArchive::kMaxDepth)
            return fail(called + " is nested more than " + std::to_string(AssetsArchive::kMaxDepth) + " deep");
        folders.push_back(path);
        depth = std::max(depth, level);

        uint32_t children = 0;
        uint32_t pool = 0;
        if (!dir.u32(children) || !dir.u32(pool))
            return cutShort();
        uint64_t names = 0;
        for (;;) {
            AssetsArchive::Entry entry;
            if (!name(entry.name, true))
                return false;
            if (entry.name.empty())
                break;
            names += entry.name.size() + 1;
            if (!path.empty())
                entry.name = path + "/" + entry.name;
            uint8_t flag = 0;
            if (!dir.u8(flag) || !dir.u32(entry.size) || !dir.u32(entry.storedSize))
                return cutShort();
            if (flag > 1)
                return fail(entry.name + "'s compressed flag is " + std::to_string(flag) + ", not 0 or 1");
            entry.compressed = flag == 1;
            if (!entry.compressed && entry.size != entry.storedSize)
                return fail(entry.name + " is stored, but its sizes differ: " + std::to_string(entry.size) +
                            " unpacked, " + std::to_string(entry.storedSize) + " stored");
            if (entry.compressed && entry.size > uint64_t(entry.storedSize) * kMaxInflation)
                return fail(entry.name + " can't unpack to " + std::to_string(entry.size) + " bytes from " +
                            std::to_string(entry.storedSize));
            // The data starts after the directory, which goes on at least to here.
            if (dir.offset() + stored + entry.storedSize > dataEnd)
                return fail(entry.name + " runs past the end of the archive's data");
            entry.offset = stored;
            stored += entry.storedSize;
            entries.push_back(std::move(entry));
        }
        // The pool Streams.dll keeps its names in: one byte more than each name.
        if (names != pool)
            return fail(called + "'s name pool is " + std::to_string(pool) + " bytes, not the " +
                        std::to_string(names) + " its files' names need");
        for (uint32_t i = 0; i < children; ++i)
            if (!folder(path, level + 1))
                return false;
        return true;
    }
};

} // namespace

Error AssetsArchive::open(const std::filesystem::path &path) {
    _path = path;
    _entries.clear();
    _byName.clear();
    _folders.clear();
    _depth = 0;
    const auto bad = [&](const std::string &why) {
        _entries.clear();
        _folders.clear();
        return Error::fail(path.string() + " isn't a whole assets.007 archive: " + why);
    };

    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        return Error::fail("Can't open " + path.string());
    const uint64_t fileSize = static_cast<uint64_t>(in.tellg());
    if (fileSize < kHeaderSize + kTrailerSize)
        return bad("it's " + std::to_string(fileSize) + " bytes, too short for a header and a trailer");
    uint8_t header[kHeaderSize];
    in.seekg(0);
    if (!in.read(reinterpret_cast<char *>(header), kHeaderSize))
        return Error::fail("Can't read " + path.string());
    if (le32(header) != 1 || le32(header + 4) != 3)
        return bad("its header is " + std::to_string(le32(header)) + ", " + std::to_string(le32(header + 4)) +
                   ", not 1, 3");

    const uint64_t dataEnd = fileSize - kTrailerSize;
    DirectoryReader dir(in, dataEnd);
    DirectoryParser parser{dir, dataEnd, _entries, _folders, 0, 0, {}};
    if (!parser.folder({}, 0))
        return bad(parser.why);
    const uint64_t dataStart = dir.offset();
    if (parser.stored != dataEnd - dataStart)
        return bad("its files' stored sizes come to " + std::to_string(parser.stored) + " bytes, but " +
                   std::to_string(dataEnd - dataStart) + " lie between its directory and its trailer");

    uint8_t trailer[kTrailerSize];
    in.clear();
    in.seekg(static_cast<std::streamoff>(dataEnd));
    if (!in.read(reinterpret_cast<char *>(trailer), kTrailerSize))
        return Error::fail("Can't read " + path.string());
    if (le32(trailer) != 16)
        return bad("its trailer gives a digest of " + std::to_string(le32(trailer)) + " bytes, not 16");
    _digest = dir.digest();
    if (std::memcmp(_digest.data(), trailer + 4, 16) != 0)
        return bad("its directory's MD5 isn't the one in its trailer");

    _depth = parser.depth;
    for (size_t i = 0; i < _entries.size(); ++i) {
        _entries[i].offset += dataStart;
        _byName.emplace(normalizeArchiveName(_entries[i].name), i);
    }
    return Error::success();
}

std::vector<std::string> AssetsArchive::list() const {
    std::vector<std::string> names;
    names.reserve(_entries.size());
    for (const Entry &e : _entries)
        names.push_back(e.name);
    return names;
}

bool AssetsArchive::has(std::string_view name) const {
    return entry(name) != nullptr;
}

const AssetsArchive::Entry *AssetsArchive::entry(std::string_view name) const {
    auto it = _byName.find(normalizeArchiveName(name));
    return it == _byName.end() ? nullptr : &_entries[it->second];
}

Error AssetsArchive::read(std::string_view name, std::vector<uint8_t> &out) const {
    const Entry *e = entry(name);
    if (!e)
        return Error::fail(std::string(name) + " isn't in " + _path.string());
    return read(*e, out);
}

Error AssetsArchive::read(const Entry &e, std::vector<uint8_t> &out) const {
    const std::string where = _path.string() + ": " + e.name;
    // Opened per read, so a const archive can be read from several threads.
    std::ifstream in(_path, std::ios::binary);
    std::vector<uint8_t> raw(e.storedSize);
    in.seekg(static_cast<std::streamoff>(e.offset));
    if (!in || !in.read(reinterpret_cast<char *>(raw.data()), static_cast<std::streamsize>(raw.size())))
        return Error::fail(where + ": can't be read");
    if (!e.compressed) {
        out = std::move(raw);
        return Error::success();
    }
    if (Error err = inflateZlib(raw.data(), raw.size(), e.size, out))
        return Error::fail(where + ": " + err.message);
    return Error::success();
}

} // namespace reluva::nightfire
