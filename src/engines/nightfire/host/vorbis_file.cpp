// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// vorbisfile.dll's calls, natively: which the game makes, and what of the
// DLL's structures it reads, in docs/engines/nightfire/systems/hosting.md
// (The music). The calls' meanings are those of libvorbisfile's public
// documentation; the structures' places are where AudioFilterogg.dll's
// code reads them.

#include "engines/nightfire/host/vorbis_file.h"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

namespace reluva::nightfire {

namespace {

using x86::Cpu;

constexpr char kDll[] = "vorbisfile.dll";
// libvorbisfile's errors, as its documentation gives them.
constexpr uint32_t kRead = uint32_t(-128);      // OV_EREAD
constexpr uint32_t kFault = uint32_t(-129);     // OV_EFAULT
constexpr uint32_t kInvalid = uint32_t(-131);   // OV_EINVAL
constexpr uint32_t kNotVorbis = uint32_t(-132); // OV_ENOTVORBIS
// Where AudioFilterogg.dll reads the stream's vorbis_info pointer, in the
// OggVorbis_File it gives ov_open_callbacks; and in that, the channels,
// the rate and the nominal bitrate, at 4, 8 and 16 of its 32 bytes.
constexpr uint32_t kInfoAt = 0x48;
constexpr uint32_t kInfoSize = 32;
constexpr uint32_t kChunk = 64 * 1024; // each read of the stream through the program's callback
constexpr size_t kMostBytes = 64u << 20;
// Streams kept: AudioFilterogg.dll never clears one (it imports no
// ov_clear), so a stream opened at the same address replaces the one
// there, and beyond these the least used goes. The game plays one or two.
constexpr size_t kMostStreams = 8;

uint32_t le32(const std::vector<uint8_t> &d, size_t at) {
    return at + 4 <= d.size()
               ? uint32_t(d[at]) | uint32_t(d[at + 1]) << 8 | uint32_t(d[at + 2]) << 16 | uint32_t(d[at + 3]) << 24
               : 0;
}

// The identification header's bitrates (the Vorbis I specification, 4.2.2),
// which stb_vorbis doesn't keep: upper, nominal and lower, from the first
// page's first packet.
std::array<uint32_t, 3> bitrates(const std::vector<uint8_t> &d) {
    if (d.size() < 27 || std::memcmp(d.data(), "OggS", 4) != 0)
        return {};
    const size_t packet = 27 + size_t(d[26]);
    if (packet + 30 > d.size() || d[packet] != 1 || std::memcmp(&d[packet + 1], "vorbis", 6) != 0)
        return {};
    return {le32(d, packet + 16), le32(d, packet + 20), le32(d, packet + 24)};
}

} // namespace

void VorbisFile::provide(x86::Win32Process &process) {
    _process = &process;
    process.provideCdecl(kDll, "ov_open_callbacks", [this](Cpu &c) { return open(c); });
    process.provideCdecl(kDll, "ov_read", [this](Cpu &c) { return read(c); });
    process.provideCdecl(kDll, "ov_raw_seek", [this](Cpu &c) { return rawSeek(c); });
}

void VorbisFile::drop(std::map<uint32_t, Stream>::iterator stream) {
    if (stream->second.info)
        _process->memory().free(stream->second.info);
    _streams.erase(stream);
}

// ov_open_callbacks(datasource, vf, initial, ibytes, callbacks): the whole
// stream read through the program's read callback (read_func(ptr, size,
// nmemb, datasource), the first of the four), the bytes it gives first
// before them; 0, or an error.
uint32_t VorbisFile::open(Cpu &cpu) {
    const uint32_t source = cpu.arg(0);
    const uint32_t vf = cpu.arg(1);
    const uint32_t initial = cpu.arg(2);
    const uint32_t initialBytes = cpu.arg(3);
    const uint32_t readFn = cpu.arg(4);
    if (auto it = _streams.find(vf); it != _streams.end())
        drop(it);
    if (!cpu.valid(vf, kInfoAt + 4) || (initialBytes && !cpu.valid(initial, initialBytes))) {
        ++_counts.refused;
        return kFault;
    }
    std::vector<uint8_t> data(cpu.bytes() + initial, cpu.bytes() + initial + (initialBytes ? initialBytes : 0));
    if (!_scratch)
        _scratch = _process->memory().alloc(kChunk);
    while (_scratch) {
        uint32_t got = 0;
        if (cpu.call(readFn, {_scratch, 1, kChunk, source}, got) || got > kChunk || data.size() + got > kMostBytes) {
            ++_counts.refused;
            return kRead;
        }
        if (!got)
            break;
        data.insert(data.end(), cpu.bytes() + _scratch, cpu.bytes() + _scratch + got);
    }
    const std::array<uint32_t, 3> rates = bitrates(data);
    auto decoder = std::make_unique<audio::VorbisStream>();
    if (!_scratch || decoder->open(std::move(data))) {
        ++_counts.refused;
        return kNotVorbis;
    }
    if (_streams.size() >= kMostStreams)
        drop(std::min_element(_streams.begin(), _streams.end(),
                              [](const auto &a, const auto &b) { return a.second.used < b.second.used; }));
    const uint32_t info = _process->memory().alloc(kInfoSize);
    if (!info) {
        ++_counts.refused;
        return kFault;
    }
    // version, channels, rate, the three bitrates, the window's, and the
    // codec's setup, which the program doesn't read.
    const uint32_t fields[8] = {
        0, uint32_t(decoder->channels()), uint32_t(decoder->rate()), rates[0], rates[1], rates[2], 0, 0};
    for (uint32_t i = 0; i < 8; ++i)
        cpu.write32(info + 4 * i, fields[i]);
    cpu.write32(vf, source);
    cpu.write32(vf + kInfoAt, info);
    _streams[vf] = {std::move(decoder), info, ++_uses};
    ++_counts.opened;
    return 0;
}

// ov_read(vf, buffer, length, bigendianp, word, sgned, bitstream): as many
// whole frames as fit in `length` bytes, fewer only at the end; the bytes
// written, 0 at the end, or an error. One logical stream, number 0.
uint32_t VorbisFile::read(Cpu &cpu) {
    const auto it = _streams.find(cpu.arg(0));
    const uint32_t buffer = cpu.arg(1);
    const auto length = int32_t(cpu.arg(2));
    const bool big = cpu.arg(3) != 0;
    const uint32_t word = cpu.arg(4);
    const bool sgned = cpu.arg(5) != 0;
    const uint32_t bitstream = cpu.arg(6);
    if (it == _streams.end() || (word != 1 && word != 2) || length < 0)
        return kInvalid;
    Stream &s = it->second;
    s.used = ++_uses;
    const auto channels = size_t(s.decoder->channels());
    const size_t frames = size_t(length) / (channels * word);
    if (!cpu.valid(buffer, frames * channels * word))
        return kFault;
    _pcm.resize(frames * channels);
    const size_t got = s.decoder->read(_pcm.data(), frames);
    _counts.frames += got;
    const size_t bytes = got * channels * word;
    uint8_t *out = cpu.toWrite(buffer, uint32_t(bytes));
    for (size_t i = 0; i < got * channels; ++i) {
        const int16_t v = _pcm[i];
        if (word == 1) {
            out[i] = uint8_t((v >> 8) + (sgned ? 0 : 128));
            continue;
        }
        const auto u = uint16_t(sgned ? uint16_t(v) : uint16_t(v + 32768));
        out[2 * i + (big ? 1 : 0)] = uint8_t(u);
        out[2 * i + (big ? 0 : 1)] = uint8_t(u >> 8);
    }
    if (bitstream && cpu.valid(bitstream, 4))
        cpu.write32(bitstream, 0);
    return uint32_t(bytes);
}

// ov_raw_seek(vf, pos): only to the start, which is what the game asks
// for to loop; anywhere else refused. This DLL's pos is 32 bits: the
// filter pushes one word for it (0x10001343).
uint32_t VorbisFile::rawSeek(Cpu &cpu) {
    const auto it = _streams.find(cpu.arg(0));
    if (it == _streams.end() || cpu.arg(1) != 0)
        return kInvalid;
    return it->second.decoder->rewind() ? 0 : kRead;
}

} // namespace reluva::nightfire
