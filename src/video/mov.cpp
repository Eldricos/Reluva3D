// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/mov.h"

#include "audio/wav.h"
#include "common/bytes.h"
#include "video/avi.h"

#include <algorithm>
#include <utility>

namespace reluva::mov {

namespace {

using avi::fourcc;
using Bytes = std::span<const uint8_t>;

constexpr size_t kMaxFrames = 1 << 20; // some 10 hours of a movie

// A code as fourcc() gives it: its letters are in the order they're read.
uint32_t codeAt(Bytes b, size_t at) {
    return readLE32(&b[at]);
}

// Calls `each` with the type and contents of every atom in `b`, until it
// returns false.
template<typename Each>
void forAtoms(Bytes b, Each each) {
    while (b.size() >= 8) {
        size_t size = readBE32(b.data());
        if (size == 0) // to the end
            size = b.size();
        if (size < 8 || size > b.size() || !each(codeAt(b, 4), b.subspan(8, size - 8)))
            return;
        b = b.subspan(size);
    }
}

// The contents of the first atom of that type; empty if there's none.
Bytes child(Bytes b, uint32_t type) {
    Bytes found;
    forAtoms(b, [&](uint32_t t, Bytes body) {
        if (t == type)
            found = body;
        return t != type;
    });
    return found;
}

// A table atom's entries, after its version, flags and count: as many as
// there are, of `width` bytes each.
struct Table {
    Bytes entries;
    size_t width;
    size_t count = 0;

    Table(Bytes atom, size_t entryWidth, size_t header = 8) : width(entryWidth) {
        if (atom.size() < header)
            return;
        entries = atom.subspan(header);
        count = std::min<size_t>(readBE32(&atom[header - 4]), entries.size() / width);
    }
    uint32_t at(size_t entry, size_t field) const { return readBE32(&entries[entry * width + field * 4]); }
};

// The first description in a stsd; empty if there's none.
Bytes firstDescription(Bytes stsd) {
    if (stsd.size() < 8 + 16)
        return {};
    const Bytes b = stsd.subspan(8);
    const size_t size = readBE32(b.data());
    return size < 16 || size > b.size() ? Bytes() : b.first(size);
}

video::MoviePalette readPalette(Bytes description, int bits, bool grey) {
    constexpr size_t kTableId = 84;
    constexpr size_t kColors = kTableId + 2 + 8; // after a seed, flags and a count
    if (!grey && description.size() >= kColors && readBE16(&description[kTableId]) == 0) {
        video::MoviePalette palette{};
        const size_t count = std::min<size_t>(readBE16(&description[kColors - 2]) + size_t(1), palette.size());
        for (size_t i = 0; i < count && kColors + i * 8 + 8 <= description.size(); ++i) {
            const uint8_t *entry = &description[kColors + i * 8]; // its number, red, green, blue, 16 bits each
            palette[i] = uint32_t(entry[2] << 16 | entry[4] << 8 | entry[6]);
        }
        return palette;
    }
    return video::macPalette(bits, grey);
}

} // namespace

bool Decoder::load(std::unique_ptr<SeekableReadStream> stream) {
    *this = Decoder();
    if (!stream)
        return false;
    // The movie's atom may be before its data or after.
    std::vector<uint8_t> movie;
    const int64_t end = stream->size();
    for (int64_t at = 0; at + 8 <= end && movie.empty();) {
        uint8_t header[16];
        if (!stream->seek(at) || stream->read(header, 8) != 8)
            return false;
        int64_t size = readBE32(header);
        int64_t headerSize = 8;
        if (size == 1) { // a 64-bit size follows
            if (stream->read(header + 8, 8) != 8 || readBE32(header + 8) != 0)
                return false;
            size = readBE32(header + 12);
            headerSize = 16;
        } else if (size == 0) {
            size = end - at;
        }
        if (size < headerSize)
            return false;
        if (readLE32(header + 4) == fourcc("moov")) {
            movie.resize(size_t(std::min(size, end - at) - headerSize));
            movie.resize(stream->read(movie.data(), uint32_t(movie.size())));
        }
        at += size;
    }
    _stream = std::move(stream);
    bool hasSound = false;
    forAtoms(movie, [&](uint32_t type, Bytes track) {
        if (type != fourcc("trak"))
            return true;
        const Bytes media = child(track, fourcc("mdia"));
        const Bytes handler = child(media, fourcc("hdlr"));
        const Bytes header = child(media, fourcc("mdhd"));
        const Bytes table = child(child(media, fourcc("minf")), fourcc("stbl"));
        const Bytes description = firstDescription(child(table, fourcc("stsd")));
        if (handler.size() < 12 || header.size() < 16 || description.empty())
            return true;
        const uint32_t kind = codeAt(handler, 8);
        if (kind == fourcc("vide") && !_width) {
            readVideo(table, description, std::max(1u, readBE32(&header[12])));
        } else if (kind == fourcc("soun") && !hasSound) {
            hasSound = true;
            readSound(table, description);
        }
        return true;
    });
    if (_width > 0 && _height > 0)
        return true;
    _stream.reset();
    return false;
}

std::vector<Decoder::Chunk> Decoder::readChunks(Bytes table) {
    const Table offsets(child(table, fourcc("stco")), 4);
    const Table runs(child(table, fourcc("stsc")), 12); // the first chunk, from 1; samples in each; description
    std::vector<Chunk> chunks(offsets.count);
    size_t run = 0;
    for (size_t i = 0; i < chunks.size(); ++i) {
        while (run + 1 < runs.count && runs.at(run + 1, 0) <= i + 1)
            ++run;
        chunks[i] = {offsets.at(i, 0), runs.count ? runs.at(run, 1) : 0};
    }
    return chunks;
}

void Decoder::readVideo(Bytes table, Bytes description, double timeScale) {
    if (description.size() < 86)
        return;
    _codec = codeAt(description, 4);
    _width = readBE16(&description[32]);
    _height = readBE16(&description[34]);
    const int depth = readBE16(&description[82]);
    const bool grey = depth > 32;
    const int bits = grey ? depth - 32 : depth;
    _decoder = video::makeQuickTimeDecoder(_codec, _width, _height, bits);
    if (_decoder && bits <= 8)
        _decoder->setPalette(readPalette(description, bits, grey));

    const Bytes sizesAtom = child(table, fourcc("stsz"));
    const uint32_t sameSize = sizesAtom.size() >= 12 ? readBE32(&sizesAtom[4]) : 0;
    const Table sizes(sizesAtom, 4, 12);
    const size_t count = std::min(sameSize ? size_t(readBE32(&sizesAtom[8])) : sizes.count, kMaxFrames);
    const Table times(child(table, fourcc("stts")), 8); // how many samples, and each one's length
    size_t timeRun = 0;
    uint32_t inRun = 0;
    double time = 0;
    for (const Chunk &chunk : readChunks(table)) {
        int64_t offset = chunk.offset;
        for (uint32_t i = 0; i < chunk.samples && _frames.size() < count; ++i) {
            const uint32_t size = sameSize ? sameSize : sizes.at(_frames.size(), 0);
            if (offset + size > _stream->size())
                break;
            _frames.push_back({offset, size, time / timeScale});
            offset += size;
            while (timeRun < times.count && inRun >= times.at(timeRun, 0)) {
                ++timeRun;
                inRun = 0;
            }
            if (timeRun < times.count)
                time += times.at(timeRun, 1);
            ++inRun;
        }
    }
    _end = time / timeScale;
}

void Decoder::readSound(Bytes table, Bytes description) {
    if (description.size() < 36)
        return;
    uint32_t format = codeAt(description, 4);
    const int channels = readBE16(&description[24]);
    const int bits = readBE16(&description[26]);
    const int rate = readBE16(&description[32]); // of 16.16
    if (channels < 1 || channels > 2 || rate == 0)
        return;
    if (format == 0 || format == fourcc("NONE"))
        format = bits == 8 ? fourcc("raw ") : fourcc("twos");
    const bool ima = format == fourcc("ima4");
    const bool law = format == fourcc("ulaw") || format == fourcc("alaw");
    if (!ima && !law && format != fourcc("raw ") && format != fourcc("twos") && format != fourcc("sowt"))
        return;
    if (!ima && !law && bits != 8 && bits != 16)
        return;
    // The tables count samples as if there were no packets, but for a
    // compression ID of -2 (QuickTime 4.1's), when they count packets.
    const size_t samplesPerPacket = readBE16(&description[28]) == 0xfffe ? 1 : audio::kAppleImaFrames;
    const size_t frameBytes = size_t(channels) * (law ? 1 : size_t(bits) / 8);
    std::vector<uint8_t> data;
    for (const Chunk &chunk : readChunks(table)) {
        uint64_t bytes = uint64_t(chunk.samples) * frameBytes;
        if (ima)
            bytes = uint64_t(chunk.samples) / samplesPerPacket * audio::kAppleImaBytes * size_t(channels);
        // Chunks never overlap, so no more than the file in all.
        if (chunk.offset + int64_t(bytes) > _stream->size() || int64_t(data.size() + bytes) > _stream->size() ||
            !_stream->seek(chunk.offset))
            break;
        const size_t old = data.size();
        data.resize(old + size_t(bytes));
        if (_stream->read(data.data() + old, uint32_t(bytes)) != bytes)
            return;
    }
    _sound.rate = rate;
    _sound.channels = channels;
    if (ima) {
        _sound.samples = audio::decodeAppleIma(data, channels);
    } else if (!law && bits == 16) {
        _sound.samples.resize(data.size() / 2);
        for (size_t i = 0; i < _sound.samples.size(); ++i)
            _sound.samples[i] = int16_t(format == fourcc("sowt") ? readLE16(&data[i * 2]) : readBE16(&data[i * 2]));
    } else {
        for (const uint8_t v : data) {
            if (format == fourcc("ulaw"))
                _sound.samples.push_back(audio::decodeMuLaw(v));
            else if (format == fourcc("alaw"))
                _sound.samples.push_back(audio::decodeALaw(v));
            else // from 0 to 255 when "raw ", else signed
                _sound.samples.push_back(int16_t((format == fourcc("raw ") ? v - 128 : int8_t(v)) * 256));
        }
    }
}

double Decoder::frameStart(int index) const {
    if (index < 0)
        return 0;
    return index < frameCount() ? _frames[size_t(index)].start : _end;
}

bool Decoder::readFrame(int index, std::vector<uint8_t> &out) {
    out.clear();
    if (!_stream || index < 0 || index >= frameCount())
        return false;
    const Sample &frame = _frames[size_t(index)];
    out.resize(frame.size);
    return _stream->seek(frame.offset) && _stream->read(out.data(), frame.size) == frame.size;
}

bool Decoder::decodeNextFrame() {
    if (!canDecode() || endOfVideo())
        return false;
    ++_current;
    std::vector<uint8_t> data;
    if (!readFrame(_current, data))
        return false;
    _decoder->decode(data.data(), uint32_t(data.size()));
    return true;
}

const Surface &Decoder::surface() const {
    static const Surface kEmpty;
    return _decoder ? _decoder->surface() : kEmpty;
}

} // namespace reluva::mov
