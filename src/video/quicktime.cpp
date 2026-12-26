// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/quicktime.h"

#include "audio/ima4.h"
#include "common/bytes.h"
#include "common/inflate.h"

#include <algorithm>
#include <functional>

namespace reluva::quicktime {

namespace {

// A header past this is a damaged one: the largest seen is under 2 MB.
constexpr uint64_t kMostHeader = 64u << 20;
constexpr int kMostDepth = 8;
constexpr uint32_t kMostSamples = 1 << 20; // of a track: some 10 hours of frames

/** Calls `use` with each atom's tag and contents; false when one runs past the end. */
bool eachAtom(const uint8_t *data, size_t size, const std::function<bool(uint32_t, const uint8_t *, size_t)> &use) {
    size_t at = 0;
    while (size - at >= 8) {
        const uint64_t length = readBE32(data + at);
        // Zero ends a list, or is an atom that goes on to the end.
        const uint64_t whole = length == 0 ? size - at : length;
        if (whole < 8 || whole > size - at)
            return false;
        if (!use(readBE32(data + at + 4), data + at + 8, size_t(whole - 8)))
            return false;
        at += size_t(whole);
    }
    return true;
}

/** An atom's contents, and the values in them; those past its end are 0. */
struct Table {
    const uint8_t *data = nullptr;
    size_t size = 0;

    uint32_t u32(size_t at) const { return at + 4 <= size ? readBE32(data + at) : 0; }
    uint16_t u16(size_t at) const { return at + 2 <= size ? readBE16(data + at) : uint16_t(0); }
    /** How many records of `each` bytes there are from `from` on, `count` at most. */
    size_t fits(size_t from, size_t each, size_t count) const {
        return from > size ? 0 : std::min(count, (size - from) / each);
    }
};

/** A sound's description: how its samples lie in the file. */
struct SoundLayout {
    uint32_t kind = 0;
    int channels = 0;
    int bits = 0;
    int rate = 0;

    bool parse(const std::vector<uint8_t> &d) {
        if (d.size() < 36)
            return false;
        kind = readBE32(&d[4]);
        channels = readBE16(&d[24]);
        bits = readBE16(&d[26]);
        rate = readBE16(&d[32]);
        return channels >= 1 && channels <= 2 && rate > 0;
    }
    /** The bytes `samples` of the track's take, all the channels'. */
    uint64_t bytes(uint64_t samples) const {
        if (kind == tagBE('i', 'm', 'a', '4'))
            return samples / audio::kIma4PacketSamples * audio::kIma4PacketBytes * uint64_t(channels);
        return samples * uint64_t(channels) * uint64_t(bits == 8 ? 1 : 2);
    }
    bool decode(const std::vector<uint8_t> &data, std::vector<int16_t> &out) const {
        if (kind == tagBE('i', 'm', 'a', '4')) {
            audio::decodeIma4(data.data(), data.size(), channels, out);
            return true;
        }
        if (bits == 8 && (kind == tagBE('t', 'w', 'o', 's') || kind == tagBE('r', 'a', 'w', ' '))) {
            const int zero = kind == tagBE('r', 'a', 'w', ' ') ? 128 : 0;
            for (const uint8_t b : data)
                out.push_back(int16_t((zero ? int(b) - zero : int(int8_t(b))) * 256));
            return true;
        }
        const bool little = kind == tagBE('s', 'o', 'w', 't');
        if (bits != 16 || (!little && kind != tagBE('t', 'w', 'o', 's')))
            return false;
        for (size_t i = 0; i + 2 <= data.size(); i += 2)
            out.push_back(int16_t(little ? readLE16(&data[i]) : readBE16(&data[i])));
        return true;
    }
};

} // namespace

bool ImageDescription::parse(const uint8_t *data, size_t size) {
    if (size < 86)
        return false;
    size = std::min<size_t>(size, readBE32(data));
    if (size < 86)
        return false;
    codec = readBE32(data + 4);
    width = readBE16(data + 32);
    height = readBE16(data + 34);
    depth = readBE16(data + 82);
    // -1: the system's own colours; 0: a colour table follows.
    if (readBE16(data + 84) == 0 && size >= 94) {
        const size_t count = std::min<size_t>(size_t(readBE16(data + 92)) + 1, (size - 94) / 8);
        const bool device = readBE16(data + 90) & 0x8000; // the entries in order, their numbers unused
        for (size_t i = 0; i < count; ++i) {
            const uint8_t *entry = data + 94 + i * 8;
            const size_t index = device ? i : readBE16(entry);
            if (index < palette.size())
                palette[index] = {entry[2], entry[4], entry[6]};
        }
        hasPalette = true;
    }
    return width > 0 && height > 0;
}

int Track::sampleAt(int64_t time) const {
    const auto after =
        std::upper_bound(samples.begin(), samples.end(), time, [](int64_t t, const Sample &s) { return t < s.time; });
    return int(after - samples.begin()) - 1;
}

Error Movie::readAt(uint64_t offset, uint64_t size, std::vector<uint8_t> &out) {
    if (offset > _fileSize || size > _fileSize - offset)
        return Error::fail("The movie's data runs past its end");
    out.resize(size_t(size));
    _file.clear();
    _file.seekg(std::streamoff(offset));
    if (size && !_file.read(reinterpret_cast<char *>(out.data()), std::streamsize(size)))
        return Error::fail("Couldn't read the movie");
    return Error::success();
}

Error Movie::open(const std::filesystem::path &file) {
    _tracks.clear();
    _file.close();
    _file.clear();
    _file.open(file, std::ios::binary | std::ios::ate);
    const std::string name = file.filename().string();
    if (!_file)
        return Error::fail("Couldn't open " + name);
    _fileSize = uint64_t(_file.tellg());
    std::vector<uint8_t> atom;
    for (uint64_t at = 0; at + 8 <= _fileSize;) {
        if (Error e = readAt(at, 8, atom))
            return e;
        const uint32_t length = readBE32(atom.data());
        const uint32_t tag = readBE32(&atom[4]);
        const uint64_t whole = length == 0 ? _fileSize - at : length;
        if (whole < 8 || whole > _fileSize - at)
            break;
        if (tag == tagBE('m', 'o', 'o', 'v')) {
            if (whole > kMostHeader)
                break;
            if (Error e = readAt(at + 8, whole - 8, atom))
                return e;
            if (Error e = parseMovie(atom.data(), atom.size(), 0))
                return Error::fail(name + ": " + e.message);
            return Error::success();
        }
        at += whole;
    }
    return Error::fail(name + " isn't a QuickTime movie");
}

Error Movie::parseMovie(const uint8_t *data, size_t size, int depth) {
    Error failed;
    const bool whole = eachAtom(data, size, [&](uint32_t tag, const uint8_t *d, size_t n) {
        const Table t{d, n};
        if (tag == tagBE('m', 'v', 'h', 'd')) {
            _timeScale = std::max<uint32_t>(t.u32(12), 1);
            _duration = t.u32(16);
        } else if (tag == tagBE('t', 'r', 'a', 'k')) {
            failed = parseTrack(d, n);
        } else if (tag == tagBE('m', 'o', 'o', 'v') && depth < kMostDepth) {
            failed = parseMovie(d, n, depth + 1);
        } else if (tag == tagBE('c', 'm', 'o', 'v') && depth < kMostDepth) {
            // The header deflated: how, then its size and its bytes (a zlib header first).
            std::vector<uint8_t> plain;
            uint32_t how = 0;
            eachAtom(d, n, [&](uint32_t inner, const uint8_t *p, size_t count) {
                if (inner == tagBE('d', 'c', 'o', 'm') && count >= 4) {
                    how = readBE32(p);
                } else if (inner == tagBE('c', 'm', 'v', 'd') && count > 6 && how == tagBE('z', 'l', 'i', 'b')) {
                    size_t used = 0;
                    failed = inflateStream(p + 6, count - 6, plain, used, kMostHeader);
                }
                return true;
            });
            if (failed.ok)
                failed = plain.empty() ? Error::fail("its header's compression isn't one read")
                                       : parseMovie(plain.data(), plain.size(), depth + 1);
        }
        return failed.ok;
    });
    if (!failed.ok)
        return failed;
    return whole ? Error::success() : Error::fail("its header is damaged");
}

Error Movie::parseTrack(const uint8_t *data, size_t size) {
    Track track;
    Table times;
    Table sizes;
    Table groups;
    Table chunks;
    Table keys;
    bool allKeys = true;
    int depth = 0; // of the atoms within atoms
    std::function<bool(uint32_t, const uint8_t *, size_t)> use = [&](uint32_t tag, const uint8_t *d, size_t n) {
        const Table t{d, n};
        switch (tag) {
        case tagBE('m', 'd', 'i', 'a'):
        case tagBE('m', 'i', 'n', 'f'):
        case tagBE('s', 't', 'b', 'l'):
        case tagBE('e', 'd', 't', 's'):
            if (depth < kMostDepth) {
                ++depth;
                const bool whole = eachAtom(d, n, use);
                --depth;
                return whole;
            }
            return false;
        case tagBE('t', 'k', 'h', 'd'):
            track.enabled = t.u32(0) & 1;
            track.id = t.u32(12);
            track.layer = int16_t(t.u16(32));
            track.volume = int16_t(t.u16(36)) / 256.0;
            track.width = t.u16(76);
            track.height = t.u16(80);
            break;
        case tagBE('e', 'l', 's', 't'):
            for (size_t i = 0; i < t.fits(8, 12, t.u32(4)); ++i)
                track.edits.push_back(
                    {t.u32(8 + i * 12), int32_t(t.u32(12 + i * 12)), int32_t(t.u32(16 + i * 12)) / 65536.0});
            break;
        case tagBE('t', 'r', 'e', 'f'):
            return eachAtom(d, n, [&](uint32_t kind, const uint8_t *ids, size_t count) {
                for (size_t i = 0; i + 4 <= count; i += 4)
                    track.references[kind].push_back(readBE32(ids + i));
                return true;
            });
        case tagBE('m', 'd', 'h', 'd'):
            track.timeScale = std::max<uint32_t>(t.u32(12), 1);
            track.duration = t.u32(16);
            break;
        case tagBE('h', 'd', 'l', 'r'):
            // The media's own; another, in 'minf', says how its data is reached.
            if (t.u32(4) == tagBE('m', 'h', 'l', 'r'))
                track.type = t.u32(8);
            break;
        case tagBE('v', 'm', 'h', 'd'):
            track.mode = t.u16(4);
            break;
        case tagBE('s', 't', 's', 'd'): {
            size_t at = 8;
            for (uint32_t i = 0; i < t.u32(4); ++i) {
                const size_t length = t.u32(at);
                if (length < 16 || at > n || length > n - at)
                    return false;
                track.descriptions.emplace_back(d + at, d + at + length);
                at += length;
            }
            break;
        }
        case tagBE('s', 't', 't', 's'):
            times = t;
            break;
        case tagBE('s', 't', 's', 'z'):
            sizes = t;
            break;
        case tagBE('s', 't', 's', 'c'):
            groups = t;
            break;
        case tagBE('s', 't', 'c', 'o'):
            chunks = t;
            break;
        case tagBE('s', 't', 's', 's'):
            keys = t;
            allKeys = false;
            break;
        default:
            break;
        }
        return true;
    };
    if (!eachAtom(data, size, use))
        return Error::fail("a track's header is damaged");

    // The chunks, each with as many samples as the last group to begin by it says.
    const size_t chunkCount = chunks.fits(8, 4, chunks.u32(4));
    const size_t groupCount = groups.fits(8, 12, groups.u32(4));
    size_t group = 0;
    for (size_t i = 0; i < chunkCount && groupCount; ++i) {
        while (group + 1 < groupCount && groups.u32(8 + (group + 1) * 12) <= i + 1)
            ++group;
        track._chunks.push_back(
            {chunks.u32(8 + i * 4), groups.u32(12 + group * 12), int(groups.u32(16 + group * 12)) - 1});
    }
    if (track.type != tagBE('s', 'o', 'u', 'n')) {
        const uint32_t each = sizes.u32(4);
        const uint32_t count = sizes.u32(8);
        if (count > kMostSamples || (each == 0 && sizes.fits(12, 4, count) < count))
            return Error::fail("a track's sizes are cut short");
        size_t run = 0;
        uint32_t left = times.u32(8);
        int64_t time = 0;
        for (const Track::Chunk &chunk : track._chunks) {
            uint64_t offset = chunk.offset;
            for (uint32_t i = 0; i < chunk.samples && track.samples.size() < count; ++i) {
                while (left == 0 && run + 1 < times.u32(4) && 8 + (run + 1) * 8 < times.size)
                    left = times.u32(8 + ++run * 8);
                Sample sample;
                sample.offset = offset;
                sample.size = each ? each : sizes.u32(12 + track.samples.size() * 4);
                sample.time = time;
                sample.duration = left ? times.u32(12 + run * 8) : 0;
                sample.key = allKeys;
                sample.description = chunk.description;
                left -= left ? 1 : 0;
                time += sample.duration;
                offset += sample.size;
                track.samples.push_back(sample);
            }
        }
        for (size_t i = 0; i < keys.fits(8, 4, keys.u32(4)); ++i) {
            const uint32_t number = keys.u32(8 + i * 4);
            if (number >= 1 && number <= track.samples.size())
                track.samples[number - 1].key = true;
        }
        track._chunks.clear();
    }
    _tracks.push_back(std::move(track));
    return Error::success();
}

const Track *Movie::first(uint32_t type) const {
    for (const Track &t : _tracks)
        if (t.type == type && t.enabled)
            return &t;
    return nullptr;
}

const Track *Movie::track(uint32_t id) const {
    for (const Track &t : _tracks)
        if (t.id == id)
            return &t;
    return nullptr;
}

Error Movie::read(const Sample &sample, std::vector<uint8_t> &out) {
    return readAt(sample.offset, sample.size, out);
}

Error Movie::readSound(const Track &track, audio::Sound &out) {
    out = audio::Sound{};
    SoundLayout layout;
    if (track.descriptions.empty() || !layout.parse(track.descriptions.front()))
        return Error::fail("The movie's sound isn't one played");
    std::vector<int16_t> all;
    // Decoded in one go: ima4 runs on from one chunk into the next.
    std::vector<uint8_t> data;
    std::vector<uint8_t> chunkData;
    for (const Track::Chunk &chunk : track._chunks) {
        if (Error e = readAt(chunk.offset, layout.bytes(chunk.samples), chunkData))
            return e;
        data.insert(data.end(), chunkData.begin(), chunkData.end());
    }
    if (!layout.decode(data, all))
        return Error::fail("The movie's sound isn't one played");
    out.rate = layout.rate;
    out.channels = layout.channels;
    out.sourceBits = layout.bits;
    out.format = layout.kind == tagBE('i', 'm', 'a', '4') ? 0x11 : 1;
    if (track.edits.empty()) {
        out.samples = std::move(all);
        return Error::success();
    }
    const size_t step = size_t(layout.channels);
    const uint64_t have = all.size() / step;
    for (const Edit &edit : track.edits) {
        const auto frames = size_t(double(edit.duration) / _timeScale * layout.rate + 0.5);
        const size_t start = out.samples.size();
        if (frames > (size_t(1) << 28))
            return Error::fail("The movie's sound is too long");
        out.samples.resize(start + frames * step);
        if (edit.start < 0)
            continue;
        const double from = double(edit.start) / track.timeScale * layout.rate;
        for (size_t i = 0; i < frames; ++i) {
            const auto at = uint64_t(from + double(i) * edit.rate);
            if (at >= have)
                break;
            for (size_t c = 0; c < step; ++c)
                out.samples[start + i * step + c] = all[size_t(at) * step + c];
        }
    }
    return Error::success();
}

int64_t Movie::trackTime(const Track &track, uint64_t movieTime) const {
    // Multiplied first, so that a whole time stays whole: rounded down, it would be the sample before's.
    const auto scaled = [&](uint64_t t) { return double(t) * track.timeScale / _timeScale; };
    if (track.edits.empty())
        return int64_t(scaled(movieTime));
    uint64_t begin = 0;
    for (const Edit &edit : track.edits) {
        if (movieTime < begin + edit.duration)
            return edit.start < 0 ? -1 : edit.start + int64_t(scaled(movieTime - begin) * edit.rate);
        begin += edit.duration;
    }
    return -1;
}

} // namespace reluva::quicktime
