// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "video/avi.h"

#include "audio/wav.h"
#include "common/bytes.h"

#include <algorithm>
#include <cstdlib>

namespace reluva::avi {

bool Decoder::load(std::unique_ptr<SeekableReadStream> stream) {
    _stream = std::move(stream);
    _decoder.reset();
    _frames.clear();
    _audio.clear();
    _width = _height = 0;
    _frameMicros = 41666;
    _videoCodec = _compression = 0;
    _bits = 0;
    _topDown = false;
    _palette.fill(0);
    _masks.fill(0);
    _paletteChanges.clear();
    _streams = 0;
    _videoStream = _audioStream = -1;
    _audioFormat.clear();
    _audioRate = _audioChannels = _audioBits = 0;
    _current = -1;
    if (!_stream || _stream->readUint32LE() != fourcc("RIFF")) {
        _stream.reset();
        return false;
    }
    const uint32_t size = _stream->readUint32LE();
    if (_stream->readUint32LE() != fourcc("AVI ")) {
        _stream.reset();
        return false;
    }
    const uint32_t end = uint32_t(std::min<int64_t>(int64_t(size) + 8, _stream->size()));
    if (!readList(end, 0) || _videoStream < 0 || _width <= 0 || _height <= 0) {
        _stream.reset();
        return false;
    }
    decodeAudio();
    // The header's code is what the frames are; some writers name it only as
    // the stream's handler.
    for (const uint32_t codec : {_compression ? _compression : _videoCodec, _compression ? _videoCodec : _compression})
        if (!_decoder)
            _decoder = video::makeWindowsDecoder(codec, _width, _height, _bits, _topDown);
    if (_decoder)
        _decoder->setPalette(_palette);
    return true;
}

void Decoder::decodeAudio() {
    if (_audio.empty() || (!_audioFormat.empty() && readLE16(_audioFormat.data()) == audio::kWavePCM))
        return;
    audio::WavFormat format;
    audio::Sound sound;
    if (audio::readWavFormat(_audioFormat, format) || audio::decodeWavData(format, _audio, 0, sound)) {
        _audio.clear();
        return;
    }
    _audioBits = 16;
    _audio.resize(sound.samples.size() * 2);
    for (size_t i = 0; i < sound.samples.size(); ++i)
        writeLE16(&_audio[i * 2], uint16_t(sound.samples[i]));
}

int Decoder::audioTag() const {
    return _audioFormat.size() >= 2 ? readLE16(_audioFormat.data()) : 0;
}

void Decoder::readVideoFormat(uint32_t start, uint32_t size) {
    _stream->readUint32LE(); // biSize
    _width = int32_t(_stream->readUint32LE());
    const auto height = int32_t(_stream->readUint32LE());
    _topDown = height < 0;
    _height = height == INT32_MIN ? 0 : std::abs(height);
    if (size >= 20) {
        _stream->readUint16LE(); // planes
        _bits = _stream->readUint16LE();
        _compression = _stream->readUint32LE();
    }
    if (size >= 52 && _compression == video::kBitFields) {
        _stream->seek(start + 40);
        for (uint32_t &mask : _masks)
            mask = _stream->readUint32LE();
    }
    // The palette follows the 40-byte header, as blue, green, red and a byte
    // unused.
    if (size < 44 || _bits > 8 || _bits < 1)
        return;
    const uint32_t most = 1u << _bits;
    _stream->seek(start + 32);
    uint32_t used = _stream->readUint32LE();
    if (!used || used > most)
        used = most;
    used = std::min(used, (size - 40) / 4);
    _stream->seek(start + 40);
    for (uint32_t i = 0; i < used; ++i)
        _palette[i] = _stream->readUint32LE() & 0xffffff;
}

void Decoder::readPaletteChange(uint32_t size) {
    uint8_t header[4];
    if (size < 4 || _stream->read(header, 4) != 4)
        return;
    PaletteChange change;
    change.frame = frameCount();
    change.first = header[0];
    const uint32_t stored = header[1] ? header[1] : 256;
    const uint32_t count = std::min({stored, uint32_t(256 - change.first), (size - 4) / 4});
    for (uint32_t i = 0; i < count; ++i) {
        uint8_t entry[4] = {}; // red, green, blue, flags
        _stream->read(entry, 4);
        change.colors.push_back(uint32_t(entry[0] << 16 | entry[1] << 8 | entry[2]));
    }
    _paletteChanges.push_back(std::move(change));
}

bool Decoder::readList(uint32_t end, int depth) {
    if (depth > 8)
        return false;
    int streamType = -1; // within a strl list: 0 video, 1 audio
    while (uint32_t(_stream->pos()) + 8 <= end) {
        const uint32_t id = _stream->readUint32LE();
        const uint32_t size = _stream->readUint32LE();
        const uint32_t start = uint32_t(_stream->pos());
        const uint32_t next = start + size + (size & 1);
        if (_stream->err() || start + size > end)
            break;

        if (id == fourcc("LIST")) {
            const uint32_t type = _stream->readUint32LE();
            if (type == fourcc("strl"))
                ++_streams;
            if (!readList(start + size, depth + 1))
                return false;
        } else if (id == fourcc("avih")) {
            _frameMicros = _stream->readUint32LE();
            if (!_frameMicros)
                _frameMicros = 41666;
        } else if (id == fourcc("strh")) {
            const uint32_t type = _stream->readUint32LE();
            const uint32_t handler = _stream->readUint32LE();
            if (type == fourcc("vids") && _videoStream < 0) {
                _videoStream = _streams - 1;
                _videoCodec = handler;
                streamType = 0;
            } else if (type == fourcc("auds") && _audioStream < 0) {
                _audioStream = _streams - 1;
                streamType = 1;
            } else {
                streamType = -1;
            }
        } else if (id == fourcc("strf")) {
            if (streamType == 0 && size >= 12) {
                readVideoFormat(start, size);
            } else if (streamType == 1 && size >= 16) {
                // No format read is longer than Microsoft ADPCM's, with its table.
                _audioFormat.resize(std::min<uint32_t>(size, 4096));
                if (_stream->read(_audioFormat.data(), uint32_t(_audioFormat.size())) == _audioFormat.size()) {
                    _audioChannels = readLE16(&_audioFormat[2]);
                    _audioRate = int(readLE32(&_audioFormat[4]));
                    _audioBits = readLE16(&_audioFormat[14]);
                }
            }
        } else if ((id >> 16) == fourcc("..dc") >> 16 || (id >> 16) == fourcc("..db") >> 16 ||
                   (id >> 16) == fourcc("..id") >> 16 || (id >> 16) == fourcc("..wb") >> 16 ||
                   (id >> 16) == fourcc("..pc") >> 16) {
            // "nndc"/"nndb" video (some games' inter frames are "nnid"),
            // "nnwb" sound, "nnpc" a palette change; nn is the stream's number.
            const int number = (int(id & 0xFF) - '0') * 10 + (int((id >> 8) & 0xFF) - '0');
            if ((id >> 16) == fourcc("..wb") >> 16) {
                if (number == _audioStream && size) {
                    const size_t old = _audio.size();
                    _audio.resize(old + size);
                    _audio.resize(old + _stream->read(&_audio[old], size));
                }
            } else if (number == _videoStream && (id >> 16) == fourcc("..pc") >> 16) {
                readPaletteChange(size);
            } else if (number == _videoStream) {
                _frames.push_back({start, size});
            }
        }
        _stream->seek(next);
    }
    return true;
}

bool Decoder::readFrame(int index, std::vector<uint8_t> &out) {
    out.clear();
    if (!_stream || index < 0 || index >= frameCount())
        return false;
    const Chunk &chunk = _frames[size_t(index)];
    out.resize(chunk.size);
    if (!chunk.size)
        return true;
    return _stream->seek(chunk.offset) && _stream->read(out.data(), chunk.size) == chunk.size;
}

bool Decoder::decodeNextFrame() {
    if (!canDecode() || endOfVideo())
        return false;
    ++_current;
    std::vector<uint8_t> data;
    if (!readFrame(_current, data))
        return false;
    if (const auto palette = newPalette(_current))
        _decoder->setPalette(*palette);
    _decoder->decode(data.data(), uint32_t(data.size()));
    return true;
}

video::FrameFormat Decoder::frameFormat() const {
    video::FrameFormat f;
    f.handler = _videoCodec;
    f.compression = _compression;
    f.width = _width;
    f.height = _height;
    f.topDown = _topDown;
    f.bits = _bits;
    f.palette = _palette;
    f.masks = _masks;
    return f;
}

std::optional<video::MoviePalette> Decoder::newPalette(int frame) const {
    if (std::none_of(_paletteChanges.begin(), _paletteChanges.end(),
                     [&](const PaletteChange &change) { return change.frame == frame; }))
        return std::nullopt;
    video::MoviePalette palette = _palette;
    for (const PaletteChange &change : _paletteChanges)
        if (change.frame <= frame)
            std::copy(change.colors.begin(), change.colors.end(), palette.begin() + change.first);
    return palette;
}

const Surface &Decoder::surface() const {
    static const Surface kEmpty;
    return _decoder ? _decoder->surface() : kEmpty;
}

} // namespace reluva::avi
