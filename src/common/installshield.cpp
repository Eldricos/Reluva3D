// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The layouts here were worked out from And Then There Were None's two CDs
// (version 7) and Parker Brothers Classic Card Games' CD (version 5): see
// docs/common/installshield.md.

#include "common/installshield.h"

#include "common/fs.h"
#include "common/inflate.h"
#include "common/md5.h"
#include "common/text.h"
#include "common/zip.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <system_error>

namespace reluva {

namespace {

constexpr uint32_t kSignature = 0x28635349; // "ISc("
constexpr size_t kCommonHeader = 0x14;      // a header's and every volume's
constexpr size_t kVolumeHeader = kCommonHeader + 0x40;
constexpr size_t kFileEntry = 0x57;
constexpr size_t kFileEntry5 = 0x2a; // InstallShield 5's
constexpr size_t kGroupSlots = 71;   // the cab descriptor's table of group lists
constexpr uint64_t kMostHeader = uint64_t(64) << 20;
constexpr uint64_t kChunk = 0x8000;
constexpr uint64_t kMostDeflated = 1032; // times smaller deflate can make anything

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

// A header's or a volume's bytes, wherever it is.
class Reader {
public:
    bool open(const InstallShieldVolume &place) {
        _place = &place;
        if (place.disc) {
            _size = place.size;
            return !_track.open(*place.disc);
        }
        std::error_code ec;
        _size = std::filesystem::file_size(place.path, ec);
        _file.open(place.path, std::ios::binary);
        return !ec && _file.is_open();
    }
    uint64_t size() const { return _size; }

    // `n` bytes from `at`, after what `out` holds; false if they aren't all there.
    bool read(uint64_t at, uint64_t n, std::vector<uint8_t> &out) {
        if (n > _size || at > _size - n)
            return false;
        const size_t had = out.size();
        out.resize(had + size_t(n));
        if (_place->disc)
            return !_track.read(_place->discSector, at, out.data() + had, size_t(n));
        _file.seekg(std::streamoff(at));
        return bool(_file.read(reinterpret_cast<char *>(out.data() + had), std::streamsize(n)));
    }

private:
    const InstallShieldVolume *_place = nullptr;
    std::ifstream _file;
    IsoTrackReader _track;
    uint64_t _size = 0;
};

// Finds a file beside the header by its name.
using FindBeside = std::function<std::optional<InstallShieldVolume>(const std::string &name)>;

FindBeside inFolder(const std::filesystem::path &dir) {
    return [dir](const std::string &name) -> std::optional<InstallShieldVolume> {
        const auto path = fs::findFile(dir, name);
        if (!path)
            return std::nullopt;
        InstallShieldVolume v;
        v.path = *path;
        return v;
    };
}

FindBeside onDisc(const IsoImage &disc, const std::filesystem::path &folder) {
    return [&disc, folder](const std::string &name) -> std::optional<InstallShieldVolume> {
        const IsoFile *file = disc.find((folder / name).generic_string());
        if (!file)
            return std::nullopt;
        InstallShieldVolume v;
        v.path = disc.track().file;
        v.disc = disc.track();
        v.discSector = file->sector;
        v.size = file->size;
        return v;
    };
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

std::string folderAndName(std::string folder, const std::string &name) {
    std::replace(folder.begin(), folder.end(), '\\', '/');
    return folder.empty() ? name : folder + "/" + name;
}

std::vector<std::string> readFolders(Bytes &b, size_t table, uint32_t count) {
    std::vector<std::string> folders(count);
    for (uint32_t i = 0; i < count; ++i)
        folders[i] = b.text(table + b.u32(table + 4 * i));
    return folders;
}

// The files of InstallShield 7's header, and how many volumes they're in; false if they don't fit in it.
bool readFiles7(Bytes &b, size_t cd, InstallShieldCabinet &out, uint16_t &lastVolume) {
    const size_t table = cd + b.u32(cd + 0x0c);
    const uint32_t folders = b.u32(cd + 0x1c);
    const uint32_t count = b.u32(cd + 0x28);
    const size_t entries = table + b.u32(cd + 0x2c);
    if (b.bad || folders > b.d.size() / 4 || count > b.d.size() / kFileEntry ||
        entries + count * kFileEntry > b.d.size())
        return false;
    const std::vector<std::string> folderNames = readFolders(b, table, folders);
    out.files.resize(count);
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
        f.path = folderAndName(folder < folders ? folderNames[folder] : "", b.text(table + nameAt));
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
    return true;
}

// The same of InstallShield 5's, whose file table has an offset for each
// file after its folders'.
bool readFiles5(Bytes &b, size_t cd, InstallShieldCabinet &out) {
    const size_t table = cd + b.u32(cd + 0x0c);
    const uint32_t folders = b.u32(cd + 0x1c);
    const uint32_t count = b.u32(cd + 0x28);
    if (b.bad || folders > b.d.size() / 4 || count > b.d.size() / kFileEntry5)
        return false;
    const std::vector<std::string> folderNames = readFolders(b, table, folders);
    out.files.resize(count);
    for (uint32_t i = 0; i < count; ++i) {
        const size_t e = table + b.u32(table + 4 * (size_t(folders) + i));
        InstallShieldFile &f = out.files[i];
        const uint32_t nameAt = b.u32(e);
        const uint32_t folder = b.u32(e + 4);
        const uint32_t flags = b.u16(e + 8);
        f.split = flags & 1;
        f.compressed = flags & 4;
        f.size = b.u32(e + 10);
        f.packedSize = b.u32(e + 14);
        f.offset = b.u32(e + 38);
        f.volume = 1;
        f.data = i;
        if (!(flags & 8) && nameAt != 0)
            f.path = folderAndName(folder < folders ? folderNames[folder] : "", b.text(table + nameAt));
        if (b.bad)
            return false;
    }
    return true;
}

// The groups: lists, from a table of 71, each entry its name's offset, its
// descriptor's and the next entry's, all from the cab descriptor. `range`:
// where a group's descriptor has its first and last files.
void readGroups(Bytes &b, size_t cd, size_t range, InstallShieldCabinet &out) {
    for (size_t slot = 0; slot < kGroupSlots; ++slot) {
        uint32_t at = b.u32(cd + 0x3e + 4 * slot);
        for (int n = 0; at && n < 1000 && !b.bad; ++n) {
            const size_t g = cd + b.u32(cd + at + 4);
            InstallShieldGroup group;
            group.name = b.text(cd + b.u32(g));
            group.first = b.u32(g + range);
            group.last = b.u32(g + range + 4);
            out.groups.push_back(group);
            at = b.u32(cd + at + 8);
        }
    }
}

int findVolumes(InstallShieldCabinet &cabinet, const FindBeside &find) {
    int added = 0;
    for (size_t n = 1; n < cabinet.volumes.size(); ++n) {
        if (!cabinet.volumes[n].path.empty())
            continue;
        auto vol = find(cabinet.volumeName(int(n)));
        Reader in;
        std::vector<uint8_t> d;
        if (!vol || !in.open(*vol) || !in.read(0, kVolumeHeader, d))
            continue;
        Bytes b{d};
        // After the common header: its data's offset, a word not known,
        // then the first and last files whose data it holds, the first's
        // offset and its sizes here, then the last's.
        const size_t v = kCommonHeader;
        vol->size = in.size();
        vol->first = b.u32(v + 8);
        vol->last = b.u32(v + 12);
        vol->firstOffset = b.u64(v + 16);
        vol->firstPackedSize = b.u64(v + 32);
        vol->lastPackedSize = b.u64(v + 56);
        // Another game's volume of the same name: its files aren't these.
        if (b.u32(0) != kSignature || vol->first > vol->last || vol->last >= cabinet.files.size() ||
            cabinet.files[cabinet.files[vol->last].data].volume != n)
            continue;
        cabinet.volumes[n] = std::move(*vol);
        ++added;
    }
    return added;
}

// `place`: where the header itself is, none if it isn't there.
Error readCabinet(const std::filesystem::path &header, const std::optional<InstallShieldVolume> &place,
                  const FindBeside &find, InstallShieldCabinet &out) {
    out = {};
    out.header = header;
    const std::string name = header.filename().string();
    Reader in;
    std::vector<uint8_t> d;
    if (!place || !in.open(*place))
        return Error::fail("Couldn't read " + header.string());
    if (!in.read(0, kVolumeHeader, d))
        return Error::fail(name + " isn't an InstallShield cabinet");
    Bytes b{d};
    if (b.u32(0) != kSignature)
        return Error::fail(name + " isn't an InstallShield cabinet");
    // The version is 0x01007000 for InstallShield 7's, its 7 in bits
    // 12-15, and 0x01000004 for InstallShield 5's.
    const uint32_t version = b.u32(4);
    out.version = version == 0x01000004 ? 5 : version >> 24 == 1 && (version >> 12 & 0xf) == 7 ? 7 : 0;
    if (!out.version)
        return Error::fail(name + " is an InstallShield cabinet of a version Reluva doesn't read");
    const size_t cd = b.u32(12); // the cab descriptor
    // InstallShield 5's volume header follows the common one here too: its
    // files' data starts where the header ends.
    const uint64_t length = out.version == 5 ? std::min<uint64_t>(b.u32(kCommonHeader), in.size()) : in.size();
    const uint32_t last = b.u32(kCommonHeader + 12);
    d.clear();
    if (!in.read(0, std::min(length, kMostHeader), d))
        return Error::fail("Couldn't read " + header.string());
    uint16_t lastVolume = 1;
    if (!(out.version == 5 ? readFiles5(b, cd, out) : readFiles7(b, cd, out, lastVolume)))
        return Error::fail(name + " is damaged");
    readGroups(b, cd, out.version == 5 ? 0x4c : 0x16, out);
    if (b.bad)
        return Error::fail(name + " is damaged");
    if (out.version == 5)
        for (size_t i = 0; i < out.files.size(); ++i)
            if (!out.files[i].path.empty() && (i > last || out.files[i].split))
                return Error::fail(name +
                                   " is an InstallShield 5 cabinet in several volumes, which Reluva doesn't read");
    out.volumes.resize(size_t(lastVolume) + 1);
    findVolumes(out, find);
    return Error::success();
}

} // namespace

Error readInstallShieldCabinet(const std::filesystem::path &header, InstallShieldCabinet &out) {
    InstallShieldVolume place;
    place.path = header;
    return readCabinet(header, place, inFolder(header.parent_path()), out);
}

Error readInstallShieldCabinet(const IsoImage &disc, const std::string &path, InstallShieldCabinet &out) {
    const std::filesystem::path header(path);
    const FindBeside find = onDisc(disc, header.parent_path());
    return readCabinet(header, find(header.filename().string()), find, out);
}

int findInstallShieldVolumes(InstallShieldCabinet &cabinet, const std::filesystem::path &dir) {
    return findVolumes(cabinet, inFolder(dir));
}

Error extractInstallShieldFile(const InstallShieldCabinet &cabinet, size_t index, std::vector<uint8_t> &out) {
    out.clear();
    if (index >= cabinet.files.size() || cabinet.files[index].path.empty())
        return Error::fail("No such file in " + cabinet.header.filename().string());
    const InstallShieldFile &named = cabinet.files[index];
    const InstallShieldFile &f = cabinet.files[named.data];
    std::vector<Piece> parts;
    size_t missing = 0;
    if (!pieces(cabinet, index, parts, missing))
        return Error::fail(named.path + " needs " + cabinet.volumeName(int(missing)));
    std::vector<uint8_t> packed;
    for (const Piece &p : parts) {
        const InstallShieldVolume &volume = cabinet.volumes[p.volume];
        Reader in;
        if (!in.open(volume) || !in.read(p.offset, p.size, packed))
            return Error::fail("Couldn't read " + named.path + " from " + volume.path.string());
    }
    if (!f.compressed) {
        out = std::move(packed);
    } else {
        // Chunks, each a 16-bit length and a deflate stream of its own: of
        // 32 KiB unpacked (the last the rest) in InstallShield 7's. In
        // InstallShield 5's the size isn't relied on, as only one game's
        // was seen (10 KiB).
        out.reserve(size_t(std::min<uint64_t>(f.size, uint64_t(packed.size()) * kMostDeflated)));
        std::vector<uint8_t> chunk;
        for (size_t at = 0; at < packed.size();) {
            const size_t length = at + 2 <= packed.size() ? packed[at] | size_t(packed[at + 1]) << 8 : 0;
            at += 2;
            const uint64_t left = f.size - out.size();
            const uint64_t want = std::min(kChunk, left);
            size_t consumed = 0;
            if (at + length > packed.size() || left == 0 ||
                (cabinet.version == 5 ? inflateStream(packed.data() + at, length, chunk, consumed, size_t(left))
                                      : inflateRaw(packed.data() + at, length, size_t(want), chunk)))
                return Error::fail(named.path + " is damaged in " + cabinet.header.filename().string());
            out.insert(out.end(), chunk.begin(), chunk.end());
            at += length;
        }
    }
    bool whole = out.size() == f.size;
    if (cabinet.version != 5) {
        Md5 md5;
        md5.update(out.data(), out.size());
        whole &= md5.digest() == f.md5;
    }
    if (!whole)
        return Error::fail(named.path + " doesn't come out whole from " + cabinet.header.filename().string());
    return Error::success();
}

} // namespace reluva
