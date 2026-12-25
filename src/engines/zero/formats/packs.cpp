// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/zero/formats/packs.h"

#include "audio/ima.h"

#include <algorithm>
#include <array>
#include <fstream>

namespace reluva::zero {

namespace {

constexpr uint32_t kInfo = hashName("Info");
constexpr uint32_t kData = hashName("Data");
// Around a bank, and around films; their names aren't known.
constexpr uint32_t kBankOuter = 0x5e262256;
constexpr uint32_t kFilmsOuter = 0x2f1f7060;
constexpr uint32_t kFilmsInner = 0xf9f40518;
// A sound's length in samples; its name isn't known.
constexpr uint32_t kFrames = 0x1d48feef;
constexpr uint64_t kHeader = 8;
constexpr int kDeepest = 8;

// Reads the headers of a file's chunks between two places in it, and what's
// in those that lead to packs.
class PackFinder {
public:
    PackFinder(const std::filesystem::path &file, std::vector<Pack> &out)
        : _path(file), _in(file, std::ios::binary), _out(out) {}

    bool walk(uint64_t from, uint64_t to, int depth) {
        uint64_t infoAt = 0;
        for (uint64_t at = from; at + kHeader <= to;) {
            uint32_t tag = 0;
            uint32_t size = 0;
            if (!header(at, tag, size) || size > to - at - kHeader)
                return false;
            const uint64_t data = at + kHeader;
            at = (data + size + 3) & ~uint64_t(3);
            if (tag == kInfo) {
                infoAt = data;
                if (!addPack(data, size))
                    return false;
            } else if (tag == kData && infoAt != 0) {
                Pack &pack = _out.back();
                pack.hasData = true;
                for (PackItem &item : pack.items)
                    item.offset += data;
            } else if (leadsOn(tag) && depth < kDeepest) {
                if (tag != zero::tag("lvl_") && tag != zero::tag("ucfb"))
                    _kind = kindIn(tag);
                // A nested level's name and size come before its chunks.
                if (!walk(data + (tag == zero::tag("lvl_") ? kHeader : 0), data + size, depth + 1))
                    return false;
            }
        }
        return true;
    }

private:
    static bool leadsOn(uint32_t tag) {
        return tag == zero::tag("ucfb") || tag == zero::tag("lvl_") || tag == kBankOuter ||
               tag == hashName("SampleBank") || tag == hashName("StreamList") || tag == hashName("Stream") ||
               tag == kFilmsOuter || tag == kFilmsInner;
    }

    static Pack::Kind kindIn(uint32_t tag) {
        if (tag == kFilmsOuter || tag == kFilmsInner)
            return Pack::Kind::kFilms;
        return tag == kBankOuter || tag == hashName("SampleBank") ? Pack::Kind::kBank : Pack::Kind::kStream;
    }

    bool header(uint64_t at, uint32_t &tag, uint32_t &size) {
        std::array<uint8_t, kHeader> bytes{};
        if (!read(at, bytes.data(), bytes.size()))
            return false;
        tag = readLE32(bytes.data());
        size = readLE32(bytes.data() + 4);
        return true;
    }

    bool read(uint64_t at, uint8_t *to, size_t size) {
        _in.seekg(std::streamoff(at));
        _in.read(reinterpret_cast<char *>(to), std::streamsize(size));
        return bool(_in);
    }

    bool addPack(uint64_t at, uint32_t size) {
        std::vector<uint8_t> bytes(size);
        Pack pack;
        if (!read(at, bytes.data(), size) || readPackInfo({kInfo, bytes.data(), size}, pack))
            return false;
        pack.kind = _kind;
        pack.file = _path;
        _out.push_back(std::move(pack));
        return true;
    }

    std::filesystem::path _path;
    std::ifstream _in;
    std::vector<Pack> &_out;
    Pack::Kind _kind = Pack::Kind::kBank;
};

} // namespace

const PackItem *Pack::find(uint32_t item) const {
    const auto it = std::find_if(items.begin(), items.end(), [&](const PackItem &i) { return i.name == item; });
    return it == items.end() ? nullptr : &*it;
}

Error readPackInfo(const UcfbChunk &info, Pack &out) {
    out = {};
    PackItem item;
    bool inItem = false;
    uint64_t at = 0;
    uint32_t padding = 0;
    uint32_t alias = 0;
    for (size_t pos = 0; pos + 4 <= info.size;) {
        const uint32_t key = info.u32(pos);
        pos += 4;
        // Zeroes fill what's left.
        if (key == 0)
            break;
        if (key == hashName("SampleInfo") || key == hashName("SegmentInfo"))
            continue;
        if (key == hashName("Sample") || key == hashName("Segment")) {
            item = {};
            padding = 0;
            alias = 0;
            inItem = true;
            continue;
        }
        if (key == hashName("SampleEnd") || key == hashName("SegmentEnd")) {
            // Another's data under a second name takes no room of its own (0x5e17ab).
            if (const PackItem *other = alias ? out.find(alias) : nullptr) {
                item.offset = other->offset;
                item.size = other->size;
                item.frames = other->frames;
            } else {
                item.offset = at;
                at += uint64_t(item.size) + padding;
            }
            out.items.push_back(item);
            inItem = false;
            continue;
        }
        if (pos + 4 > info.size)
            return Error::fail("A list of sounds or films cut short");
        const uint32_t value = info.u32(pos);
        pos += 4;
        if (inItem) {
            if (key == hashName("ID") || key == hashName("Name"))
                item.name = value;
            else if (key == hashName("Frequency"))
                item.rate = int(value);
            else if (key == hashName("Size") || key == hashName("Length"))
                item.size = value;
            else if (key == kFrames)
                item.frames = value;
            else if (key == hashName("Padding"))
                padding = value;
            else if (key == hashName("Alias"))
                alias = value;
        } else if (key == hashName("Name")) {
            out.name = value;
        } else if (key == hashName("Format")) {
            out.format = int(value);
        } else if (key == hashName("NumChannels")) {
            out.channels = int(value);
        }
    }
    if (inItem || out.channels < 1 || out.channels > 2)
        return Error::fail("A list of sounds or films that can't be read");
    return Error::success();
}

Error findPacks(const std::filesystem::path &file, std::vector<Pack> &out) {
    std::error_code problem;
    const uint64_t size = std::filesystem::file_size(file, problem);
    if (problem || !PackFinder(file, out).walk(0, size, 0))
        return Error::fail("Can't read what's in " + file.filename().string());
    return Error::success();
}

Error loadPackItem(const Pack &pack, const PackItem &item, std::vector<uint8_t> &out) {
    std::ifstream in(pack.file, std::ios::binary);
    std::error_code problem;
    const uint64_t size = std::filesystem::file_size(pack.file, problem);
    if (!pack.hasData || problem || item.offset > size || item.size > size - item.offset)
        return Error::fail("A sound or film runs past the end of " + pack.file.filename().string());
    out.resize(item.size);
    in.seekg(std::streamoff(item.offset));
    in.read(reinterpret_cast<char *>(out.data()), std::streamsize(out.size()));
    return in ? Error::success() : Error::fail("Can't read " + pack.file.filename().string());
}

Error loadPackSound(const Pack &pack, const PackItem &item, audio::Sound &out) {
    std::vector<uint8_t> bytes;
    if (Error err = loadPackItem(pack, item, bytes))
        return err;
    out = {};
    out.rate = item.rate;
    out.channels = pack.channels;
    if (pack.format == kFormatPcm) {
        for (size_t i = 0; i + 2 <= bytes.size(); i += 2)
            out.samples.push_back(int16_t(readLE16(&bytes[i])));
    } else if (pack.format == kFormatAdpcm) {
        out.samples = decodeStreamAdpcm(bytes, pack.channels);
    } else {
        return Error::fail("A sound in a format that isn't known");
    }
    return Error::success();
}

std::vector<int16_t> decodeStreamAdpcm(const std::vector<uint8_t> &data, int channels) {
    constexpr size_t kStart = 4; // the first sample and the step, for each channel
    constexpr size_t kTurn = 4;  // bytes, or 8 samples
    constexpr size_t kTurns = 8;
    constexpr size_t kTurnSamples = kTurn * 2;
    const auto count = size_t(channels);
    const size_t block = (kStart + kTurn * kTurns) * count;
    std::vector<int16_t> out(data.size() / block * kTurns * kTurnSamples * count);
    for (size_t b = 0; b + block <= data.size(); b += block)
        for (size_t c = 0; c < count; ++c) {
            const uint8_t *start = &data[b + c * kStart];
            audio::ImaChannel channel{int16_t(readLE16(start)), std::min<int>(start[2], 88)};
            int16_t *to = &out[b / block * kTurns * kTurnSamples * count + c];
            for (size_t turn = 0; turn < kTurns; ++turn)
                for (size_t i = 0; i < kTurnSamples; ++i, to += count) {
                    const uint8_t codes = data[b + kStart * count + (turn * count + c) * kTurn + i / 2];
                    *to = channel.decode(i % 2 ? codes >> 4 : codes & 15);
                }
        }
    return out;
}

} // namespace reluva::zero
