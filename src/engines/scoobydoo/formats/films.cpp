// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The films' table, and their frames and sound
// (docs/engines/scoobydoo/games/jinx/formats/mmf.md).

#include "engines/scoobydoo/formats/films.h"

#include "engines/scoobydoo/formats/pictures.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace reluva::scoobydoo {

namespace {

constexpr uint16_t kTableVersion = 9;
// Every chunk starts with it (0x40b0a7).
constexpr uint16_t kChunkMark = 0xf789;
constexpr size_t kChunkHead = 8;
// The chunks' kinds, as the player's switch at 0x40b0ac takes them.
enum ChunkKind : uint16_t {
    kSoundChunk = 2,
    kTrackEnd = 3,
    kShow = 6,
    kEnd = 7,
    kTime = 8,
    kWholeFrame = 10,
    kChanges = 11,
};
// The places a frame's changes are in, ahead of them: the player only
// redraws there (0x40b850).
constexpr size_t kChangedPlaces = 10;
constexpr int kTrackRate22050 = 1;

uint16_t be16(const std::vector<uint8_t> &d, size_t at) {
    return uint16_t(d[at] << 8 | d[at + 1]);
}
uint32_t be32(const std::vector<uint8_t> &d, size_t at) {
    return uint32_t(be16(d, at)) << 16 | be16(d, at + 2);
}

// One chunk: its kind, and where its bytes are.
struct Chunk {
    uint16_t kind = 0;
    size_t at = 0; // after its head
    size_t size = 0;
};

// The chunk at `at`, or an error if it isn't one.
Error chunkAt(const std::vector<uint8_t> &bytes, size_t at, Chunk &out) {
    if (at + kChunkHead > bytes.size() || be16(bytes, at) != kChunkMark)
        return Error::fail("The film has no chunk at " + std::to_string(at));
    out.kind = be16(bytes, at + 2);
    out.at = at + kChunkHead;
    out.size = be32(bytes, at + 4);
    if (out.at + out.size > bytes.size())
        return Error::fail("The film's chunk at " + std::to_string(at) + " is cut short");
    return {};
}

// A frame's packed bytes, unpacked: their size and unpacked size first,
// then `skip` bytes, then the bytes.
Error unpackChunk(const std::vector<uint8_t> &bytes, const Chunk &c, size_t skip, std::vector<uint8_t> &out) {
    if (c.size < 8 + skip)
        return Error::fail("The film's frame is cut short");
    const uint32_t packed = be32(bytes, c.at);
    const uint32_t size = be32(bytes, c.at + 4);
    const size_t from = c.at + 8 + skip;
    if (from + packed > c.at + c.size)
        return Error::fail("The film's frame is cut short");
    const std::vector<uint8_t> in(bytes.begin() + ptrdiff_t(from), bytes.begin() + ptrdiff_t(from + packed));
    return unpackPicture(in, size, out);
}

} // namespace

size_t FilmInfo::trackCount() const {
    size_t n = 0;
    while (n < tracks.size() && tracks[n] & kFilmTrackUsed)
        ++n;
    return n;
}

Error FilmFile::open(const std::filesystem::path &path) {
    _films.clear();
    if (Error e = _file.open(path))
        return e;
    if (_file.kind() != ResourceKind::kFilms)
        return Error::fail(path.string() + " isn't a films file");
    std::vector<uint8_t> table;
    if (Error e = _file.readTables(table))
        return e;
    const size_t n = _file.entries().size();
    // A field at a time for every film (0x408c50), then a count of
    // palettes, 0 in every file.
    const size_t need = 2 + n * (1 + 1 + 8 + 4 + 4 + 2 + 4 + 2) + 2;
    if (table.size() < need || be16(table, 0) != kTableVersion)
        return Error::fail(path.string() + "'s films' table is cut short or of another version");
    if (be16(table, need - 2) != 0)
        return Error::fail(path.string() + "'s films' table has palettes, which no film is known to");
    _films.resize(n);
    size_t at = 2;
    for (FilmInfo &f : _films)
        f.kind = table[at++];
    for (FilmInfo &f : _films)
        f.field2 = table[at++];
    for (FilmInfo &f : _films) {
        f.top = be16(table, at);
        f.left = be16(table, at + 2);
        f.bottom = be16(table, at + 4);
        f.right = be16(table, at + 6);
        at += 8;
    }
    for (FilmInfo &f : _films) {
        f.field5 = be32(table, at);
        at += 4;
    }
    for (FilmInfo &f : _films) {
        std::copy_n(table.begin() + ptrdiff_t(at), 4, f.tracks.begin());
        at += 4;
    }
    for (FilmInfo &f : _films) {
        f.field7 = be16(table, at);
        at += 2;
    }
    for (FilmInfo &f : _films) {
        f.field8 = be32(table, at);
        at += 4;
    }
    for (FilmInfo &f : _films) {
        f.field9 = be16(table, at);
        at += 2;
    }
    return {};
}

Error FilmDecoder::open(const FilmInfo &info, std::vector<uint8_t> bytes) {
    if (info.width() <= 0 || info.height() <= 0)
        return Error::fail("The film has no frame");
    _bytes = std::move(bytes);
    _at = 0;
    _width = info.width();
    _height = info.height();
    _frame.assign(size_t(_width) * size_t(_height) * 4, 0);
    _time = 0;
    return {};
}

Error FilmDecoder::change(const std::vector<uint8_t> &changes) {
    // Runs, each a skip and a count in bytes: a count below 0 is one
    // colour, its 4 bytes after it, over that many bytes (0x40b850).
    size_t at = 0;
    size_t to = 0;
    while (at < changes.size()) {
        if (at + 4 > changes.size())
            return Error::fail("The film's changes are cut short");
        to += be16(changes, at);
        const auto count = int16_t(be16(changes, at + 2));
        at += 4;
        const size_t n = count < 0 ? size_t(-count) : size_t(count);
        const size_t from = count < 0 ? 4 : n;
        if (to + n > _frame.size() || at + from > changes.size())
            return Error::fail("The film's changes run past its frame");
        if (count >= 0) {
            std::copy_n(changes.begin() + ptrdiff_t(at), n, _frame.begin() + ptrdiff_t(to));
        } else {
            for (size_t i = 0; i + 4 <= n; i += 4)
                std::copy_n(changes.begin() + ptrdiff_t(at), 4, _frame.begin() + ptrdiff_t(to + i));
        }
        to += n;
        at += from;
    }
    return {};
}

Error FilmDecoder::next(bool &shown) {
    shown = false;
    std::vector<uint8_t> unpacked;
    while (_at < _bytes.size()) {
        Chunk c;
        if (Error e = chunkAt(_bytes, _at, c))
            return e;
        _at = c.at + c.size;
        switch (c.kind) {
        case kWholeFrame:
            if (Error e = unpackChunk(_bytes, c, 0, unpacked))
                return e;
            if (unpacked.size() != _frame.size())
                return Error::fail("The film's whole frame isn't its frame's size");
            _frame.swap(unpacked);
            break;
        case kChanges:
            if (Error e = unpackChunk(_bytes, c, kChangedPlaces * 8, unpacked))
                return e;
            if (Error e = change(unpacked))
                return e;
            break;
        case kShow:
        case kTime:
            if (c.size < 4)
                return Error::fail("The film's time is cut short");
            _time = be32(_bytes, c.at);
            // A time alone holds the frame shown on to then (0x40c360).
            if (c.kind == kShow) {
                shown = true;
                return {};
            }
            break;
        case kEnd:
            _at = _bytes.size();
            return {};
        case kSoundChunk:
        case kTrackEnd:
            break;
        default:
            return Error::fail("The film has a chunk of kind " + std::to_string(c.kind) + ", not known");
        }
    }
    return Error::fail("The film ends with no end");
}

void FilmDecoder::picture(image::Image &out) const {
    out.w = _width;
    out.h = _height;
    out.rgba.resize(_frame.size());
    // As a picture's colours: how see-through first, then red, green and blue.
    for (size_t i = 0; i < _frame.size(); i += 4) {
        out.rgba[i] = _frame[i + 1];
        out.rgba[i + 1] = _frame[i + 2];
        out.rgba[i + 2] = _frame[i + 3];
        out.rgba[i + 3] = uint8_t(255 - _frame[i]);
    }
}

Error readFilmLength(const std::vector<uint8_t> &bytes, uint32_t &out) {
    out = 0;
    for (size_t at = 0; at < bytes.size();) {
        Chunk c;
        if (Error e = chunkAt(bytes, at, c))
            return e;
        at = c.at + c.size;
        if (c.kind == kEnd)
            return {};
        if (c.kind == kShow && c.size >= 4)
            out = std::max(out, be32(bytes, c.at));
    }
    return Error::fail("The film ends with no end");
}

Error decodeFilmSound(const FilmInfo &info, const std::vector<uint8_t> &bytes, const SoundBytesTable &table,
                      audio::Sound &out, const FilmTrackGains &gains) {
    out = {};
    out.rate = kSoundRate;
    out.channels = 2;
    const size_t count = info.trackCount();
    for (size_t t = 0; t < count; ++t)
        if ((info.tracks[t] & kFilmTrackRate) != kTrackRate22050 || !(info.tracks[t] & kFilmTrack16Bit))
            return Error::fail("The film's track " + std::to_string(t) + " is of a kind not known");

    // Each frame's time, the first at 0, which a run of a track's sound
    // starts at by its number.
    std::vector<uint32_t> times = {0};
    std::vector<Chunk> chunks;
    for (size_t at = 0; at < bytes.size();) {
        Chunk c;
        if (Error e = chunkAt(bytes, at, c))
            return e;
        at = c.at + c.size;
        if (c.kind == kEnd)
            break;
        if (c.kind == kShow && c.size >= 4)
            times.push_back(be32(bytes, c.at));
        if (c.kind == kSoundChunk || c.kind == kTrackEnd)
            chunks.push_back(c);
    }

    // A track plays in runs: from the frame its first chunk names, its
    // chunks one after another, to its end (0x40bbb0, 0x40be90).
    struct Run {
        size_t track = 0;
        uint32_t start = 0; // in frames of sound
        std::vector<uint8_t> bytes;
    };
    std::vector<Run> runs;
    std::vector<int> open(count, -1); // each track's run playing, or -1
    for (const Chunk &c : chunks) {
        if (c.size < 4)
            return Error::fail("The film's sound chunk is cut short");
        if (c.kind == kTrackEnd) {
            const uint32_t track = be32(bytes, c.at);
            if (track < count)
                open[track] = -1;
            continue;
        }
        if (c.size < 12)
            return Error::fail("The film's sound chunk is cut short");
        const uint32_t size = be32(bytes, c.at);
        const uint32_t track = be32(bytes, c.at + 4);
        const auto frame = int32_t(be32(bytes, c.at + 8));
        if (track >= count || 12 + size > c.size)
            return Error::fail("The film's sound chunk is for no track, or cut short");
        if (open[track] < 0) {
            if (frame < 0 || size_t(frame) >= times.size())
                return Error::fail("The film's track " + std::to_string(track) + " starts at no frame");
            open[track] = int(runs.size());
            runs.push_back({track, uint32_t(uint64_t(times[size_t(frame)]) * kSoundRate / 1000), {}});
        }
        std::vector<uint8_t> &run = runs[size_t(open[track])].bytes;
        run.insert(run.end(), bytes.begin() + ptrdiff_t(c.at + 12), bytes.begin() + ptrdiff_t(c.at + 12 + size));
    }

    std::vector<int32_t> mix;
    // A track's decoder is made once, as the film opens, so each run goes
    // on from the last run's samples (0x40a938, 0x40bd38).
    std::vector<SoundBytesLast> last(count);
    for (const Run &r : runs) {
        const uint8_t bits = info.tracks[r.track];
        const size_t channels = bits & kFilmTrackStereo ? 2 : 1;
        std::vector<int16_t> samples;
        if (bits & kFilmTrackSoundBytes) {
            samples = decodeSoundBytes(table, r.bytes, int(channels), last[r.track]);
        } else {
            // 16-bit, big-endian.
            samples.resize(r.bytes.size() / 2);
            for (size_t i = 0; i < samples.size(); ++i)
                samples[i] = int16_t(be16(r.bytes, 2 * i));
        }
        const size_t frames = samples.size() / channels;
        if (mix.size() < (r.start + frames) * 2)
            mix.resize((r.start + frames) * 2, 0);
        const double gain = gains[r.track];
        for (size_t i = 0; i < frames; ++i) {
            mix[2 * (r.start + i)] += int32_t(std::lround(samples[i * channels] * gain));
            mix[2 * (r.start + i) + 1] += int32_t(std::lround(samples[i * channels + channels - 1] * gain));
        }
    }
    out.samples.resize(mix.size());
    for (size_t i = 0; i < mix.size(); ++i)
        out.samples[i] = int16_t(std::clamp(mix[i], -32768, 32767));
    return {};
}

Error FilmPlayer::open(const FilmInfo &info, std::vector<uint8_t> bytes) {
    _more = false;
    if (Error e = _decoder.open(info, std::move(bytes)))
        return e;
    bool shown = false;
    if (Error e = _decoder.next(shown))
        return e;
    _decoder.picture(_frame);
    if (!shown)
        return {};
    return _decoder.next(_more);
}

Error FilmPlayer::seek(uint32_t ms) {
    while (_more && _decoder.time() <= ms) {
        _decoder.picture(_frame);
        if (Error e = _decoder.next(_more))
            return e;
    }
    return {};
}

} // namespace reluva::scoobydoo
