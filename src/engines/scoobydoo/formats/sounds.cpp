// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The sounds' table (docs/engines/scoobydoo/games/jinx/formats/mmfw.md,
// The sounds' table).

#include "engines/scoobydoo/formats/sounds.h"

namespace reluva::scoobydoo {

namespace {

constexpr uint16_t kTableVersion = 8;

uint16_t be16(const std::vector<uint8_t> &d, size_t at) {
    return uint16_t(d[at] << 8 | d[at + 1]);
}
uint32_t be32(const std::vector<uint8_t> &d, size_t at) {
    return uint32_t(be16(d, at)) << 16 | be16(d, at + 2);
}

} // namespace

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

} // namespace reluva::scoobydoo
