// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/terraglyph/formats/sounds.h"

#include "common/bytes.h"
#include "common/text.h"

#include <cstring>
#include <fstream>
#include <system_error>

namespace reluva::terraglyph {

namespace {

constexpr uint32_t kEntrySize = 0x44; // the offset, then the name in 64 bytes
constexpr uint32_t kHeaderFields = 16;

Error readAt(const std::filesystem::path &path, uint64_t offset, size_t size, std::vector<uint8_t> &out) {
    std::ifstream in(path, std::ios::binary);
    out.resize(size);
    if (!in || !in.seekg(std::streamoff(offset)) ||
        !in.read(reinterpret_cast<char *>(out.data()), std::streamsize(size)))
        return Error::fail("can't read " + path.filename().string());
    return Error::success();
}

uint32_t roundUp(uint32_t n) {
    return (n + kSoundBlock - 1) / kSoundBlock * kSoundBlock;
}

} // namespace

uint32_t SoundHeader::playedFrom() const {
    return roundUp(kHeaderFields + uint32_t(lips.size()));
}

Error SoundFile::open(const std::filesystem::path &path) {
    _path = path;
    _entries.clear();
    const std::string file = path.filename().string();
    std::error_code ec;
    const uint64_t size = std::filesystem::file_size(path, ec);
    if (ec || size < kSoundBlock)
        return Error::fail(file + " is too small to be a sound file");
    std::vector<uint8_t> head;
    if (Error err = readAt(path, 0, 12, head))
        return err;
    // The program refuses a file without the 1 (0x43d331).
    if (readLE32(&head[0]) != 1)
        return Error::fail(file + " isn't a sound file");
    const uint32_t count = readLE32(&head[4]);
    _tableOffset = readLE32(&head[8]);
    if (_tableOffset < kSoundBlock || _tableOffset + uint64_t(count) * kEntrySize > size)
        return Error::fail(file + ": its table is outside the file");

    std::vector<uint8_t> table;
    if (Error err = readAt(path, _tableOffset, size_t(count) * kEntrySize, table))
        return err;
    for (uint32_t i = 0; i < count; i++) {
        const uint8_t *e = &table[size_t(i) * kEntrySize];
        // The rest of the name's 64 bytes are left over from the names before.
        const char *name = reinterpret_cast<const char *>(e + 4);
        SoundFileEntry entry{std::string(name, strnlen(name, kEntrySize - 4)), readLE32(e)};
        if (entry.offset < kSoundBlock || entry.offset >= _tableOffset ||
            (!_entries.empty() && entry.offset <= _entries.back().offset))
            return Error::fail(file + ": entry " + std::to_string(i) + "'s offset is out of order");
        _entries.push_back(std::move(entry));
    }
    return Error::success();
}

int SoundFile::find(const std::string &name) const {
    for (size_t i = 0; i < _entries.size(); i++)
        if (text::equalsIgnoreCase(_entries[i].name, name))
            return int(i);
    return -1;
}

uint64_t SoundFile::end(size_t index) const {
    return index + 1 < _entries.size() ? _entries[index + 1].offset : _tableOffset;
}

Error SoundFile::readHeader(size_t index, SoundHeader &out) const {
    if (index >= _entries.size())
        return Error::fail("no sound " + std::to_string(index));
    const SoundFileEntry &entry = _entries[index];
    const uint64_t room = end(index) - entry.offset;
    std::vector<uint8_t> h;
    if (Error err = readAt(_path, entry.offset, kHeaderFields, h))
        return err;
    out.bytes = readLE32(&h[0]);
    out.rate = readLE32(&h[4]);
    out.channels = h[8];
    out.bits = h[9];
    out.volume = h[11];
    out.loops = h[12] != 0;
    out.lipRate = h[13];
    const uint16_t lips = readLE16(&h[14]);
    if (lips && readAt(_path, entry.offset + kHeaderFields, lips, out.lips))
        return Error::fail(entry.name + ": its lips are outside the file");
    if (!lips)
        out.lips.clear();
    if (out.channels < 1 || out.channels > 2 || out.bits != 16 || out.rate == 0)
        return Error::fail(entry.name + ": not 16-bit PCM in one or two channels");
    if (kSoundSamples + uint64_t(out.bytes) > room)
        return Error::fail(entry.name + ": its samples run into the next sound");
    return Error::success();
}

Error SoundFile::readSound(size_t index, SoundSamples which, audio::Sound &out) const {
    SoundHeader header;
    if (Error err = readHeader(index, header))
        return err;
    const uint32_t from = which == SoundSamples::kWritten ? kSoundSamples : header.playedFrom();
    std::vector<uint8_t> bytes;
    if (Error err = readAt(_path, _entries[index].offset + from, header.bytes, bytes))
        return err;
    out = audio::Sound{};
    out.rate = int(header.rate);
    out.channels = header.channels;
    out.format = 1;
    out.samples.resize(bytes.size() / 2);
    for (size_t i = 0; i < out.samples.size(); i++)
        out.samples[i] = int16_t(readLE16(&bytes[i * 2]));
    out.samples.resize(out.frames() * size_t(out.channels));
    return Error::success();
}

} // namespace reluva::terraglyph
