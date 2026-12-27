// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Laid out as Microsoft's published cabinet format has it, MSZIP's blocks
// inflated by RFC 1951, LZX's unpacked by common/lzx.h: see
// docs/common/cabinet.md.

#include "common/cabinet.h"

#include "common/bytes.h"
#include "common/fs.h"
#include "common/inflate.h"
#include "common/text.h"

#include <algorithm>
#include <utility>

namespace reluva {

namespace {

constexpr uint32_t kSignature = 0x4643534d; // "MSCF"
constexpr size_t kHeaderSize = 36;
constexpr size_t kFileEntrySize = 16;
constexpr size_t kLongestName = 256; // a name's bytes, its NUL not counted
constexpr uint16_t kFlagPrevious = 1;
constexpr uint16_t kFlagNext = 2;
constexpr uint16_t kFlagReserve = 4;
// A file entry's folder when the file isn't wholly in this cabinet.
constexpr uint16_t kFromPrevious = 0xfffd;
constexpr uint16_t kToNext = 0xfffe;
constexpr uint16_t kPreviousAndNext = 0xffff;
constexpr uint16_t kNameIsUtf8 = 0x80;
constexpr size_t kMsZipHistory = 32768;
// A folder's method, in its type's low 4 bits.
constexpr uint16_t kStored = 0;
constexpr uint16_t kMsZip = 1;
constexpr uint16_t kQuantum = 2;
constexpr uint16_t kLzx = 3;
constexpr size_t kLargestBlock = 32768; // unpacked, by MSZIP's rule

// The cabinet format's checksum: the 32-bit words XORed, a last part of
// one to three bytes taken first byte highest.
uint32_t checksum(const uint8_t *p, size_t n, uint32_t seed) {
    uint32_t sum = seed;
    size_t i = 0;
    for (; i + 4 <= n; i += 4)
        sum ^= readLE32(p + i);
    uint32_t rest = 0;
    for (; i < n; ++i)
        rest = rest << 8 | p[i];
    return sum ^ rest;
}

// A part of a file read whole.
Error readPart(const CabinetVolume &v, uint64_t at, size_t n, std::vector<uint8_t> &out) {
    out.assign(n, 0);
    if (v.bytes) {
        if (at > v.bytes->size() || v.bytes->size() - at < n)
            return Error::fail("The cabinet " + v.name + " is cut short");
        std::copy_n(v.bytes->begin() + std::ptrdiff_t(at), n, out.begin());
        return Error::success();
    }
    if (v.disc) {
        IsoTrackReader reader;
        if (Error e = reader.open(*v.disc))
            return e;
        return reader.read(v.discSector, at, out.data(), n);
    }
    std::ifstream in(v.file, std::ios::binary);
    in.seekg(std::streamoff(at));
    if (!in.read(reinterpret_cast<char *>(out.data()), std::streamsize(n)))
        return Error::fail("Couldn't read " + v.file.string());
    return Error::success();
}

// One cabinet's header, folders and files as stored.
struct Cabinet {
    uint16_t flags = 0;
    uint16_t set = 0;
    uint16_t index = 0;
    uint8_t blockReserve = 0;
    std::string next;
    struct Folder {
        uint32_t offset;
        uint16_t blocks;
        uint16_t compression;
    };
    std::vector<Folder> folders;
    struct Entry {
        CabinetFile file;
        uint16_t folder;
    };
    std::vector<Entry> entries;
};

Error readCabinet(const CabinetVolume &v, Cabinet &out) {
    const std::string what = "The cabinet " + v.name;
    std::vector<uint8_t> h;
    if (v.size < kHeaderSize)
        return Error::fail(what + " is too small to be one");
    if (Error e = readPart(v, 0, kHeaderSize, h))
        return e;
    const uint32_t size = readLE32(h.data() + 8);
    const uint32_t filesAt = readLE32(h.data() + 16);
    const uint16_t folders = readLE16(h.data() + 26);
    const uint16_t files = readLE16(h.data() + 28);
    out.flags = readLE16(h.data() + 30);
    out.set = readLE16(h.data() + 32);
    out.index = readLE16(h.data() + 34);
    if (readLE32(h.data()) != kSignature)
        return Error::fail(what + " isn't a Microsoft cabinet");
    if (h[25] != 1 || h[24] != 3)
        return Error::fail(what + " is of a version Reluva doesn't read");
    if (size > v.size || filesAt > size)
        return Error::fail(what + " is cut short");
    // Everything up to the end of the file entries, at their longest.
    const size_t want =
        size_t(std::min<uint64_t>(size, uint64_t(filesAt) + files * (kFileEntrySize + kLongestName + 1)));
    if (Error e = readPart(v, 0, want, h))
        return e;
    size_t at = kHeaderSize;
    uint8_t folderReserve = 0;
    if (out.flags & kFlagReserve) {
        if (at + 4 > h.size())
            return Error::fail(what + " is damaged");
        at += 4 + readLE16(h.data() + at);
        folderReserve = h[kHeaderSize + 2];
        out.blockReserve = h[kHeaderSize + 3];
    }
    const auto text = [&](std::string &s) {
        s.clear();
        for (; at < h.size() && h[at]; ++at)
            s.push_back(char(h[at]));
        ++at;
        return at <= h.size() && s.size() <= kLongestName;
    };
    std::string unused;
    if ((out.flags & kFlagPrevious) && !(text(unused) && text(unused)))
        return Error::fail(what + " is damaged");
    if ((out.flags & kFlagNext) && !(text(out.next) && text(unused)))
        return Error::fail(what + " is damaged");
    for (uint16_t i = 0; i < folders; ++i, at += 8 + folderReserve) {
        if (at + 8 > h.size())
            return Error::fail(what + " is damaged");
        out.folders.push_back({readLE32(h.data() + at), readLE16(h.data() + at + 4), readLE16(h.data() + at + 6)});
        if (out.folders.back().offset > size)
            return Error::fail(what + " is damaged");
    }
    at = filesAt;
    for (uint16_t i = 0; i < files; ++i) {
        if (at + kFileEntrySize > h.size())
            return Error::fail(what + " is damaged");
        Cabinet::Entry e;
        e.file.size = readLE32(h.data() + at);
        e.file.offset = readLE32(h.data() + at + 4);
        e.folder = readLE16(h.data() + at + 8);
        e.file.date = readLE16(h.data() + at + 10);
        e.file.time = readLE16(h.data() + at + 12);
        e.file.attributes = readLE16(h.data() + at + 14);
        at += kFileEntrySize;
        std::string name;
        if (!text(name) || name.empty())
            return Error::fail(what + " is damaged");
        e.file.name = e.file.attributes & kNameIsUtf8 ? name : text::windows1252ToUtf8(name);
        if (e.folder < kFromPrevious && e.folder >= folders)
            return Error::fail(what + " is damaged");
        out.entries.push_back(std::move(e));
    }
    return Error::success();
}

} // namespace

long CabinetSet::find(std::string_view name) const {
    for (size_t i = 0; i < files.size(); ++i)
        if (files[i].name == name)
            return long(i);
    return -1;
}

Error readCabinetSet(std::vector<CabinetVolume> volumes, CabinetSet &out) {
    out = CabinetSet{};
    if (volumes.empty())
        return Error::fail("No cabinet");
    bool runsOn = false; // whether the last cabinet's last folder goes on into the next
    uint16_t set = 0;
    size_t first = 0;
    for (size_t v = 0; v < volumes.size(); ++v) {
        Cabinet cab;
        if (Error e = readCabinet(volumes[v], cab))
            return e;
        if (v == 0 && (cab.flags & kFlagPrevious))
            return Error::fail("The cabinet " + volumes[v].name + " isn't its set's first");
        if (v == 0) {
            set = cab.set;
            first = cab.index;
        } else if (cab.set != set || cab.index != first + v) {
            return Error::fail("The cabinets " + volumes[v].name + " and " + volumes[0].name + " aren't one set");
        }
        out.blockReserve.push_back(cab.blockReserve);
        const bool fromPrevious = std::any_of(cab.entries.begin(), cab.entries.end(), [](const Cabinet::Entry &e) {
            return e.folder == kFromPrevious || e.folder == kPreviousAndNext;
        });
        const bool toNext = std::any_of(cab.entries.begin(), cab.entries.end(), [](const Cabinet::Entry &e) {
            return e.folder == kToNext || e.folder == kPreviousAndNext;
        });
        if (fromPrevious != runsOn || (cab.folders.empty() && !cab.entries.empty()))
            return Error::fail("The cabinets " + volumes[v].name + " and the one before aren't one set");
        if (toNext && !(cab.flags & kFlagNext))
            return Error::fail("The cabinet " + volumes[v].name + " is damaged");
        // Each of its folders by the set's index.
        std::vector<size_t> folderOf;
        for (size_t f = 0; f < cab.folders.size(); ++f) {
            const Cabinet::Folder &folder = cab.folders[f];
            if (f == 0 && fromPrevious) {
                if (out.folders.back().compression != folder.compression)
                    return Error::fail("The cabinet " + volumes[v].name + " is damaged");
                out.folders.back().parts.push_back({v, folder.offset, folder.blocks});
                folderOf.push_back(out.folders.size() - 1);
                continue;
            }
            out.folders.push_back({folder.compression, {{v, folder.offset, folder.blocks}}});
            folderOf.push_back(out.folders.size() - 1);
        }
        for (Cabinet::Entry &e : cab.entries) {
            // Listed already, in the cabinet it starts in.
            if (e.folder == kFromPrevious || e.folder == kPreviousAndNext)
                continue;
            e.file.folder = folderOf[e.folder == kToNext ? cab.folders.size() - 1 : e.folder];
            out.files.push_back(std::move(e.file));
        }
        runsOn = toNext;
        const bool last = v + 1 == volumes.size();
        if (cab.flags & kFlagNext) {
            if (last)
                return Error::fail("The cabinet " + cab.next + " is needed after " + volumes[v].name);
            if (fs::toLower(cab.next) != fs::toLower(volumes[v + 1].name))
                return Error::fail("The cabinet after " + volumes[v].name + " is " + cab.next + ", not " +
                                   volumes[v + 1].name);
        } else if (!last) {
            return Error::fail("The cabinet " + volumes[v].name + " is its set's last");
        }
    }
    out.volumes = std::move(volumes);
    return Error::success();
}

Error CabinetReader::readVolume(size_t volume, uint64_t at, uint8_t *out, size_t n) {
    const CabinetVolume &v = _set->volumes[volume];
    if (at > v.size || v.size - at < n)
        return Error::fail("The cabinet " + v.name + " is cut short");
    if (v.bytes) {
        if (at > v.bytes->size() || v.bytes->size() - at < n)
            return Error::fail("The cabinet " + v.name + " is cut short");
        std::copy_n(v.bytes->begin() + std::ptrdiff_t(at), n, out);
        return Error::success();
    }
    if (_open.size() < _set->volumes.size())
        _open.resize(_set->volumes.size());
    std::unique_ptr<Open> &o = _open[volume];
    if (!o) {
        o = std::make_unique<Open>();
        if (v.disc) {
            if (Error e = o->disc.open(*v.disc))
                return e;
        } else {
            o->file.open(v.file, std::ios::binary);
            if (!o->file)
                return Error::fail("Couldn't read " + v.file.string());
        }
    }
    if (v.disc)
        return o->disc.read(v.discSector, at, out, n);
    o->file.clear();
    o->file.seekg(std::streamoff(at));
    if (!o->file.read(reinterpret_cast<char *>(out), std::streamsize(n)))
        return Error::fail("Couldn't read " + v.file.string() + ": it ends early");
    return Error::success();
}

Error CabinetReader::start(size_t folder) {
    if (folder >= _set->folders.size() || _set->folders[folder].parts.empty())
        return Error::fail("No such folder in the cabinet");
    _folder = folder;
    _part = 0;
    _block = 0;
    _offset = _set->folders[folder].parts[0].offset;
    _end = 0;
    _blockSize = 0;
    _window.clear();
    const uint16_t compression = _set->folders[folder].compression;
    if ((compression & 0x0f) == kLzx) {
        const int windowBits = compression >> 8 & 0x1f;
        if (!_lzx || _lzxWindowBits != windowBits) {
            _lzx = std::make_unique<LzxDecoder>(windowBits);
            _lzxWindowBits = windowBits;
        }
        _lzx->reset();
    }
    return Error::success();
}

Error CabinetReader::readBlock(std::vector<uint8_t> &data, uint16_t &unpacked) {
    const CabinetFolder &folder = _set->folders[_folder];
    data.clear();
    for (;;) {
        if (_block >= folder.parts[_part].blocks) {
            if (_part + 1 >= folder.parts.size())
                return Error::fail("A file runs past the end of its cabinet folder");
            ++_part;
            _block = 0;
            _offset = folder.parts[_part].offset;
        }
        const size_t volume = folder.parts[_part].volume;
        const size_t reserve = _set->blockReserve[volume];
        std::vector<uint8_t> header(8 + reserve);
        if (Error e = readVolume(volume, _offset, header.data(), header.size()))
            return e;
        const uint16_t packed = readLE16(header.data() + 4);
        unpacked = readLE16(header.data() + 6);
        const size_t had = data.size();
        data.resize(had + packed);
        if (Error e = readVolume(volume, _offset + header.size(), data.data() + had, packed))
            return e;
        _offset += header.size() + packed;
        ++_block;
        const uint32_t sum = readLE32(header.data());
        if (sum != 0 && checksum(header.data() + 4, header.size() - 4, checksum(data.data() + had, packed, 0)) != sum)
            return Error::fail("A block of the cabinet " + _set->volumes[volume].name + " is damaged");
        // A block cut at a cabinet's end says it unpacks to nothing; the
        // rest of it is the next cabinet's first, which says the whole.
        if (unpacked != 0)
            return Error::success();
        if (_block != folder.parts[_part].blocks || _part + 1 >= folder.parts.size())
            return Error::fail("A block of the cabinet " + _set->volumes[volume].name + " is damaged");
    }
}

Error CabinetReader::nextBlock() {
    const uint16_t method = _set->folders[_folder].compression & 0x0f;
    if (method != kStored && method != kMsZip && method != kLzx)
        return Error::fail(method == kQuantum ? "A file is packed with Quantum, which Reluva doesn't read yet"
                                              : "A file is packed in a way cabinets haven't");
    std::vector<uint8_t> data;
    uint16_t unpacked = 0;
    if (Error e = readBlock(data, unpacked))
        return e;
    if (_window.size() > kMsZipHistory)
        _window.erase(_window.begin(), _window.end() - std::ptrdiff_t(kMsZipHistory));
    const size_t had = _window.size();
    if (method == kStored) {
        if (data.size() != unpacked)
            return Error::fail("A cabinet's block is damaged");
        _window.insert(_window.end(), data.begin(), data.end());
    } else if (method == kLzx) {
        if (unpacked > LzxDecoder::kFrameSize)
            return Error::fail("A cabinet's LZX block is damaged");
        _window.resize(unpacked);
        if (Error e = _lzx->frame(data.data(), data.size(), _window.data(), unpacked))
            return e;
    } else {
        size_t used = 0;
        if (unpacked > kLargestBlock || data.size() < 2 || data[0] != 'C' || data[1] != 'K' ||
            inflateMore(data.data() + 2, data.size() - 2, _window, used, had + unpacked) ||
            _window.size() != had + unpacked)
            return Error::fail("A cabinet's MSZIP block is damaged");
    }
    _blockSize = unpacked;
    _end += unpacked;
    return Error::success();
}

Error CabinetReader::extract(size_t index, const std::function<Error(const uint8_t *data, size_t size)> &sink) {
    if (index >= _set->files.size())
        return Error::fail("No such file in the cabinet");
    const CabinetFile &f = _set->files[index];
    uint64_t at = f.offset;
    const uint64_t end = uint64_t(f.offset) + f.size;
    if (f.folder != _folder || at < _end - _blockSize)
        if (Error e = start(f.folder))
            return e;
    while (at < end) {
        if (at >= _end) {
            if (Error e = nextBlock()) {
                _folder = SIZE_MAX; // part way through a block: start again next time
                return e;
            }
            continue;
        }
        const uint64_t blockStart = _end - _blockSize;
        const size_t n = size_t(std::min(end, _end) - at);
        if (Error e = sink(_window.data() + (_window.size() - _blockSize) + (at - blockStart), n))
            return e;
        at += n;
    }
    return Error::success();
}

Error extractCabinetFile(const std::shared_ptr<const CabinetSet> &set, size_t index, std::vector<uint8_t> &out) {
    out.clear();
    CabinetReader reader(set);
    return reader.extract(index, [&](const uint8_t *data, size_t size) {
        out.insert(out.end(), data, data + size);
        return Error::success();
    });
}

} // namespace reluva
