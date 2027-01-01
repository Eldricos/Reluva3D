// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The layout is Microsoft's AVI RIFF file reference: hdrl with avih and a
// strl of strh and strf for each stream, movi with the streams' chunks,
// then idx1.

#include "video/avi_writer.h"

#include "video/avi.h"

#include <algorithm>

namespace reluva::avi {

namespace {

constexpr uint32_t kHasIndex = 0x10;     // AVIF_HASINDEX
constexpr uint32_t kInterleaved = 0x100; // AVIF_ISINTERLEAVED
constexpr uint32_t kKeyframe = 0x10;     // AVIIF_KEYFRAME

} // namespace

Writer::~Writer() {
    if (isOpen())
        close();
}

void Writer::put32(uint32_t value) {
    const char bytes[4] = {char(value), char(value >> 8), char(value >> 16), char(value >> 24)};
    _out.write(bytes, 4);
    _size += 4;
}

void Writer::put16(uint16_t value) {
    const char bytes[2] = {char(value), char(value >> 8)};
    _out.write(bytes, 2);
    _size += 2;
}

void Writer::patch32(uint64_t at, uint32_t value) {
    _out.seekp(std::streamoff(at));
    const char bytes[4] = {char(value), char(value >> 8), char(value >> 16), char(value >> 24)};
    _out.write(bytes, 4);
    _out.seekp(0, std::ios::end);
}

Error Writer::open(const std::filesystem::path &path, const Format &format) {
    if (isOpen())
        return Error::fail("A recording is already open");
    if (format.width <= 0 || format.height <= 0 || format.fps == 0 || format.audioChannels < 0)
        return Error::fail("A recording needs a picture size and a rate");
    _out.open(path, std::ios::binary | std::ios::trunc);
    if (!_out)
        return Error::fail("Cannot create " + path.string());
    _path = path;
    _format = format;
    _index.clear();
    _size = 0;
    _frames = 0;
    _audioFrames = 0;
    _largest = 0;
    _failed = false;
    const bool sound = format.audioChannels > 0;
    const auto blockAlign = uint16_t(format.audioChannels * 2);
    const uint32_t frameBytes =
        format.codec == Codec::kUncompressed ? uint32_t((format.width * 3 + 3) & ~3) * uint32_t(format.height) : 0;

    put32(fourcc("RIFF"));
    _riffSizeAt = _size;
    put32(0);
    put32(fourcc("AVI "));
    put32(fourcc("LIST"));
    const uint32_t strlVideo = 4 + 8 + 56 + 8 + 40;
    const uint32_t strlAudio = 4 + 8 + 56 + 8 + 18;
    put32(4 + 8 + 56 + 8 + strlVideo + (sound ? 8 + strlAudio : 0));
    put32(fourcc("hdrl"));
    put32(fourcc("avih"));
    put32(56);
    put32(1000000 / format.fps);
    put32(frameBytes * format.fps + uint32_t(format.audioRate) * blockAlign);
    put32(0);
    put32(kHasIndex | kInterleaved);
    _totalFramesAt = _size;
    put32(0);
    put32(0);
    put32(sound ? 2 : 1);
    put32(std::max<uint32_t>(frameBytes, 1u << 16));
    put32(uint32_t(format.width));
    put32(uint32_t(format.height));
    for (int i = 0; i < 4; ++i)
        put32(0);

    put32(fourcc("LIST"));
    put32(strlVideo);
    put32(fourcc("strl"));
    put32(fourcc("strh"));
    put32(56);
    put32(fourcc("vids"));
    put32(format.codec == Codec::kMjpeg ? fourcc("MJPG") : fourcc("DIB "));
    put32(0);
    put16(0);
    put16(0);
    put32(0);
    put32(1);
    put32(format.fps);
    put32(0);
    _videoLengthAt = _size;
    put32(0);
    _videoBufferAt = _size;
    put32(frameBytes);
    put32(0xffffffffu); // quality: the default
    put32(0);
    put16(0);
    put16(0);
    put16(uint16_t(format.width));
    put16(uint16_t(format.height));
    put32(fourcc("strf"));
    put32(40); // BITMAPINFOHEADER
    put32(40);
    put32(uint32_t(format.width));
    put32(uint32_t(format.height)); // positive: bottom row first
    put16(1);
    put16(24);
    put32(format.codec == Codec::kMjpeg ? fourcc("MJPG") : 0);
    put32(frameBytes ? frameBytes : uint32_t(format.width * format.height * 3));
    put32(0);
    put32(0);
    put32(0);
    put32(0);

    if (sound) {
        put32(fourcc("LIST"));
        put32(strlAudio);
        put32(fourcc("strl"));
        put32(fourcc("strh"));
        put32(56);
        put32(fourcc("auds"));
        put32(0);
        put32(0);
        put16(0);
        put16(0);
        put32(0);
        put32(blockAlign); // a unit of time is one sound frame
        put32(uint32_t(format.audioRate) * blockAlign);
        put32(0);
        _audioLengthAt = _size;
        put32(0);
        put32(uint32_t(format.audioRate) * blockAlign / 4);
        put32(0xffffffffu);
        put32(blockAlign);
        for (int i = 0; i < 4; ++i)
            put16(0);
        put32(fourcc("strf"));
        put32(18); // WAVEFORMATEX, PCM
        put16(1);
        put16(uint16_t(format.audioChannels));
        put32(uint32_t(format.audioRate));
        put32(uint32_t(format.audioRate) * blockAlign);
        put16(blockAlign);
        put16(16);
        put16(0);
    }

    put32(fourcc("LIST"));
    _moviSizeAt = _size;
    put32(0);
    _moviAt = _size;
    put32(fourcc("movi"));
    return _out ? Error::success() : Error::fail("Cannot write " + path.string());
}

Error Writer::chunk(uint32_t id, const uint8_t *data, size_t size, bool keyframe) {
    if (!isOpen() || _failed)
        return Error::fail("The recording isn't open");
    if (size > 0x7fffffffu)
        return Error::fail("A recording's chunk is too large");
    _index.push_back(Entry{id, keyframe ? kKeyframe : 0, uint32_t(_size - _moviAt), uint32_t(size)});
    put32(id);
    put32(uint32_t(size));
    if (size)
        _out.write(reinterpret_cast<const char *>(data), std::streamsize(size));
    _size += size;
    if (size & 1) {
        _out.put(0);
        ++_size;
    }
    if (!_out) {
        _failed = true;
        return Error::fail("Cannot write " + _path.string());
    }
    return Error::success();
}

Error Writer::video(const std::vector<uint8_t> &data) {
    const uint32_t id = _format.codec == Codec::kMjpeg ? fourcc("00dc") : fourcc("00db");
    if (Error err = chunk(id, data.data(), data.size(), !data.empty()))
        return err;
    ++_frames;
    _largest = std::max(_largest, uint32_t(data.size()));
    return Error::success();
}

Error Writer::audio(const int16_t *samples, size_t frames) {
    if (_format.audioChannels <= 0 || !frames)
        return Error::success();
    const size_t count = frames * size_t(_format.audioChannels);
    std::vector<uint8_t> bytes(count * 2);
    for (size_t i = 0; i < count; ++i) {
        bytes[i * 2] = uint8_t(samples[i]);
        bytes[i * 2 + 1] = uint8_t(uint16_t(samples[i]) >> 8);
    }
    if (Error err = chunk(fourcc("01wb"), bytes.data(), bytes.size(), true))
        return err;
    _audioFrames += frames;
    return Error::success();
}

Error Writer::close() {
    if (!isOpen())
        return Error::success();
    const uint64_t moviEnd = _size;
    put32(fourcc("idx1"));
    put32(uint32_t(_index.size() * 16));
    for (const Entry &e : _index) {
        put32(e.id);
        put32(e.flags);
        put32(e.offset);
        put32(e.size);
    }
    patch32(_riffSizeAt, uint32_t(_size - 8));
    patch32(_moviSizeAt, uint32_t(moviEnd - _moviAt));
    patch32(_totalFramesAt, _frames);
    patch32(_videoLengthAt, _frames);
    if (_largest > 0)
        patch32(_videoBufferAt, _largest);
    if (_format.audioChannels > 0)
        patch32(_audioLengthAt, uint32_t(_audioFrames));
    _out.close();
    const bool ok = !_failed && !_out.fail();
    _index.clear();
    return ok ? Error::success() : Error::fail("Cannot finish " + _path.string());
}

std::vector<uint8_t> Writer::frameData(const image::Image &picture, Codec codec, int quality) {
    if (codec == Codec::kMjpeg)
        return image::encodeJpeg(picture, quality);
    const size_t row = size_t((picture.w * 3 + 3) & ~3);
    std::vector<uint8_t> out(row * size_t(picture.h));
    for (int y = 0; y < picture.h; ++y) {
        uint8_t *dst = out.data() + row * size_t(picture.h - 1 - y);
        for (int x = 0; x < picture.w; ++x) {
            const uint8_t *p = picture.pixel(x, y);
            dst[x * 3] = p[2];
            dst[x * 3 + 1] = p[1];
            dst[x * 3 + 2] = p[0];
        }
    }
    return out;
}

} // namespace reluva::avi
