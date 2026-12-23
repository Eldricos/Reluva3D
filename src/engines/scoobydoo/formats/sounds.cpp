// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The sounds' table, their entries, and the SoundBytes samples
// (docs/engines/scoobydoo/games/jinx/formats/mma.md).

#include "engines/scoobydoo/formats/sounds.h"

#include "common/pe.h"
#include "common/stream.h"

#include <algorithm>
#include <string>

namespace reluva::scoobydoo {

namespace {

constexpr uint16_t kTableVersion = 8;
// Where Scooby.exe keeps the SoundBytes table (read at 0x42c5a9).
constexpr uint32_t kSoundBytesTable = 0x4a5eb8;
// A step's code: from 48 to 127, and 176 to 255 for one down.
constexpr uint8_t kFirstStep = 48;
// The code for 0 itself, not a step of 0 (0x42c5b3).
constexpr uint8_t kSilence = 0xf8;
// Each EPAC block is 1024 samples a channel.
constexpr uint32_t kEpacBlockBytes = 2048;

uint16_t be16(const std::vector<uint8_t> &d, size_t at) {
    return uint16_t(d[at] << 8 | d[at + 1]);
}
uint32_t be32(const std::vector<uint8_t> &d, size_t at) {
    return uint32_t(be16(d, at)) << 16 | be16(d, at + 2);
}

// What a step's code stands for: a mantissa of 8 to 15 shifted down a
// place for each 8 codes, the last 8 codes 0 to 7.
int stepValue(uint8_t code) {
    const int c = code & 0x7f;
    const int group = (c - kFirstStep) / 8;
    const int mantissa = (c - kFirstStep) % 8;
    const int v = group == 9 ? mantissa : (8 + mantissa) << (8 - group);
    return code & 0x80 ? -v : v;
}

} // namespace

uint32_t SoundInfo::milliseconds() const {
    if (kind & kSoundLips)
        return length * 40;
    return uint32_t(uint64_t(unpackedSize) * 1000 / (uint64_t(kSoundRate) * 2 * uint64_t(channels())));
}

Error readSoundBytesTable(const std::filesystem::path &exe, SoundBytesTable &out) {
    std::vector<uint8_t> file;
    if (!readFile(exe, file))
        return Error::fail("Cannot read " + exe.string());
    PeImage pe;
    if (Error e = parsePe(file, pe))
        return e;
    const int64_t at = pe.fileOffset(uint32_t(kSoundBytesTable - pe.imageBase));
    if (at < 0 || size_t(at) + out.size() * 2 > file.size())
        return Error::fail(exe.string() + " has no SoundBytes table where this version keeps it");
    for (size_t i = 0; i < out.size(); ++i)
        out[i] = int16_t(file[size_t(at) + 2 * i] | file[size_t(at) + 2 * i + 1] << 8);
    for (int code = kFirstStep; code < 256; ++code)
        if ((code & 0x7f) >= kFirstStep && code != kSilence && out[size_t(code)] != stepValue(uint8_t(code)))
            return Error::fail(exe.string() + "'s SoundBytes table isn't the one known");
    return {};
}

Error readSoundTables(const std::filesystem::path &exe, SoundTables &out) {
    if (Error e = readSoundBytesTable(exe, out.bytes))
        return e;
    return readEpacTables(exe, out.epac);
}

std::vector<int16_t> decodeSoundBytes(const SoundBytesTable &table, const std::vector<uint8_t> &bytes, int channels) {
    SoundBytesLast last{};
    return decodeSoundBytes(table, bytes, channels, last);
}

std::vector<int16_t> decodeSoundBytes(const SoundBytesTable &table, const std::vector<uint8_t> &bytes, int channels,
                                      SoundBytesLast &last) {
    std::vector<int16_t> out(bytes.size());
    const size_t n = channels == 2 ? 2 : 1;
    for (size_t i = 0; i < bytes.size(); ++i) {
        const uint8_t code = bytes[i];
        int16_t v = table[code];
        // A step wraps round, as the program's 16-bit sum does.
        if ((code & 0x7f) >= kFirstStep && code != kSilence)
            v = int16_t(uint16_t(v) + uint16_t(last[i % n]));
        last[i % n] = v;
        out[i] = v;
    }
    return out;
}

Error SoundFile::open(const std::filesystem::path &path) {
    _sounds.clear();
    if (Error e = _file.open(path))
        return e;
    if (_file.kind() != ResourceKind::kSounds)
        return Error::fail(path.string() + " isn't a sounds file");
    std::vector<uint8_t> table;
    if (Error e = _file.readTables(table))
        return e;
    const size_t n = _file.entries().size();
    // A field at a time for every sound, as in the pictures' table; more
    // fields follow, not read.
    const size_t need = 2 + n * (1 + 1 + 4 + 4);
    if (table.size() < need || be16(table, 0) != kTableVersion)
        return Error::fail(path.string() + "'s sounds' table is cut short or of another version");
    _sounds.resize(n);
    size_t at = 2;
    for (SoundInfo &s : _sounds)
        s.kind = table[at++];
    for (SoundInfo &s : _sounds)
        s.kind2 = table[at++];
    for (SoundInfo &s : _sounds) {
        s.length = be32(table, at);
        at += 4;
    }
    for (SoundInfo &s : _sounds) {
        s.unpackedSize = be32(table, at);
        at += 4;
    }
    return {};
}

Error SoundFile::readEntry(size_t index, SoundEntry &out) const {
    out = {};
    if (index >= _sounds.size())
        return Error::fail("No sound " + std::to_string(index));
    const SoundInfo &info = _sounds[index];
    std::vector<uint8_t> bytes;
    if (Error e = _file.read(index, bytes))
        return e;
    const auto bad = [&](const char *what) { return Error::fail(_file.entries()[index].name + ": " + what); };
    size_t at = 0;
    if (info.kind & kSoundLips) {
        if (bytes.size() < info.length)
            return bad("its lips are cut short");
        out.lips.assign(bytes.begin(), bytes.begin() + info.length);
        at = info.length;
    }
    if (info.codec() == SoundCodec::kEpac) {
        const uint32_t blockBytes = kEpacBlockBytes * uint32_t(info.channels());
        const size_t count = (info.unpackedSize + blockBytes - 1) / blockBytes;
        if (bytes.size() < at + 2 * count)
            return bad("its blocks' sizes are cut short");
        size_t total = 0;
        for (size_t i = 0; i < count; ++i) {
            out.blocks.push_back(be16(bytes, at + 2 * i));
            total += out.blocks.back();
        }
        at += 2 * count;
        if (bytes.size() != at + total)
            return bad("its blocks don't come to its size");
    }
    out.data.assign(bytes.begin() + ptrdiff_t(at), bytes.end());
    return {};
}

Error SoundFile::decode(size_t index, const SoundTables &tables, audio::Sound &out) const {
    out = {};
    SoundEntry entry;
    if (Error e = readEntry(index, entry))
        return e;
    const SoundInfo &info = _sounds[index];
    const std::string &name = _file.entries()[index].name;
    out.rate = kSoundRate;
    out.channels = info.channels();
    if (info.codec() == SoundCodec::kBytes) {
        if (entry.data.size() * 2 != info.unpackedSize)
            return Error::fail(name + ": its samples don't come to its unpacked size");
        out.samples = decodeSoundBytes(tables.bytes, entry.data, out.channels);
        return {};
    }
    if (info.codec() != SoundCodec::kEpac)
        return Error::fail(name + ": a codec the game doesn't have");
    EpacDecoder decoder(tables.epac, out.channels);
    const size_t blockSamples = kEpacBlockSamples * size_t(out.channels);
    out.samples.resize(entry.blocks.size() * blockSamples);
    size_t at = 0;
    for (size_t b = 0; b < entry.blocks.size(); ++b) {
        if (Error e = decoder.decode(entry.data.data() + at, entry.blocks[b], out.samples.data() + b * blockSamples))
            return Error::fail(name + ", block " + std::to_string(b) + ": " + e.message);
        at += entry.blocks[b];
    }
    out.samples.resize(std::min(out.samples.size(), size_t(info.unpackedSize / 2)));
    return {};
}

} // namespace reluva::scoobydoo
