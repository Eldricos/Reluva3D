// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// Worked out from the one save the game ships, its state read through to
// its tagged sections: docs/engines/tpw/games/simcoaster/formats/tpws.md.

#include "engines/tpw/formats/saved_park.h"

#include "common/inflate.h"
#include "common/text.h"

#include <algorithm>
#include <cstring>

namespace reluva::tpw {

namespace {

constexpr char kVersion[] = "Version: ";
// The state's chunk: its tag, the state's size inflated, the chunk's size
// from its tag on, four words not worked out, then a zlib stream.
constexpr char kStateTag[] = "BILZ";
constexpr size_t kStateHeader = 28;
constexpr size_t kZlibHeader = 2;
// A cell's record: its own 86 bytes, then −1; some have entries of 10
// bytes before.
constexpr size_t kCellBody = 86;
constexpr size_t kEntry = 10;
constexpr size_t kMostEntries = 16;
constexpr size_t kTileAt = 46;
constexpr size_t kBuiltAt = 13;
constexpr size_t kPieceAt = 17;
constexpr size_t kAngleAt = 21;
constexpr size_t kFillAt = 25;
// An object's record ("TMDL", "OBJE" backwards), and in it its place in
// cells, 8.8 fixed point, its angle and its number.
constexpr char kObjectTag[] = "LDMTEJBO";
constexpr size_t kObjectX = 8;
constexpr size_t kObjectY = 10;
constexpr size_t kObjectAngle = 16;
constexpr size_t kObjectId = 20;
constexpr size_t kObjectFields = 22;
constexpr float kFixedOne = 256;
// A person's record has its place where an object's has, and a member of
// staff's name, 32 UTF-16 characters, further on.
struct PersonTag {
    const char *tag;
    SavedPark::Role role;
};
constexpr PersonTag kPersonTags[] = {
    {"LDMTSREP", SavedPark::Role::kVisitor},     {"LDMTDNAH", SavedPark::Role::kHandyman},
    {"LDMTHCEM", SavedPark::Role::kMechanic},    {"LDMTRAUG", SavedPark::Role::kGuard},
    {"LDMTRTNE", SavedPark::Role::kEntertainer}, {"LDMTESER", SavedPark::Role::kScientist},
    {"LDMTDRAG", SavedPark::Role::kGardener}};
constexpr size_t kPersonName = 0x1A4;
constexpr size_t kNameChars = 32;
// The bank's record, and its admission fee and money after the tags.
constexpr char kBankTag[] = "LDMTKNAB";
constexpr size_t kBankAdmission = 0x10;
constexpr size_t kBankCash = 0x14;
// The park's record, and when it last built and hired in it, each a
// Windows FILETIME, 100 ns since 1601, the game's own dates beginning at
// 1 January 2000, which a park that's never hired has as its last hire.
constexpr char kParkTag[] = "LDMTKRAP";
constexpr size_t kParkBuilt = 0x12B29;
constexpr size_t kParkHired = 0x12B31;
constexpr int64_t kFiletime2000 = 125911584000000000;
constexpr int64_t kFiletimePerMs = 10000;
// The particle effects' section ("SPSC", "PTCL" backwards) keeps the
// park's clock: 184 ticks a day, 597 on a new park's first day; the start
// fits every screenshot's date from 587 to 591.
constexpr char kClockTag[] = "CSPSLCTP";
constexpr size_t kClockAt = 0x14;
constexpr int32_t kClockStart = 589;
constexpr int32_t kTicksPerDay = 184;
constexpr uint8_t kPlainCell = 3;
constexpr uint8_t kCellWithEntry = 7;
// The first tagged section after the grid ("CTAE" backwards), its size
// before it.
constexpr char kAfterGrid[] = "EATC";

uint32_t le32(const std::vector<uint8_t> &d, size_t at) {
    return uint32_t(d[at]) | uint32_t(d[at + 1]) << 8 | uint32_t(d[at + 2]) << 16 | uint32_t(d[at + 3]) << 24;
}

// The grid's cells read from `start`: the body of each, if the records
// run on whole to `end`.
bool walkCells(const std::vector<uint8_t> &s, size_t start, size_t end, std::vector<size_t> &bodies) {
    bodies.clear();
    size_t at = start;
    const size_t cells = size_t(SavedPark::kSide) * SavedPark::kSide;
    while (bodies.size() < cells) {
        size_t entries = 0;
        while (at + kEntry * entries + kCellBody + 2 > end || s[at + kEntry * entries + kCellBody] != 0xFF ||
               s[at + kEntry * entries + kCellBody + 1] != 0xFF) {
            if (++entries > kMostEntries || at + kEntry * entries + kCellBody + 2 > end)
                return false;
        }
        const size_t body = at + kEntry * entries;
        if (s[body] != kPlainCell && s[body] != kCellWithEntry)
            return false;
        bodies.push_back(body);
        at = body + kCellBody + 2;
    }
    return at == end;
}

} // namespace

Error SavedPark::parse(const std::vector<uint8_t> &data) {
    *this = {};
    const auto version = std::search(data.begin(), data.end(), kVersion, kVersion + std::strlen(kVersion));
    if (version != data.end()) {
        auto stop = std::find_if(version + long(std::strlen(kVersion)), data.end(), [](uint8_t c) { return c < ' '; });
        _version.assign(version + long(std::strlen(kVersion)), stop);
    }
    const auto tag = std::search(data.begin(), data.end(), kStateTag, kStateTag + 4);
    if (tag == data.end() || size_t(data.end() - tag) < kStateHeader + kZlibHeader)
        return Error::fail("not a saved park: no state (BILZ)");
    const size_t at = size_t(tag - data.begin());
    const uint32_t size = le32(data, at + 4);
    const uint32_t chunk = le32(data, at + 8);
    if (chunk < kStateHeader + kZlibHeader || chunk > data.size() - at)
        return Error::fail("the saved park's state runs past its end");
    size_t consumed = 0;
    const size_t stream = at + kStateHeader + kZlibHeader;
    if (Error err = inflateStream(data.data() + stream, at + chunk - stream, _state, consumed, size))
        return err;
    if (_state.size() != size)
        return Error::fail("the saved park's state inflates to the wrong size");

    // The grid has no tag of its own: it is the run of whole cells that
    // ends where the first tagged section starts.
    const auto after = std::search(_state.begin(), _state.end(), kAfterGrid, kAfterGrid + 4);
    if (after == _state.end() || after - _state.begin() < 4)
        return Error::fail("no cells in the saved park (no EATC after them)");
    const size_t end = size_t(after - _state.begin()) - 4;
    std::vector<size_t> bodies;
    const size_t smallest = size_t(kSide) * kSide * (kCellBody + 2);
    if (end < smallest)
        return Error::fail("no cells in the saved park");
    bool found = false;
    for (size_t start = 0; start + smallest <= end && !found; ++start)
        found = walkCells(_state, start, end, bodies);
    if (!found)
        return Error::fail("no cells in the saved park");
    _cells.resize(bodies.size());
    for (size_t i = 0; i < bodies.size(); ++i) {
        Cell &c = _cells[i];
        c.kind = _state[bodies[i]];
        c.flags = _state[bodies[i] + 1];
        c.tile = _state[bodies[i] + kTileAt];
        c.built = Built(_state[bodies[i] + kBuiltAt]);
        c.piece = _state[bodies[i] + kPieceAt];
        c.angle = uint16_t(_state[bodies[i] + kAngleAt] | _state[bodies[i] + kAngleAt + 1] << 8);
        c.fill = _state[bodies[i] + kFillAt];
    }

    const size_t tagSize = std::strlen(kObjectTag);
    for (auto at = after; (at = std::search(at, _state.end(), kObjectTag, kObjectTag + tagSize)) != _state.end();
         at += long(tagSize)) {
        const size_t p = size_t(at - _state.begin());
        if (p + kObjectFields > _state.size())
            break;
        auto u16 = [&](size_t o) { return uint16_t(_state[p + o] | _state[p + o + 1] << 8); };
        Object o;
        o.x = float(u16(kObjectX)) / kFixedOne;
        o.y = float(u16(kObjectY)) / kFixedOne;
        o.angle = le32(_state, p + kObjectAngle);
        o.id = u16(kObjectId);
        _objects.push_back(o);
    }

    // People and objects share one list, so a person's record is found by
    // its tag wherever it falls.
    for (size_t p = size_t(after - _state.begin()); p + 8 <= _state.size(); ++p) {
        if (_state[p] != 'L' || std::memcmp(&_state[p], "LDMT", 4) != 0)
            continue;
        for (const PersonTag &t : kPersonTags) {
            if (std::memcmp(&_state[p], t.tag, 8) != 0 || p + kPersonName + 2 * kNameChars > _state.size())
                continue;
            Person person;
            person.role = t.role;
            person.x = float(_state[p + kObjectX] | _state[p + kObjectX + 1] << 8) / kFixedOne;
            person.y = float(_state[p + kObjectY] | _state[p + kObjectY + 1] << 8) / kFixedOne;
            if (t.role != Role::kVisitor) {
                std::vector<uint16_t> units;
                for (size_t i = 0; i < kNameChars; ++i) {
                    const size_t at = p + kPersonName + 2 * i;
                    const uint16_t c = uint16_t(_state[at] | _state[at + 1] << 8);
                    if (c == 0)
                        break;
                    units.push_back(c);
                }
                person.name = text::utf16leToUtf8(units.data(), units.size());
            }
            _people.push_back(person);
        }
    }

    const auto bank = std::search(after, _state.end(), kBankTag, kBankTag + std::strlen(kBankTag));
    if (bank != _state.end() && size_t(_state.end() - bank) >= kBankCash + 4) {
        _admission = int32_t(le32(_state, size_t(bank - _state.begin()) + kBankAdmission));
        _cash = int32_t(le32(_state, size_t(bank - _state.begin()) + kBankCash));
    }
    const auto park = std::search(after, _state.end(), kParkTag, kParkTag + std::strlen(kParkTag));
    const auto time = [&](size_t offset) -> std::optional<int64_t> {
        if (park == _state.end() || size_t(_state.end() - park) < offset + 8)
            return std::nullopt;
        const size_t at = size_t(park - _state.begin()) + offset;
        const int64_t ticks = int64_t(uint64_t(le32(_state, at)) | uint64_t(le32(_state, at + 4)) << 32);
        if (ticks < kFiletime2000)
            return std::nullopt;
        return (ticks - kFiletime2000) / kFiletimePerMs;
    };
    _lastBuilt = time(kParkBuilt);
    _lastHired = time(kParkHired);
    const auto clock = std::search(after, _state.end(), kClockTag, kClockTag + std::strlen(kClockTag));
    if (clock != _state.end() && size_t(_state.end() - clock) >= kClockAt + 4) {
        const auto ticks = int32_t(le32(_state, size_t(clock - _state.begin()) + kClockAt));
        _day = std::max(0, (ticks - kClockStart) / kTicksPerDay);
    }
    return Error::success();
}

} // namespace reluva::tpw
