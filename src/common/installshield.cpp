// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The layout here was worked out from And Then There Were None's two CDs
// (data1.hdr, three volumes): see docs/common/installshield.md.

#include "common/installshield.h"

#include "common/fs.h"
#include "common/md5.h"
#include "common/text.h"
#include "common/zip.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <system_error>

namespace reluva {

namespace {

constexpr uint32_t kSignature = 0x28635349; // "ISc("
constexpr size_t kCommonHeader = 0x14;      // a header's and every volume's
constexpr size_t kFileEntry = 0x57;
constexpr size_t kGroupSlots = 71; // the cab descriptor's table of group lists
constexpr uint64_t kChunk = 0x8000;
constexpr size_t kLargestHeader = size_t(64) << 20;
constexpr size_t kVolumeHeader = kCommonHeader + 0x40;
constexpr size_t kReadAhead = size_t(1) << 20;

struct Bytes {
    const std::vector<uint8_t> &d;
    bool bad = false;

    uint32_t u8(size_t at) {
        if (at >= d.size()) {
            bad = true;
            return 0;
        }
        return d[at];
    }
    uint32_t u16(size_t at) { return u8(at) | u8(at + 1) << 8; }
    uint32_t u32(size_t at) { return u16(at) | u16(at + 2) << 16; }
    uint64_t u64(size_t at) { return u32(at) | uint64_t(u32(at + 4)) << 32; }
    std::string text(size_t at) {
        std::string s;
        for (; at < d.size() && d[at]; ++at)
            s.push_back(char(d[at]));
        if (at >= d.size())
            bad = true;
        return text::windows1252ToUtf8(s);
    }
};

bool readFile(const std::filesystem::path &file, std::vector<uint8_t> &data, size_t limit) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return false;
    data.resize(limit);
    in.read(reinterpret_cast<char *>(data.data()), std::streamsize(limit));
    data.resize(size_t(in.gcount()));
    return true;
}

// Where a file's data is: a piece in each volume it's in.
struct Piece {
    size_t volume;
    uint64_t offset;
    uint64_t size;
};

// False if a volume it's in isn't found (`missing` says which).
bool pieces(const InstallShieldCabinet &cab, size_t index, std::vector<Piece> &out, size_t &missing) {
    out.clear();
    const uint32_t data = cab.files[index].data;
    const InstallShieldFile &f = cab.files[data];
    uint64_t left = f.packedSize;
    for (size_t v = f.volume;; ++v) {
        if (v >= cab.volumes.size() || cab.volumes[v].path.empty()) {
            missing = v;
            return false;
        }
        const InstallShieldVolume &vol = cab.volumes[v];
        Piece p{v, f.offset, left};
        if (v != f.volume) {
            p.offset = vol.firstOffset;
            p.size = std::min(left, vol.firstPackedSize);
        } else if (f.split && vol.last == data) {
            p.size = std::min(left, vol.lastPackedSize);
        }
        if (p.size == 0 && left > 0) {
            missing = v;
            return false;
        }
        out.push_back(p);
        left -= p.size;
        if (left == 0)
            return true;
    }
}

// A file's packed data, read in order across the volumes it's in.
class PackedReader {
public:
    PackedReader(const InstallShieldCabinet &cabinet, std::vector<Piece> parts)
        : _cabinet(cabinet), _parts(std::move(parts)) {
        for (const Piece &p : _parts)
            _left += p.size;
    }

    uint64_t left() const { return _left + (_buffer.size() - _at); }

    // The next `n` bytes, no more than kReadAhead; null if they can't be read.
    const uint8_t *next(size_t n) {
        if (_buffer.size() - _at < n && !fill(n))
            return nullptr;
        const uint8_t *data = _buffer.data() + _at;
        _at += n;
        return data;
    }

private:
    bool fill(size_t n) {
        _buffer.erase(_buffer.begin(), _buffer.begin() + std::ptrdiff_t(_at));
        _at = 0;
        while (_buffer.size() < n) {
            if (_part == _parts.size())
                return false;
            Piece &p = _parts[_part];
            const InstallShieldVolume &volume = _cabinet.volumes[p.volume];
            const size_t size = size_t(std::min<uint64_t>(p.size, kReadAhead));
            const size_t had = _buffer.size();
            _buffer.resize(had + size);
            if ((!_open && !openVolume(volume)) || !read(volume, p.offset, _buffer.data() + had, size))
                return false;
            _open = true;
            p.offset += size;
            p.size -= size;
            _left -= size;
            if (p.size == 0) {
                ++_part;
                _open = false;
            }
        }
        return true;
    }

    bool openVolume(const InstallShieldVolume &volume) {
        if (volume.disc)
            return !_disc.open(*volume.disc);
        _file.close();
        _file.clear();
        _file.open(volume.path, std::ios::binary);
        return bool(_file);
    }

    bool read(const InstallShieldVolume &volume, uint64_t at, uint8_t *out, size_t n) {
        if (volume.disc)
            return !_disc.read(volume.discSector, at, out, n);
        return _file.seekg(std::streamoff(at)) && _file.read(reinterpret_cast<char *>(out), std::streamsize(n));
    }

    const InstallShieldCabinet &_cabinet;
    std::vector<Piece> _parts;
    size_t _part = 0;
    bool _open = false;
    uint64_t _left = 0; // not read from the volumes yet
    std::ifstream _file;
    IsoTrackReader _disc;
    std::vector<uint8_t> _buffer;
    size_t _at = 0;
};

// Volume n from its first bytes, if it's one of this cabinet's.
bool readVolume(const InstallShieldCabinet &cabinet, size_t n, const std::vector<uint8_t> &d,
                InstallShieldVolume &out) {
    Bytes b{d};
    // After the common header: its data's offset, a word not known,
    // then the first and last files whose data it holds, the first's
    // offset and its sizes here, then the last's.
    const size_t v = kCommonHeader;
    out.first = b.u32(v + 8);
    out.last = b.u32(v + 12);
    out.firstOffset = b.u64(v + 16);
    out.firstPackedSize = b.u64(v + 32);
    out.lastPackedSize = b.u64(v + 56);
    // Another game's volume of the same name: its files aren't these.
    return !b.bad && b.u32(0) == kSignature && out.first <= out.last && out.last < cabinet.files.size() &&
           cabinet.files[cabinet.files[out.last].data].volume == n;
}

} // namespace

std::string InstallShieldCabinet::volumeName(int n) const {
    std::string stem = header.stem().string();
    if (!stem.empty() && stem.back() == '1')
        stem.pop_back();
    return stem + std::to_string(n) + ".cab";
}

bool InstallShieldCabinet::reachable(size_t index) const {
    std::vector<Piece> unused;
    size_t missing = 0;
    return index < files.size() && pieces(*this, index, unused, missing);
}

long InstallShieldCabinet::find(const InstallShieldGroup &group, std::string_view path) const {
    for (size_t i = group.first; i <= group.last && i < files.size(); ++i)
        if (!files[i].path.empty() && text::equalsIgnoreCase(files[i].path, path))
            return long(i);
    return -1;
}

namespace {

// The header's own data; the volumes are the caller's to find.
Error parseHeader(const std::filesystem::path &header, const std::vector<uint8_t> &d, InstallShieldCabinet &out) {
    out = {};
    out.header = header;
    Bytes b{d};
    const std::string name = header.filename().string();
    if (b.u32(0) != kSignature)
        return Error::fail(name + " isn't an InstallShield cabinet");
    // The version is 0x01007000 for InstallShield 7's, its 7 in bits 12-15.
    const uint32_t version = b.u32(4);
    if (version >> 24 != 1 || (version >> 12 & 0xf) != 7)
        return Error::fail(name + " is an InstallShield cabinet of a version Reluva doesn't read");
    const size_t cd = b.u32(12); // the cab descriptor
    const size_t table = cd + b.u32(cd + 0x0c);
    const uint32_t folders = b.u32(cd + 0x1c);
    const uint32_t count = b.u32(cd + 0x28);
    const size_t entries = table + b.u32(cd + 0x2c);
    if (b.bad || folders > d.size() / 4 || count > d.size() / kFileEntry || entries + count * kFileEntry > d.size())
        return Error::fail(name + " is damaged");
    std::vector<std::string> folderNames(folders);
    for (uint32_t i = 0; i < folders; ++i)
        folderNames[i] = b.text(table + b.u32(table + 4 * i));
    out.files.resize(count);
    uint16_t lastVolume = 0;
    for (uint32_t i = 0; i < count; ++i) {
        const size_t e = entries + i * kFileEntry;
        InstallShieldFile &f = out.files[i];
        const uint32_t flags = b.u16(e);
        f.split = flags & 1;
        f.compressed = flags & 4;
        f.size = b.u64(e + 2);
        f.packedSize = b.u64(e + 10);
        f.offset = b.u64(e + 18);
        for (size_t k = 0; k < 16; ++k)
            f.md5[k] = uint8_t(b.u8(e + 26 + k));
        f.volume = uint16_t(b.u16(e + 85));
        f.data = i;
        lastVolume = std::max(lastVolume, f.volume);
        // Flag 8: an entry for no file.
        const uint32_t nameAt = b.u32(e + 58);
        if (flags & 8 || nameAt == 0)
            continue;
        const uint32_t folder = b.u16(e + 62);
        f.path = b.text(table + nameAt);
        if (folder < folders && !folderNames[folder].empty()) {
            std::string dir = folderNames[folder];
            std::replace(dir.begin(), dir.end(), '\\', '/');
            f.path = dir + "/" + f.path;
        }
    }
    // A file with link flag 1 has the same data as an earlier one (its
    // volume number isn't then its data's), named at +76.
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t data = i;
        for (int hops = 0; hops < 64 && b.u8(entries + data * kFileEntry + 84) & 1; ++hops) {
            const uint32_t previous = b.u32(entries + data * kFileEntry + 76);
            if (previous >= count)
                break;
            data = previous;
        }
        out.files[i].data = data;
    }
    // Groups: lists, from a table of 71, each entry its name's offset,
    // its descriptor's and the next entry's, all from the cab descriptor.
    for (size_t slot = 0; slot < kGroupSlots; ++slot) {
        uint32_t at = b.u32(cd + 0x3e + 4 * slot);
        for (int n = 0; at && n < 1000 && !b.bad; ++n) {
            const size_t g = cd + b.u32(cd + at + 4);
            InstallShieldGroup group;
            group.name = b.text(cd + b.u32(g));
            group.first = b.u32(g + 0x16);
            group.last = b.u32(g + 0x1a);
            out.groups.push_back(group);
            at = b.u32(cd + at + 8);
        }
    }
    if (b.bad)
        return Error::fail(name + " is damaged");
    out.volumes.resize(size_t(lastVolume) + 1);
    return Error::success();
}

} // namespace

Error readInstallShieldCabinet(const std::filesystem::path &header, InstallShieldCabinet &out) {
    std::vector<uint8_t> data;
    if (!readFile(header, data, kLargestHeader))
        return Error::fail("Couldn't read " + header.string());
    if (Error err = parseHeader(header, data, out))
        return err;
    findInstallShieldVolumes(out, header.parent_path());
    return Error::success();
}

Error readInstallShieldCabinet(const IsoImage &disc, const IsoFile &header, InstallShieldCabinet &out) {
    std::vector<uint8_t> data;
    if (Error err = disc.readAll(header, data, kLargestHeader))
        return err;
    if (Error err = parseHeader(disc.track().file / header.path, data, out))
        return err;
    const size_t slash = header.path.rfind('/');
    findInstallShieldVolumes(out, disc, slash == std::string::npos ? "" : header.path.substr(0, slash));
    return Error::success();
}

int findInstallShieldVolumes(InstallShieldCabinet &cabinet, const std::filesystem::path &dir) {
    int added = 0;
    for (size_t n = 1; n < cabinet.volumes.size(); ++n) {
        if (!cabinet.volumes[n].path.empty())
            continue;
        const auto path = fs::findFile(dir, cabinet.volumeName(int(n)));
        std::vector<uint8_t> d;
        InstallShieldVolume volume;
        if (!path || !readFile(*path, d, kVolumeHeader) || !readVolume(cabinet, n, d, volume))
            continue;
        volume.path = *path;
        cabinet.volumes[n] = volume;
        ++added;
    }
    return added;
}

int findInstallShieldVolumes(InstallShieldCabinet &cabinet, const IsoImage &disc, std::string_view folder) {
    int added = 0;
    IsoTrackReader reader;
    if (reader.open(disc.track()))
        return 0;
    for (size_t n = 1; n < cabinet.volumes.size(); ++n) {
        if (!cabinet.volumes[n].path.empty())
            continue;
        const std::string name = cabinet.volumeName(int(n));
        const IsoFile *file = disc.find(folder.empty() ? name : std::string(folder) + "/" + name);
        std::vector<uint8_t> d(kVolumeHeader);
        InstallShieldVolume volume;
        if (!file || file->size < d.size() || reader.read(file->sector, 0, d.data(), d.size()) ||
            !readVolume(cabinet, n, d, volume))
            continue;
        volume.path = disc.track().file;
        volume.disc = disc.track();
        volume.discSector = file->sector;
        cabinet.volumes[n] = volume;
        ++added;
    }
    return added;
}

Error extractInstallShieldFile(const InstallShieldCabinet &cabinet, size_t index, std::vector<uint8_t> &out) {
    out.clear();
    return extractInstallShieldFile(cabinet, index, [&](const uint8_t *data, size_t size) {
        out.insert(out.end(), data, data + size);
        return true;
    });
}

Error extractInstallShieldFile(const InstallShieldCabinet &cabinet, size_t index,
                               const std::function<bool(const uint8_t *data, size_t size)> &write) {
    if (index >= cabinet.files.size() || cabinet.files[index].path.empty())
        return Error::fail("No such file in " + cabinet.header.filename().string());
    const InstallShieldFile &named = cabinet.files[index];
    const InstallShieldFile &f = cabinet.files[named.data];
    std::vector<Piece> parts;
    size_t missing = 0;
    if (!pieces(cabinet, index, parts, missing))
        return Error::fail(named.path + " needs " + cabinet.volumeName(int(missing)));
    const Error damaged = Error::fail(named.path + " is damaged in " + cabinet.header.filename().string());
    PackedReader in(cabinet, std::move(parts));
    Md5 md5;
    uint64_t done = 0;
    std::vector<uint8_t> chunk;
    while (in.left() > 0) {
        const uint8_t *data = nullptr;
        size_t size = 0;
        if (!f.compressed) {
            size = size_t(std::min<uint64_t>(in.left(), kReadAhead));
            data = in.next(size);
            if (!data)
                return Error::fail("Couldn't read " + named.path + " from its cabinet");
        } else {
            // Chunks of 32 KiB unpacked (the last the rest), each a 16-bit
            // length and a deflate stream of its own.
            const uint8_t *length = in.left() >= 2 ? in.next(2) : nullptr;
            const size_t packed = length ? length[0] | size_t(length[1]) << 8 : 0;
            size = size_t(std::min<uint64_t>(kChunk, f.size - done));
            const uint8_t *bytes = length && packed <= in.left() ? in.next(packed) : nullptr;
            if (!bytes || size == 0 || inflateRaw(bytes, packed, size, chunk))
                return damaged;
            data = chunk.data();
        }
        md5.update(data, size);
        done += size;
        if (!write(data, size))
            return Error::fail("Stopped unpacking " + named.path);
    }
    std::string expected;
    for (uint8_t byte : f.md5)
        expected += text::format("%02x", byte);
    if (done != f.size || md5.hexDigest() != expected)
        return Error::fail(named.path + " doesn't come out whole from " + cabinet.header.filename().string());
    return Error::success();
}

} // namespace reluva
