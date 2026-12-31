// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/nsis.h"

#include "common/bytes.h"
#include "common/iso9660.h"
#include "common/lzma.h"
#include "common/text.h"
#include "common/zip.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <memory>
#include <optional>
#include <string_view>

namespace reluva {

namespace {

// What follows the program starts on one of these; the first isn't in the checksum.
constexpr uint64_t kStep = 512;
// No program that comes before an installer's data is near this size.
constexpr uint64_t kMostProgram = 4u << 20;
constexpr std::array<uint8_t, 16> kMark = {0xef, 0xbe, 0xad, 0xde, 'N', 'u', 'l', 'l',
                                           's',  'o',  'f',  't',  'I', 'n', 's', 't'};
constexpr size_t kStartBytes = 28;
constexpr uint32_t kNoChecksum = 4; // in the flags
constexpr uint32_t kPacked = 0x80000000;

// So that a damaged installer can't take all the memory.
constexpr uint32_t kMostHeader = 64u << 20;
constexpr size_t kMostFile = size_t(1) << 30;

constexpr size_t kBlocks = 8;
constexpr size_t kStepBlock = 2;
constexpr size_t kTextBlock = 3;
constexpr size_t kStepBytes = 28;

// The installer's steps that say where files go, and its variables that do.
constexpr uint32_t kSetFolder = 11;
constexpr uint32_t kUnpackFile = 20;
constexpr uint32_t kSetVariable = 25;
constexpr uint32_t kProgramFolder = 21;
constexpr uint32_t kCurrentFolder = 22;
constexpr uint32_t kSavedFolder = 31;

// In a text, the first characters with a meaning of their own.
constexpr uint8_t kFirstMark = 252;
constexpr uint8_t kNextIsPlain = 252;
constexpr uint8_t kVariable = 253;

/** A folder, from the program's own, '/' between its parts; none if it's elsewhere. */
using Folder = std::optional<std::string>;

/** Follows where an installer's steps put files. */
class Folders {
public:
    explicit Folders(std::string_view texts) : _texts(texts) {}

    /** Whether every text was of a kind that's read. */
    bool readable() const { return _readable; }

    void enter(uint32_t text) { _current = place(text); }
    void save(uint32_t text) { _saved = place(text); }
    Folder place(uint32_t text) {
        if (text >= _texts.size()) {
            _readable = false;
            return {};
        }
        std::string_view left = _texts.substr(text);
        left = left.substr(0, left.find('\0'));
        // NSIS 3's marks are down here, where no path starts.
        if (!left.empty() && uint8_t(left[0]) < ' ')
            _readable = false;
        Folder folder = _current;
        if (left.size() >= 3 && uint8_t(left[0]) == kVariable) {
            folder = variable(uint32_t(left[1] & 0x7f) | uint32_t(left[2] & 0x7f) << 7);
            left.remove_prefix(3);
        } else if (left.find(':') != std::string_view::npos || (!left.empty() && left[0] == '\\')) {
            return {};
        }
        if (!folder)
            return {};
        std::string path;
        for (size_t i = 0; i < left.size(); ++i) {
            auto c = uint8_t(left[i]);
            if (c == kNextIsPlain && i + 1 < left.size())
                c = uint8_t(left[++i]);
            else if (c >= kFirstMark)
                return {};
            path += c == '\\' ? '/' : char(c);
        }
        return join(*folder, text::windows1252ToUtf8(path));
    }

private:
    static std::string join(const std::string &folder, std::string_view path) {
        while (!path.empty() && path.front() == '/')
            path.remove_prefix(1);
        while (!path.empty() && path.back() == '/')
            path.remove_suffix(1);
        return folder.empty() || path.empty() ? folder + std::string(path) : folder + "/" + std::string(path);
    }

    Folder variable(uint32_t number) const {
        switch (number) {
        case kProgramFolder:
            return "";
        case kCurrentFolder:
            return _current;
        case kSavedFolder:
            return _saved;
        default:
            return {};
        }
    }

    std::string_view _texts;
    Folder _current;
    Folder _saved;
    bool _readable = true;
};

} // namespace

Error NSISInstaller::unreadable() const {
    return Error::fail(_name + " is an NSIS installer of a kind that isn't read");
}

Error NSISInstaller::open(const std::filesystem::path &file) {
    _files.clear();
    const std::string name = file.filename().string();
    const auto in = std::make_shared<std::ifstream>(file, std::ios::binary | std::ios::ate);
    if (!*in)
        return Error::fail("Couldn't read " + name);
    _size = uint64_t(in->tellg());
    _read = [in, name](uint64_t at, void *out, size_t n) {
        in->clear();
        if (!in->seekg(std::streamoff(at)) || !in->read(static_cast<char *>(out), std::streamsize(n)))
            return Error::fail("Couldn't read " + name);
        return Error::success();
    };
    return load(name);
}

Error NSISInstaller::open(const IsoTrack &disc, const IsoFile &file) {
    _files.clear();
    const auto in = std::make_shared<IsoTrackReader>();
    if (Error err = in->open(disc))
        return err;
    if (!in->contains(file.sector, file.size))
        return Error::fail("The disc's image is cut short at " + file.path);
    _size = file.size;
    _read = [in, sector = file.sector](uint64_t at, void *out, size_t n) { return in->read(sector, at, out, n); };
    return load(file.path);
}

Error NSISInstaller::findData(uint64_t &start) const {
    const Error isNot = Error::fail(_name + " isn't an NSIS installer");
    std::vector<uint8_t> bytes(size_t(std::min(_size, kMostProgram)));
    if (Error err = _read(0, bytes.data(), bytes.size()))
        return err;
    if (bytes.size() < 2 || bytes[0] != 'M' || bytes[1] != 'Z')
        return isNot;
    for (start = kStep; start + kStartBytes <= bytes.size(); start += kStep)
        if (std::equal(kMark.begin(), kMark.end(), &bytes[size_t(start) + 4]))
            return Error::success();
    return isNot;
}

Error NSISInstaller::load(const std::string &name) {
    _name = name;
    uint64_t start = 0;
    if (Error err = findData(start))
        return err;
    std::array<uint8_t, kStartBytes + 4> head = {};
    if (_size - start < head.size())
        return Error::fail(_name + " is cut short");
    if (Error err = _read(start, head.data(), head.size()))
        return err;
    const uint32_t size = readLE32(&head[20]);
    const uint32_t length = readLE32(&head[24]); // of all from `start` on
    const uint32_t packedSize = readLE32(&head[28]);
    if (length > _size - start)
        return Error::fail(_name + " is cut short");
    _hasChecksum = !(readLE32(head.data()) & kNoChecksum);
    const uint32_t around = uint32_t(head.size()) + (_hasChecksum ? 4 : 0);
    if (length < around || size > kMostHeader || (packedSize & ~kPacked) > length - around)
        return unreadable();
    _end = start + length - (_hasChecksum ? 4 : 0);
    // The header is kept as the files are.
    const NSISFile at{"header", start + head.size(), packedSize & ~kPacked, (packedSize & kPacked) != 0};
    std::vector<uint8_t> header;
    if (extract(at, header) || header.size() != size)
        return unreadable();
    return readHeader(header, at.offset + at.packedSize);
}

Error NSISInstaller::readHeader(const std::vector<uint8_t> &header, uint64_t dataStart) {
    if (header.size() < 4 + kBlocks * 8)
        return unreadable();
    const auto blockStart = [&](size_t block) { return size_t(readLE32(&header[4 + block * 8])); };
    const size_t steps = blockStart(kStepBlock);
    const size_t count = readLE32(&header[4 + kStepBlock * 8 + 4]);
    const size_t texts = blockStart(kTextBlock);
    const size_t textsEnd = blockStart(kTextBlock + 1);
    if (steps > texts || (texts - steps) / kStepBytes < count || textsEnd > header.size() || textsEnd < texts + 2)
        return unreadable();
    // The first text is empty, and no other is: a second 0 is NSIS 3's UTF-16.
    if (header[texts + 1] == 0)
        return unreadable();
    Folders folders({reinterpret_cast<const char *>(&header[texts]), textsEnd - texts});
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *step = &header[steps + i * kStepBytes];
        const uint32_t first = readLE32(step + 4);
        const uint32_t second = readLE32(step + 8);
        switch (readLE32(step)) {
        case kSetFolder:
            if (second != 0) // or else it only makes the folder
                folders.enter(first);
            break;
        case kSetVariable:
            if (first == kSavedFolder)
                folders.save(second);
            break;
        case kUnpackFile:
            if (const Folder path = folders.place(second); path && !path->empty()) {
                const uint64_t at = dataStart + readLE32(step + 12);
                std::array<uint8_t, 4> size = {};
                if (at + size.size() > _end)
                    return unreadable();
                if (Error err = _read(at, size.data(), size.size()))
                    return err;
                const uint32_t packedSize = readLE32(size.data());
                NSISFile file{*path, at + size.size(), packedSize & ~kPacked, (packedSize & kPacked) != 0};
                if (file.packedSize > _end - file.offset)
                    return unreadable();
                _files.push_back(std::move(file));
            }
            break;
        default:
            break;
        }
    }
    if (!folders.readable() || _files.empty()) {
        _files.clear();
        return unreadable();
    }
    return Error::success();
}

Error NSISInstaller::extract(const NSISFile &file, std::vector<uint8_t> &out) const {
    out.clear();
    std::vector<uint8_t> bytes(file.packedSize);
    if (Error err = _read(file.offset, bytes.data(), bytes.size()))
        return err;
    if (!file.packed) {
        out = std::move(bytes);
        return Error::success();
    }
    if (decompressLZMA(bytes.data(), bytes.size(), out, kMostFile))
        return Error::fail(_name + "'s " + file.path + " is damaged");
    return Error::success();
}

Error NSISInstaller::verify() const {
    if (!_hasChecksum)
        return Error::success();
    std::vector<uint8_t> bytes(1u << 20);
    uint32_t crc = 0;
    for (uint64_t at = kStep; at < _end;) {
        const auto n = size_t(std::min<uint64_t>(bytes.size(), _end - at));
        if (Error err = _read(at, bytes.data(), n))
            return err;
        crc = crc32(bytes.data(), n, crc);
        at += n;
    }
    std::array<uint8_t, 4> stored = {};
    if (Error err = _read(_end, stored.data(), stored.size()))
        return err;
    return crc == readLE32(stored.data()) ? Error::success()
                                          : Error::fail(_name + " is damaged (its checksum doesn't match)");
}

} // namespace reluva
