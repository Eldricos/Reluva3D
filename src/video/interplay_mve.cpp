// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Interplay's movies: see docs/common/video/interplay-mve.md. The address
// is Star Trek: Starfleet Academy's sfa.exe 1.00.

#include "video/interplay_mve.h"

#include "common/bytes.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace reluva::mve {

namespace {

constexpr char kSignature[] = "Interplay MVE File\x1a"; // and its closing NUL
constexpr size_t kSignatureSize = sizeof kSignature;
constexpr int kMaxSide = 4096;
constexpr size_t kPictureHeader = 14; // before a picture's blocks

enum Op {
    kEndOfFilm = 0,
    kEndOfChunk = 1,
    kFrameTime = 2,
    kAudioFormat = 3,
    kVideoBuffers = 5,
    kShowPicture = 7,
    kAudioData = 8,
    kAudioSilence = 9,
    kSetColors = 12,
    kSetPackedColors = 13,
    kCodings = 15,
    kPicture = 17,
};

// What a byte of packed sound adds (0x5b64d0), in 16 bits: the largest
// steps are past them, and wrap.
constexpr std::array<int16_t, 256> kSteps = {
    0,      1,      2,      3,      4,      5,      6,      7,      8,      9,      10,     11,     12,     13,
    14,     15,     16,     17,     18,     19,     20,     21,     22,     23,     24,     25,     26,     27,
    28,     29,     30,     31,     32,     33,     34,     35,     36,     37,     38,     39,     40,     41,
    42,     43,     47,     51,     56,     61,     66,     72,     79,     86,     94,     102,    112,    122,
    133,    145,    158,    173,    189,    206,    225,    245,    267,    292,    318,    348,    379,    414,
    452,    493,    538,    587,    640,    699,    763,    832,    908,    991,    1081,   1180,   1288,   1405,
    1534,   1673,   1826,   1993,   2175,   2373,   2590,   2826,   3084,   3365,   3672,   4008,   4373,   4772,
    5208,   5683,   6202,   6767,   7385,   8059,   8794,   9597,   10472,  11428,  12471,  13609,  14851,  16206,
    17685,  19298,  21060,  22981,  25078,  27367,  29864,  32589,  -29973, -26728, -23186, -19322, -15105, -10503,
    -5481,  -1,     1,      1,      5481,   10503,  15105,  19322,  23186,  26728,  29973,  -32589, -29864, -27367,
    -25078, -22981, -21060, -19298, -17685, -16206, -14851, -13609, -12471, -11428, -10472, -9597,  -8794,  -8059,
    -7385,  -6767,  -6202,  -5683,  -5208,  -4772,  -4373,  -4008,  -3672,  -3365,  -3084,  -2826,  -2590,  -2373,
    -2175,  -1993,  -1826,  -1673,  -1534,  -1405,  -1288,  -1180,  -1081,  -991,   -908,   -832,   -763,   -699,
    -640,   -587,   -538,   -493,   -452,   -414,   -379,   -348,   -318,   -292,   -267,   -245,   -225,   -206,
    -189,   -173,   -158,   -145,   -133,   -122,   -112,   -102,   -94,    -86,    -79,    -72,    -66,    -61,
    -56,    -51,    -47,    -43,    -42,    -41,    -40,    -39,    -38,    -37,    -36,    -35,    -34,    -33,
    -32,    -31,    -30,    -29,    -28,    -27,    -26,    -25,    -24,    -23,    -22,    -21,    -20,    -19,
    -18,    -17,    -16,    -15,    -14,    -13,    -12,    -11,    -10,    -9,     -8,     -7,     -6,     -5,
    -4,     -3,     -2,     -1};

// One picture's blocks, read in order and drawn over the picture before last.
class Blocks {
public:
    Blocks(const uint8_t *data, size_t size, std::vector<uint8_t> &out, const std::vector<uint8_t> &last, int width)
        : _data(data), _size(size), _out(out), _last(last), _width(width) {}

    // False if the data is cut short or a copy is from outside the picture.
    bool draw(int coding, int x, int y) {
        _to = _out.data() + size_t(y) * size_t(_width) + x;
        _x = x;
        _y = y;
        switch (coding) {
        case 0:
            return copy(_last, 0, 0);
        case 1: // as it was in the picture before last, which is there
            return true;
        case 2: // from that picture too, right or down of here
        case 3: // from this one, left or up
        {
            const int code = byte();
            int dx = 8 + code % 7;
            int dy = code / 7;
            if (code >= 56) {
                dx = (code - 56) % 29 - 14;
                dy = 8 + (code - 56) / 29;
            }
            return coding == 2 ? copy(_out, dx, dy) : copy(_out, -dx, -dy);
        }
        case 4: {
            const int code = byte();
            return copy(_last, (code & 15) - 8, (code >> 4) - 8);
        }
        case 5: {
            const int dx = int8_t(byte());
            const int dy = int8_t(byte());
            return copy(_last, dx, dy);
        }
        case 7:
            drawTwoColors();
            break;
        case 8:
            drawTwoColorParts();
            break;
        case 9:
            drawFourColors();
            break;
        case 10:
            drawFourColorParts();
            break;
        case 11:
            drawRaw(1);
            break;
        case 12:
            drawRaw(2);
            break;
        case 13:
            drawRaw(4);
            break;
        case 14:
            fill(0, 0, 8, 8, byte());
            break;
        case 15: { // two colours in a chequerboard
            const uint8_t colors[2] = {byte(), byte()};
            for (int row = 0; row < 8; ++row)
                for (int column = 0; column < 8; ++column)
                    set(column, row, colors[(row + column) & 1]);
            break;
        }
        default:
            return false;
        }
        return !_short;
    }

private:
    uint8_t byte() {
        if (_at < _size)
            return _data[_at++];
        _short = true;
        return 0;
    }
    uint64_t bytes(int count) { // the first lowest
        uint64_t value = 0;
        for (int i = 0; i < count; ++i)
            value |= uint64_t(byte()) << (8 * i);
        return value;
    }

    void set(int column, int row, uint8_t color) { _to[size_t(row) * size_t(_width) + size_t(column)] = color; }
    void fill(int column, int row, int w, int h, uint8_t color) {
        for (int r = 0; r < h; ++r)
            std::memset(_to + size_t(row + r) * size_t(_width) + column, color, size_t(w));
    }

    bool copy(const std::vector<uint8_t> &from, int dx, int dy) {
        const int64_t start = int64_t(_y + dy) * _width + _x + dx;
        if (_short || start < 0 || start + int64_t(7) * _width + 8 > int64_t(from.size()))
            return false;
        for (int row = 0; row < 8; ++row) {
            // By way of a copy: the two can overlap.
            uint8_t line[8];
            std::memcpy(line, from.data() + start + int64_t(row) * _width, 8);
            std::memcpy(_to + size_t(row) * size_t(_width), line, 8);
        }
        return true;
    }

    // An area of cells `cellW` by `cellH` pixels, each the colour its bits number.
    void drawCells(int column, int row, int w, int h, int cellW, int cellH, const uint8_t *colors, int bitsEach) {
        const int cells = (w / cellW) * (h / cellH);
        uint64_t code = 0;
        int held = 0;
        for (int i = 0; i < cells; ++i) {
            if (!held) {
                held = std::min(64, (cells - i) * bitsEach);
                code = bytes(held / 8);
            }
            const int across = w / cellW;
            fill(column + i % across * cellW, row + i / across * cellH, cellW, cellH,
                 colors[code & ((1u << bitsEach) - 1)]);
            code >>= bitsEach;
            held -= bitsEach;
        }
    }

    void drawTwoColors() {
        const uint8_t colors[2] = {byte(), byte()};
        const int cell = colors[0] <= colors[1] ? 1 : 2;
        drawCells(0, 0, 8, 8, cell, cell, colors, 1);
    }

    // Two colours for each quarter, or for each half.
    void drawTwoColorParts() {
        uint8_t colors[2] = {byte(), byte()};
        if (colors[0] <= colors[1]) {
            for (int part = 0; part < 4; ++part) {
                if (part) {
                    colors[0] = byte();
                    colors[1] = byte();
                }
                drawCells(part / 2 * 4, part % 2 * 4, 4, 4, 1, 1, colors, 1);
            }
            return;
        }
        const uint64_t first = bytes(4);
        const uint8_t others[2] = {byte(), byte()};
        const bool beside = others[0] <= others[1];
        const uint64_t second = bytes(4);
        drawHalves(beside, first, second, colors, others, 1);
    }

    // Two halves whose cells have been read, left and right or top and bottom.
    void drawHalves(bool beside, uint64_t first, uint64_t second, const uint8_t *colors, const uint8_t *others,
                    int bitsEach) {
        const int across = beside ? 4 : 8;
        for (int i = 0; i < 32; ++i) {
            const int column = i % across;
            const int row = i / across;
            const unsigned mask = (1u << bitsEach) - 1;
            set(column, row, colors[first >> (i * bitsEach) & mask]);
            set(beside ? column + 4 : column, beside ? row : row + 4, others[second >> (i * bitsEach) & mask]);
        }
    }

    void drawFourColors() {
        const uint8_t colors[4] = {byte(), byte(), byte(), byte()};
        const bool narrow = colors[0] <= colors[1];
        const bool low = colors[2] <= colors[3];
        if (narrow && low)
            drawCells(0, 0, 8, 8, 1, 1, colors, 2);
        else if (narrow)
            drawCells(0, 0, 8, 8, 2, 2, colors, 2);
        else if (low)
            drawCells(0, 0, 8, 8, 2, 1, colors, 2);
        else
            drawCells(0, 0, 8, 8, 1, 2, colors, 2);
    }

    void drawFourColorParts() {
        uint8_t colors[4] = {byte(), byte(), byte(), byte()};
        if (colors[0] <= colors[1]) {
            for (int part = 0; part < 4; ++part) {
                if (part)
                    for (uint8_t &color : colors)
                        color = byte();
                drawCells(part / 2 * 4, part % 2 * 4, 4, 4, 1, 1, colors, 2);
            }
            return;
        }
        const uint64_t first = bytes(8);
        const uint8_t others[4] = {byte(), byte(), byte(), byte()};
        const bool beside = others[0] <= others[1];
        const uint64_t second = bytes(8);
        drawHalves(beside, first, second, colors, others, 2);
    }

    void drawRaw(int cell) {
        for (int row = 0; row < 8; row += cell)
            for (int column = 0; column < 8; column += cell)
                fill(column, row, cell, cell, byte());
    }

    const uint8_t *_data;
    size_t _size;
    size_t _at = 0;
    bool _short = false;
    std::vector<uint8_t> &_out;
    const std::vector<uint8_t> &_last;
    int _width;
    uint8_t *_to = nullptr;
    int _x = 0;
    int _y = 0;
};

// A colour's 6 bits as 8.
uint8_t widen(uint8_t six) {
    return uint8_t((six & 63) << 2 | (six & 63) >> 4);
}

} // namespace

bool isMve(const uint8_t *data, size_t size) {
    return size >= kSignatureSize && std::memcmp(data, kSignature, kSignatureSize) == 0;
}

Error Decoder::open(std::unique_ptr<SeekableReadStream> stream) {
    *this = {};
    _stream = std::move(stream);
    uint8_t header[26]; // the signature, the header's size (26), version 1.0, and a check on it
    if (!_stream || _stream->read(header, sizeof header) != sizeof header || !isMve(header, sizeof header))
        return Error::fail("not an Interplay MVE film");
    _stream->seek(readLE16(header + 20));
    while (!_ended) {
        if (_at + 4 > _chunk.size()) {
            if (!readChunk())
                return Error::fail("an MVE film without a picture");
            continue;
        }
        const int type = _chunk[_at + 2];
        if (type == kPicture || type == kShowPicture)
            break;
        const size_t size = readLE16(&_chunk[_at]);
        if (_at + 4 + size > _chunk.size())
            return Error::fail("an MVE film with an instruction cut short");
        const size_t at = _at + 4;
        _at = at + size;
        if (Error e = runOp(type, _chunk[at - 1], _chunk.data() + at, size))
            return e;
    }
    return _width ? Error::success() : Error::fail("an MVE film without a picture");
}

// The film's next chunk; false at its end.
bool Decoder::readChunk() {
    uint8_t header[4]; // its size and its kind, which its instructions say too
    _chunk.clear();
    _at = 0;
    if (_stream->read(header, 4) != 4) {
        _ended = true;
        return false;
    }
    _chunk.resize(readLE16(header));
    if (_stream->read(_chunk.data(), uint32_t(_chunk.size())) != _chunk.size()) {
        _chunk.clear();
        _ended = true;
        return false;
    }
    return true;
}

Error Decoder::decodeNextFrame() {
    const int before = _frames;
    while (!_ended && _frames == before) {
        if (_at + 4 > _chunk.size()) {
            readChunk();
            continue;
        }
        const size_t size = readLE16(&_chunk[_at]);
        const int type = _chunk[_at + 2];
        const int version = _chunk[_at + 3];
        const size_t at = _at + 4;
        if (at + size > _chunk.size())
            return Error::fail("an MVE film with an instruction cut short");
        _at = at + size;
        if (Error e = runOp(type, version, _chunk.data() + at, size))
            return e;
    }
    return Error::success();
}

Error Decoder::runOp(int type, int version, const uint8_t *data, size_t size) {
    switch (type) {
    case kEndOfFilm:
        _ended = true;
        break;
    case kEndOfChunk:
        _at = _chunk.size();
        break;
    case kFrameTime:
        if (size >= 6)
            _frameMicros = readLE32(data) * readLE16(data + 4);
        break;
    case kAudioFormat:
        return setAudio(data, size, version);
    case kVideoBuffers:
        return setVideoBuffers(data, size, version);
    case kShowPicture:
        if (_current.empty())
            return Error::fail("an MVE film that shows a picture before it has one");
        _shown = _current;
        ++_frames;
        break;
    case kAudioData:
    case kAudioSilence:
        return addAudio(data, size, type == kAudioSilence);
    case kSetColors:
        setColors(data, size);
        break;
    case kSetPackedColors:
        setPackedColors(data, size);
        break;
    case kCodings:
        _codings.assign(data, data + size);
        break;
    case kPicture:
        return decodePicture(data, size);
    default: // the display's mode, starting and stopping the sound, and some not known
        break;
    }
    return Error::success();
}

Error Decoder::setVideoBuffers(const uint8_t *data, size_t size, int version) {
    if (size < 4)
        return Error::fail("an MVE film with an instruction cut short");
    // Later versions add how many buffers there are, then whether the colours are 15-bit.
    if (version >= 2 && size >= 8 && readLE16(data + 6))
        return Error::fail("an MVE film of 15-bit colour, which isn't read");
    const int width = readLE16(data) * 8;
    const int height = readLE16(data + 2) * 8;
    if (!width || !height || width > kMaxSide || height > kMaxSide)
        return Error::fail("an MVE film of an unusable size");
    _width = width;
    _height = height;
    _current.assign(size_t(width) * size_t(height), 0);
    _last = _current;
    return Error::success();
}

Error Decoder::setAudio(const uint8_t *data, size_t size, int version) {
    if (size < 8)
        return Error::fail("an MVE film with an instruction cut short");
    const int flags = readLE16(data + 2);
    _audioStereo = flags & 1;
    _audioBytes = !(flags & 2);
    _audioPacked = version >= 1 && (flags & 4);
    _audioRate = readLE16(data + 4);
    if (_audioPacked && _audioBytes)
        return Error::fail("an MVE film with packed 8-bit sound, which isn't read");
    return Error::success();
}

// Sound data: its number, the languages it's for (a bit each), how many
// bytes it is unpacked, then the data. The first language is heard.
Error Decoder::addAudio(const uint8_t *data, size_t size, bool silence) {
    if (size < 6)
        return Error::fail("an MVE film with an instruction cut short");
    if (!(readLE16(data + 2) & 1) || !_audioRate)
        return Error::success();
    const size_t samples = size_t(readLE16(data + 4)) / (_audioBytes ? 1 : 2);
    if (silence) {
        _audio.resize(_audio.size() + samples);
        return Error::success();
    }
    const uint8_t *p = data + 6;
    const size_t channels = _audioStereo ? 2 : 1;
    const size_t need = _audioPacked ? samples + channels : _audioBytes ? samples : samples * 2;
    if (size - 6 < need || (_audioPacked && samples < channels))
        return Error::fail("an MVE film with sound cut short");
    if (_audioPacked) {
        // A sample for each channel, then a byte for each that follows.
        uint16_t last[2] = {};
        for (size_t c = 0; c < channels; ++c, p += 2) {
            last[c] = readLE16(p);
            _audio.push_back(int16_t(last[c]));
        }
        for (size_t i = channels; i < samples; ++i) {
            uint16_t &value = last[i % channels];
            value = uint16_t(value + kSteps[*p++]); // wrapping, as the program does (0x55faac)
            _audio.push_back(int16_t(value));
        }
        return Error::success();
    }
    for (size_t i = 0; i < samples; ++i)
        _audio.push_back(_audioBytes ? int16_t((p[i] - 128) * 256) : int16_t(readLE16(p + i * 2)));
    return Error::success();
}

void Decoder::setColors(const uint8_t *data, size_t size) {
    if (size < 4)
        return;
    const size_t first = readLE16(data);
    const size_t count = std::min<size_t>(readLE16(data + 2), (size - 4) / 3);
    for (size_t i = 0; i < count * 3 && first * 3 + i < sizeof _palette; ++i)
        _palette[first * 3 + i] = widen(data[4 + i]);
}

// For each 8 colours a byte whose bits say which follow.
void Decoder::setPackedColors(const uint8_t *data, size_t size) {
    size_t at = 0;
    for (size_t group = 0; group < 32 && at < size; ++group) {
        const int mask = data[at++];
        for (size_t i = 0; i < 8; ++i) {
            if (!(mask >> i & 1))
                continue;
            if (at + 3 > size)
                return;
            for (size_t c = 0; c < 3; ++c)
                _palette[(group * 8 + i) * 3 + c] = widen(data[at++]);
        }
    }
}

Error Decoder::decodePicture(const uint8_t *data, size_t size) {
    if (size < kPictureHeader || _current.empty())
        return Error::fail("an MVE film with a picture that can't be read");
    // The header: this picture's number and the last's, then where the
    // blocks go and how many there are each way, and flags.
    const int left = readLE16(data + 4);
    const int top = readLE16(data + 6);
    const int across = readLE16(data + 8);
    const int down = readLE16(data + 10);
    if (left + across > _width / 8 || top + down > _height / 8 || _codings.size() * 2 < size_t(across) * size_t(down))
        return Error::fail("an MVE film with a picture that can't be read");
    if (readLE16(data + 12) & 1)
        std::swap(_current, _last);
    Blocks blocks(data + kPictureHeader, size - kPictureHeader, _current, _last, _width);
    for (int i = 0; i < across * down; ++i) {
        const int coding = _codings[size_t(i / 2)] >> (i % 2 * 4) & 15;
        if (!blocks.draw(coding, (left + i % across) * 8, (top + i / across) * 8))
            return Error::fail("an MVE film with a picture that can't be read");
    }
    return Error::success();
}

void Decoder::toSurface(Surface &out) const {
    out.create(_width, _height, PixelFormat::kRGBA32);
    for (size_t i = 0; i < _shown.size(); ++i) {
        const uint8_t *color = _palette + size_t(_shown[i]) * 3;
        uint8_t *p = out.pixels.data() + i * 4;
        std::copy_n(color, 3, p);
        p[3] = 255;
    }
}

std::vector<int16_t> Decoder::takeAudio() {
    std::vector<int16_t> audio;
    audio.swap(_audio);
    return audio;
}

} // namespace reluva::mve
