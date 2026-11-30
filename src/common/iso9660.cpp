// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "common/iso9660.h"

#include "common/bytes.h"

#include <algorithm>
#include <array>
#include <fstream>
#include <limits>
#include <set>

namespace reluva {

namespace {

constexpr uint32_t kBlock = 2048;

class ModeOne {
public:
    explicit ModeOne(const CueTrack &track)
        : _input(track.file, std::ios::binary), _offset(track.offset), _size(track.size),
          _stride(track.mode == "MODE1/2352"   ? 2352
                  : track.mode == "MODE1/2048" ? 2048
                                               : 0) {}

    bool fits(uint32_t first, uint32_t bytes) const {
        return _input && _stride && uint64_t(first) + (uint64_t(bytes) + kBlock - 1) / kBlock <= _size / _stride;
    }

    bool read(uint32_t sector, std::span<uint8_t> bytes) {
        if (bytes.size() > kBlock || !fits(sector, uint32_t(bytes.size())))
            return false;
        const uint64_t withinTrack = uint64_t(sector) * _stride + (_stride == 2352 ? 16 : 0);
        const auto maxOffset = uint64_t(std::numeric_limits<std::streamoff>::max());
        if (withinTrack > maxOffset || _offset > maxOffset - withinTrack)
            return false;
        _input.seekg(std::streamoff(_offset + withinTrack));
        return bool(_input.read(reinterpret_cast<char *>(bytes.data()), std::streamsize(bytes.size())));
    }

private:
    std::ifstream _input;
    uint64_t _offset;
    uint64_t _size;
    uint32_t _stride;
};

bool readExtent(std::span<const uint8_t> record, IsoFile &file) {
    if (record.size() < 34)
        return false;
    const uint32_t sector = readLE32(record.data() + 2);
    const uint32_t size = readLE32(record.data() + 10);
    if (sector != readBE32(record.data() + 6) || size != readBE32(record.data() + 14) ||
        sector > UINT32_MAX - record[1])
        return false;
    file.sector = sector + record[1];
    file.size = size;
    return true;
}

bool readDirectory(ModeOne &image, const IsoFile &directory, int depth, std::set<uint32_t> &visited,
                   std::vector<IsoFile> &files) {
    if (depth > 8 || !image.fits(directory.sector, directory.size) || !visited.insert(directory.sector).second)
        return false;
    std::array<uint8_t, kBlock> block{};
    for (uint32_t sectors = 0, remaining = directory.size; remaining; ++sectors) {
        const size_t bytes = std::min(remaining, kBlock);
        if (!image.read(directory.sector + sectors, std::span(block).first(bytes)))
            return false;
        remaining -= uint32_t(bytes);
        for (size_t pos = 0; pos < bytes && block[pos]; pos += block[pos]) {
            const size_t length = block[pos];
            if (length < 34 || length > bytes - pos)
                return false;
            const auto record = std::span(block).subspan(pos, length);
            const size_t nameSize = record[32];
            if (!nameSize || nameSize > length - 33)
                return false;
            if (nameSize == 1 && record[33] <= 1)
                continue;
            std::string name(reinterpret_cast<const char *>(record.data() + 33), nameSize);
            const auto version = name.find(';');
            if (version != std::string::npos)
                name.resize(version);
            if (!name.empty() && name.back() == '.')
                name.pop_back();
            if (name.empty() || name == "." || name == ".." ||
                std::any_of(name.begin(), name.end(),
                            [](unsigned char c) { return c < 32 || c >= 127 || c == '/' || c == '\\' || c == ':'; }))
                return false;
            IsoFile file{directory.name + name};
            if (record[26] || record[27] || (record[25] & 0x80) || !readExtent(record, file) ||
                !image.fits(file.sector, file.size))
                return false;
            if (record[25] & 2) {
                file.name += '/';
                if (!readDirectory(image, file, depth + 1, visited, files))
                    return false;
            } else {
                files.push_back(std::move(file));
            }
        }
    }
    return true;
}

} // namespace

Error listIsoFiles(const CueTrack &track, std::vector<IsoFile> &files) {
    ModeOne image(track);
    std::array<uint8_t, kBlock> block{};
    for (uint32_t sector = 16; image.read(sector, block); ++sector) {
        if (std::string_view(reinterpret_cast<const char *>(block.data() + 1), 5) != "CD001" || block[0] == 255)
            break;
        if (block[0] != 1)
            continue;
        IsoFile root;
        std::set<uint32_t> visited;
        std::vector<IsoFile> entries;
        // The Ultimate Yahtzee disc stores XA metadata after the extent in the PVD root record.
        if (readLE16(block.data() + 128) != kBlock || !readExtent(std::span(block).subspan(156, 34), root) ||
            !readDirectory(image, root, 0, visited, entries))
            return Error::fail("Couldn't read the primary ISO 9660 directory");
        files = std::move(entries);
        return Error::success();
    }
    return Error::fail("No primary ISO 9660 volume in the Mode 1 track");
}

Error readIsoFile(const CueTrack &track, const IsoFile &file, uint32_t limit,
                  const std::function<bool(std::span<const uint8_t>)> &consume) {
    ModeOne image(track);
    if (!image.fits(file.sector, file.size))
        return Error::fail("Invalid CD extent for " + file.name);
    std::array<uint8_t, kBlock> block{};
    for (uint32_t sector = file.sector, remaining = std::min(file.size, limit); remaining; ++sector) {
        const auto bytes = std::span(block).first(std::min(remaining, kBlock));
        if (!image.read(sector, bytes))
            return Error::fail("Couldn't read " + file.name + " from " + track.file.string());
        if (!consume(bytes))
            return Error::fail("Stopped extracting " + file.name);
        remaining -= uint32_t(bytes.size());
    }
    return Error::success();
}

} // namespace reluva
