// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "audio/imuse.h"

#include "audio/vima.h"

#include <algorithm>
#include <string>

namespace reluva::audio {

namespace {

uint32_t be16(const uint8_t *p) {
    return uint32_t(p[0]) << 8 | p[1];
}
uint32_t be32(const uint8_t *p) {
    return be16(p) << 16 | be16(p + 2);
}
constexpr uint32_t tag(const char (&t)[5]) {
    return uint32_t(uint8_t(t[0])) << 24 | uint32_t(uint8_t(t[1])) << 16 | uint32_t(uint8_t(t[2])) << 8 | uint8_t(t[3]);
}

constexpr size_t kEntrySize = 9;           // of a block, in the packed file's list
constexpr size_t kLargestBlock = 1u << 20; // the games' unpack to 8192 bytes

} // namespace

Error ImuseMusic::load(std::vector<uint8_t> data) {
    *this = ImuseMusic();
    _data = std::move(data);
    if (_data.size() < 8 || be32(_data.data()) != tag("MCMP"))
        return Error::fail("not packed iMUSE music");
    // The blocks' list, then the names of the ways they're packed, which
    // the blocks give by number.
    const size_t count = be16(_data.data() + 4);
    const size_t namesAt = 6 + count * kEntrySize;
    if (namesAt + 2 > _data.size())
        return Error::fail("its list of blocks is cut short");
    size_t at = namesAt + 2 + be16(_data.data() + namesAt);
    if (at > _data.size())
        return Error::fail("its list of blocks is cut short");
    std::vector<std::string> names;
    for (size_t p = namesAt + 2; p < at; ++p) {
        names.emplace_back();
        for (; p < at && _data[p]; ++p)
            names.back() += char(_data[p]);
    }

    // The first block is the music's header, with its map; the rest its samples.
    for (size_t i = 0; i < count; ++i) {
        const uint8_t *entry = _data.data() + 6 + i * kEntrySize;
        const uint32_t unpacked = be32(entry + 1);
        const uint32_t size = be32(entry + 5);
        if (size > _data.size() - at || unpacked > kLargestBlock)
            return Error::fail("a block goes past its end");
        const std::string way = entry[0] < names.size() ? names[entry[0]] : "";
        if (way != "VIMA" && (way != "NULL" || size != unpacked))
            return Error::fail("a block is packed in a way that isn't read");
        if (i == 0) {
            if (way != "NULL")
                return Error::fail("its header is packed");
            if (Error err = readMap(_data.data() + at, size))
                return err;
        } else {
            const size_t frames = unpacked / 2 / size_t(_channels);
            _blocks.push_back({_frames, frames, at, size, way == "VIMA"});
            _frames += frames;
        }
        at += size;
    }
    return _frames ? Error::success() : Error::fail("has no samples");
}

Error ImuseMusic::readMap(const uint8_t *map, size_t size) {
    if (size < 24 || be32(map) != tag("iMUS") || be32(map + 8) != tag("MAP "))
        return Error::fail("has no map");
    _dataStart = size;
    const size_t end = 16 + size_t(be32(map + 12));
    if (end > size)
        return Error::fail("its map is cut short");
    size_t at = 16;
    for (size_t next = 0; at + 8 <= end; at = next) {
        const uint8_t *p = map + at + 8;
        const size_t length = be32(map + at + 4);
        next = at + 8 + length;
        if (next > end)
            return Error::fail("its map is cut short");
        const auto frame = [&](const uint8_t *place) {
            const size_t byte = be32(place);
            return byte > _dataStart ? (byte - _dataStart) / 2 / size_t(_channels) : 0;
        };
        switch (be32(map + at)) {
        case tag("FRMT"):
            if (length < 20 || be32(p + 8) != 16 || be32(p + 12) == 0 || be32(p + 12) > 192000 || be32(p + 16) < 1 ||
                be32(p + 16) > 2)
                return Error::fail("its samples are of a kind that isn't read");
            _rate = int(be32(p + 12));
            _channels = int(be32(p + 16));
            break;
        case tag("REGN"):
            if (length < 8 || !_channels)
                return Error::fail("a region is damaged");
            _regions.push_back({frame(p), be32(p + 4) / 2 / size_t(_channels)});
            break;
        case tag("JUMP"):
            if (length < 16 || !_channels)
                return Error::fail("a jump is damaged");
            _jumps.push_back({frame(p), frame(p + 4), be32(p + 8), be32(p + 12)});
            break;
        default: // STOP: the end; TEXT and SYNC, for the player's program
            break;
        }
    }
    return _channels ? Error::success() : Error::fail("its map doesn't say what its samples are");
}

size_t ImuseMusic::blockOf(size_t frame, size_t &first) const {
    const auto after = std::upper_bound(_blocks.begin(), _blocks.end(), frame,
                                        [](size_t f, const Block &b) { return f < b.firstFrame; });
    const size_t index = size_t(after - _blocks.begin()) - 1;
    first = _blocks[index].firstFrame;
    return index;
}

Error ImuseMusic::block(size_t index, std::vector<int16_t> &out) const {
    out.clear();
    const Block &b = _blocks[index];
    const uint8_t *p = _data.data() + b.offset;
    if (b.packed) {
        int channels = 0;
        const Error err = decodeVima({p, b.size}, b.frames, out, channels);
        return !err && channels != _channels ? Error::fail("a block has other channels than it says") : err;
    }
    // As they're played, unlike the numbers around them: the low byte first.
    for (size_t i = 0; i < b.frames * size_t(_channels); ++i)
        out.push_back(int16_t(p[i * 2] | p[i * 2 + 1] << 8));
    return Error::success();
}

int16_t ImuseStream::Reader::at(const ImuseMusic &music, int channel) {
    if (frame >= music.frames())
        return 0;
    if (block == SIZE_MAX || frame < firstFrame || (frame - firstFrame) * size_t(music.channels()) >= samples.size()) {
        const size_t wanted = music.blockOf(frame, firstFrame);
        // A damaged block stays as far as it was unpacked, and isn't tried at every sample.
        if (wanted != block && music.block(wanted, samples))
            samples.resize(1u << 16);
        block = wanted;
    }
    const size_t i = (frame - firstFrame) * size_t(music.channels()) + size_t(channel);
    return i < samples.size() ? samples[i] : int16_t(0);
}

void ImuseStream::setHook(uint32_t hook) {
    const std::lock_guard lock(_mutex);
    _hook = hook;
}

size_t ImuseStream::position() const {
    const std::lock_guard lock(_mutex);
    return _reader.frame;
}

void ImuseStream::moveTo(size_t frame) {
    const std::lock_guard lock(_mutex);
    _reader.frame = std::min(frame, _music->frames());
    _fadeLeft = 0;
}

bool ImuseStream::ended() const {
    const std::lock_guard lock(_mutex);
    return _reader.frame >= _music->frames();
}

void ImuseStream::jump() {
    for (const ImuseMusic::Jump &j : _music->jumps()) {
        if (j.at != _reader.frame)
            continue;
        // A jump of 0 is taken unless it's told to play on, any other only
        // when it's asked for (focom.exe 0x6b4cc0).
        const bool told = _hook == (j.hook ? j.hook : kPlayOn);
        if (told)
            _hook = 0;
        if (told != (j.hook != 0) || j.to >= _music->frames())
            continue;
        // What it leaves behind goes on for as long as the map says, or as
        // there's any left (0x6b1327).
        _fadeLength = std::min(size_t(uint64_t(j.fadeMillis) * uint64_t(_music->rate()) / 1000),
                               _music->frames() - _reader.frame);
        _fadeLeft = _fadeLength;
        _fading = _reader;
        _reader.frame = j.to;
        return;
    }
}

int ImuseStream::read(int16_t *out, int samples) {
    const std::lock_guard lock(_mutex);
    const int channels = _music->channels();
    int written = 0;
    while (written + channels <= samples && _reader.frame < _music->frames()) {
        for (int c = 0; c < channels; ++c) {
            int value = _reader.at(*_music, c);
            if (_fadeLeft) {
                const int64_t old = _fading.at(*_music, c);
                value = int((old * int64_t(_fadeLeft) + int64_t(value) * int64_t(_fadeLength - _fadeLeft)) /
                            int64_t(_fadeLength));
            }
            out[written++] = int16_t(value);
        }
        ++_reader.frame;
        if (_fadeLeft) {
            --_fadeLeft;
            ++_fading.frame;
        }
        jump();
    }
    return written;
}

} // namespace reluva::audio
