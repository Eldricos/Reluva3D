// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/phoenixvr/formats/save.h"

#include "common/bytes.h"
#include "common/serializer.h"
#include "common/stream.h"

#include <bit>
#include <cstring>

namespace reluva::phoenixvr {

namespace {

// The header: "SH02" and its NUL, three bytes the game leaves as they were on its stack, and
// the version (0x43271e, checked at 0x431cc4).
constexpr char kMagic[] = "SH02";
constexpr float kVersion = 1.5f;
constexpr uint32_t kHeaderSize = 12;

void syncFloat(Serializer &s, float &value) {
    uint32_t bits = std::bit_cast<uint32_t>(value);
    s.syncAsUint32(bits);
    value = std::bit_cast<float>(bits);
}

template<size_t N>
void syncArray(Serializer &s, std::array<uint8_t, N> &bytes) {
    s.syncBytes(bytes.data(), uint32_t(N));
}

void syncHeader(Serializer &s) {
    std::array<uint8_t, kHeaderSize> header{};
    std::memcpy(header.data(), kMagic, sizeof kMagic);
    writeLE32(header.data() + 8, std::bit_cast<uint32_t>(kVersion));
    const std::array<uint8_t, kHeaderSize> written = header;
    s.syncBytes(header.data(), kHeaderSize);
    if (std::memcmp(header.data(), written.data(), sizeof kMagic) != 0 ||
        readLE32(header.data() + 8) != readLE32(written.data() + 8))
        s.fail();
}

void syncSlot(Serializer &s, SaveSlot &slot) {
    s.syncString(slot.user);
    s.syncString(slot.file);
    s.syncAsUint32(slot.month);
    s.syncAsUint32(slot.day);
    s.syncAsUint32(slot.year);
    s.syncAsUint32(slot.hour);
    s.syncAsUint32(slot.minute);
}

void syncSound(Serializer &s, SavedSound &sound) {
    s.syncString(sound.path);
    syncFloat(s, sound.volume);
    s.syncAsUint32(sound.loops);
}

// What an item's tag adds (0x423fc0, 0x4251a0).
void syncParts(Serializer &s, SavedItem &item) {
    if (item.tag == 2) {
        s.syncAsUint32(item.extra);
        s.syncVector(item.names, [](Serializer &t, std::string &name) { t.syncString(name); });
    }
    s.syncVector(item.parts, [&item](Serializer &t, SavedPart &part) {
        t.syncString(part.name);
        t.syncAsUint32(part.number);
        if (item.tag == 2)
            syncArray(t, part.callback);
    });
}

void syncItem(Serializer &s, SavedItem &item) {
    s.syncAsUint32(item.tag);
    if (item.tag < 1 || item.tag > 3) {
        s.fail();
        return;
    }
    s.syncAsBool(item.keep);
    s.syncAsUint32(item.state);
    s.syncAsUint32(item.number);
    s.syncAsSint32(item.column);
    s.syncAsSint32(item.row);
    s.syncAsUint32(item.usesLeft);
    s.syncAsUint32(item.combines);
    s.syncAsUint32(item.frame);
    s.syncString(item.name);
    syncArray(s, item.callbacks);
    if (item.tag != 1)
        syncParts(s, item);
}

void syncGauge(Serializer &s, SavedGauge &gauge) {
    s.syncAsBool(gauge.shown);
    s.syncString(gauge.progress);
    s.syncAsSint32(gauge.event);
    s.syncAsUint32(gauge.slot);
    s.syncAsUint32(gauge.frames);
    syncFloat(s, gauge.duration);
    syncFloat(s, gauge.elapsed);
    s.syncAsUint32(gauge.lastTick);
    syncArray(s, gauge.callback);
    s.syncString(gauge.warp);
}

void syncTorches(Serializer &s, SavedTorches &torches) {
    syncArray(s, torches.flags);
    syncFloat(s, torches.limit);
    for (uint32_t &n : torches.steps)
        s.syncAsUint32(n);
    s.syncString(torches.firstItem);
    s.syncString(torches.secondItem);
}

void syncPuzzle(Serializer &s, SavedPuzzle &puzzle) {
    s.syncString(puzzle.name);
    s.syncAsUint32(puzzle.mode);
    s.syncVector(puzzle.steps, [](Serializer &t, std::string &step) { t.syncString(step); });
    s.syncVector(puzzle.expected, [](Serializer &t, uint32_t &n) { t.syncAsUint32(n); });
    if (s.isLoading())
        puzzle.expected.resize(puzzle.steps.size()); // one a step
}

// After the header and the slot, in 0x40f5e0's order (read back by 0x4103d0).
void syncGame(Serializer &s, SaveGame &save) {
    s.syncAsUint32(save.level);
    s.syncVector(save.variables, [](Serializer &t, SavedVariable &v) {
        t.syncString(v.name);
        syncFloat(t, v.value);
    });
    s.syncString(save.warp);
    syncFloat(s, save.yaw);
    syncFloat(s, save.pitch);
    syncFloat(s, save.zoom);
    syncFloat(s, save.musicVolume);
    syncFloat(s, save.soundVolume);
    s.syncAsUint32(save.filter);
    s.syncAsUint32(save.onTest);
    s.syncAsUint32(save.onIdle);
    s.syncString(save.carried);
    s.syncAsUint32(save.carriedX);
    s.syncAsUint32(save.carriedY);
    s.syncAsUint32(save.carriedFrame);
    s.syncVector(save.sounds, syncSound);
    s.syncVector(save.music, syncSound);
    syncGauge(s, save.gauge);
    syncTorches(s, save.torches);
    s.syncVector(save.timesLeft, [](Serializer &t, int32_t &n) { t.syncAsSint32(n); });
    s.syncVector(save.shown, syncItem);
    s.syncVector(save.hidden, syncItem);
    s.syncVector(save.notebook, [](Serializer &t, SavedNote &note) {
        for (uint16_t &part : note.time)
            t.syncAsUint16(part);
        t.syncAsUint32(note.message);
    });
    s.syncVector(save.puzzles, syncPuzzle);
}

} // namespace

bool readSaveSlot(const std::vector<uint8_t> &data, SaveSlot &slot) {
    MemoryReadStream in(data);
    Serializer s(&in, nullptr);
    syncHeader(s);
    syncSlot(s, slot);
    return !s.err();
}

Error readSave(const std::vector<uint8_t> &data, SaveGame &save) {
    MemoryReadStream in(data);
    Serializer s(&in, nullptr);
    syncHeader(s);
    if (s.err())
        return Error::fail("not a saved game: no SH02 header");
    syncSlot(s, save.slot);
    syncGame(s, save);
    if (s.err())
        return Error::fail("the saved game is cut short or damaged");
    return Error::success();
}

std::vector<uint8_t> writeSave(const SaveGame &save) {
    MemoryWriteStream out;
    Serializer s(nullptr, &out);
    SaveGame copy = save;
    syncHeader(s);
    syncSlot(s, copy.slot);
    syncGame(s, copy);
    return out.data();
}

} // namespace reluva::phoenixvr
