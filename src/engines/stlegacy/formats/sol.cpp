// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/stlegacy/formats/sol.h"

#include "common/bytes.h"
#include "common/text.h"

#include <array>
#include <cstdlib>
#include <cstring>
#include <string_view>

namespace reluva::stlegacy {

namespace {

// Versions the program's readers turn on (Legacy.exe 1.0).
constexpr int32_t kOldestVersion = 2198;    // older is refused (0x5f4a9d)
constexpr int32_t kOldHeaderLast = 2300;    // to here the older header reader (0x5f4b81)
constexpr int32_t kTimeStampFrom = 3001;    // 0x5f4bb3
constexpr int32_t kTypedStringsFrom = 3003; // 0x54d3af: strings' bytes typed 2, not 0
constexpr int32_t kGameTypeFrom = 3004;     // 0x5af4da
constexpr int32_t kMapIdFrom = 3011;        // 0x5af512
constexpr int kStartSlots = 9;              // 0x6db430
constexpr int32_t kDescriptionVersion = 5;  // the only one the install has
constexpr int32_t kPathPointsFrom = 3002;   // 0x406868: a vector a point, before one array of them

float readFloat(const uint8_t *p) {
    const uint32_t bits = readLE32(p);
    float f;
    std::memcpy(&f, &bits, sizeof f);
    return f;
}

// The text lines: "name [count] =", then count lines of values (0x54c7bd).
bool textItem(std::string_view &in, std::string_view name, std::string &value) {
    const std::string head = std::string(name) + " [1] =\r\n";
    if (in.substr(0, head.size()) != head)
        return false;
    in.remove_prefix(head.size());
    const size_t end = in.find("\r\n");
    if (end == std::string_view::npos)
        return false;
    value = std::string(in.substr(0, end));
    in.remove_prefix(end + 2);
    return true;
}

class Reader {
public:
    Reader(const std::vector<uint8_t> &file, SolMap &out) : _file(file), _out(out), _count(&out.namedRecords) {}

    Error fail(const std::string &what) const {
        const size_t at = _next < _out.records.size() ? _out.records[_next].offset - 8 : _file.size();
        return Error::fail(text::format("%s, record %zu at %#zx", what.c_str(), _next, at));
    }

    // The next record, which must be of this type and, unless size is 0, this size.
    bool take(uint32_t type, uint32_t size, const SolRecord *&out) {
        if (_next >= _out.records.size())
            return false;
        const SolRecord &r = _out.records[_next];
        if (r.type != type || (size && r.size != size))
            return false;
        out = &r;
        ++_next;
        ++*_count;
        return true;
    }

    bool integer(int32_t &v) {
        const SolRecord *r;
        if (!take(kSolInt, 4, r))
            return false;
        v = int32_t(readLE32(&_file[r->offset]));
        return true;
    }

    bool real(float &v) {
        const SolRecord *r;
        if (!take(kSolFloat, 4, r))
            return false;
        v = readFloat(&_file[r->offset]);
        return true;
    }

    bool flag(bool &v) {
        const SolRecord *r;
        if (!take(kSolBool, 1, r))
            return false;
        v = _file[r->offset] != 0;
        return true;
    }

    bool reals(uint32_t type, float *v, int n) {
        const SolRecord *r;
        if (!take(type, uint32_t(4 * n), r))
            return false;
        for (int i = 0; i < n; ++i)
            v[i] = readFloat(&_file[r->offset + 4 * size_t(i)]);
        return true;
    }

    // A length, then that many bytes (0x54d390).
    bool string(std::string &v) {
        int32_t n;
        if (!integer(n) || n < 0)
            return false;
        v.clear();
        if (n == 0)
            return true;
        const SolRecord *r;
        if (!take(_out.version < kTypedStringsFrom ? kSolRaw : kSolBytes, uint32_t(n), r))
            return false;
        v.assign(reinterpret_cast<const char *>(&_file[r->offset]), r->size);
        return true;
    }

    // A buffer written whole: its text to the NUL.
    bool buffer(std::string &v) {
        const SolRecord *r;
        if (!take(kSolBytes, 0, r))
            return false;
        v = solText(_file, *r);
        return true;
    }

    size_t next() const { return _next; }
    void seek(size_t record) { _next = record; }
    /** Where the records taken from here on are counted. */
    void countInto(size_t &count) { _count = &count; }

private:
    const std::vector<uint8_t> &_file;
    SolMap &_out;
    size_t _next = 0;
    size_t *_count;
};

Error description(Reader &in, SolMap &out) {
    if (!in.integer(out.descriptionVersion))
        return in.fail("no description version");
    if (out.descriptionVersion != kDescriptionVersion)
        return in.fail(
            text::format("description version %d: Reluva reads only %d", out.descriptionVersion, kDescriptionVersion));
    if (!in.string(out.type) || !in.string(out.guid) || !in.string(out.name) || !in.string(out.fullPath) ||
        !in.string(out.fileName) || !in.string(out.creator) || !in.reals(kSolVector, out.minExtent, 3) ||
        !in.reals(kSolVector, out.size, 3) || !in.real(out.starDate) || !in.string(out.scriptFile) ||
        !in.string(out.ruleFile) || !in.flag(out.mapUnits) || !in.flag(out.lockedTeams) ||
        !in.flag(out.lockedResources) || !in.real(out.defaultTime) || !in.real(out.latinumCollect) ||
        !in.integer(out.offLimit) || !in.integer(out.startLocations))
        return in.fail("the multiplayer description isn't as written");
    out.slots.resize(kStartSlots);
    for (SolStartSlot &s : out.slots) {
        if (!in.reals(kSolVector, s.position, 3) || !in.string(s.type) || !in.integer(s.lockedTeam) ||
            !in.string(s.lockedRace) || !in.real(s.latinum) || !in.real(s.metal) || !in.real(s.crew) ||
            !in.real(s.dilithium) || !in.string(s.teamName) || !in.string(s.color))
            return in.fail("a start slot isn't as written");
    }
    if (out.version >= kGameTypeFrom && (!in.integer(out.gameType) || !in.integer(out.players)))
        return in.fail("no game type and number of players");
    if (out.version >= kMapIdFrom && !in.integer(out.mapId))
        return in.fail("no map identity");
    return Error::success();
}

Error world(Reader &in, SolMap &out) {
    int32_t pairs;
    if (!in.integer(pairs) || pairs < 0 || pairs > 16)
        return in.fail("no load bar counts");
    for (int32_t i = 0; i < pairs; ++i) {
        std::pair<std::string, int32_t> p;
        if (!in.string(p.first) || !in.integer(p.second))
            return in.fail("a load bar count isn't as written");
        out.loadBar.push_back(std::move(p));
    }
    if (!in.integer(out.entitySequence))
        return in.fail("no entity sequence");
    for (float &e : out.extent)
        if (!in.real(e))
            return in.fail("no extent");
    if (!in.flag(out.extentFlag) || !in.buffer(out.backgroundArt) || !in.real(out.backgroundIntensity) ||
        !in.buffer(out.starfieldOdf) || !in.reals(kSolMatrix, out.starfieldTransform, 12) ||
        !in.real(out.starfieldIntensity) || !in.real(out.starfieldColor) || !in.buffer(out.raceName))
        return in.fail("the world's settings aren't as written");
    if (!in.integer(out.objectCount) || out.objectCount < 0)
        return in.fail("no count of objects");
    return Error::success();
}

// Whether an object's GameObject part starts at record i: its name's
// length, the name, its identity, position and team, its 40-byte label,
// its address and its transform.
bool objectAt(const std::vector<uint8_t> &file, const std::vector<SolRecord> &r, size_t i) {
    static const uint32_t kShape[] = {kSolShort, kSolBytes, kSolInt,     kSolVector,
                                      kSolInt,   kSolBytes, kSolPointer, kSolMatrix};
    if (i + std::size(kShape) > r.size())
        return false;
    for (size_t k = 0; k < std::size(kShape); ++k)
        if (r[i + k].type != kShape[k])
            return false;
    return r[i].size == 2 && readLE16(&file[r[i].offset]) == r[i + 1].size && r[i + 1].size > 0 &&
           file[r[i + 1].offset + r[i + 1].size - 1] == 0 && r[i + 5].size == 40 && r[i + 7].size == 48;
}

Error objects(Reader &in, const std::vector<uint8_t> &file, SolMap &out) {
    const std::vector<SolRecord> &r = out.records;
    for (int32_t n = 0; n < out.objectCount; ++n) {
        size_t at = in.next();
        if (n > 0) {
            // The last object's class part runs to here: find the next's start.
            while (at < r.size() && !objectAt(file, r, at))
                ++at;
            out.objects.back().recordCount = at - out.objects.back().firstRecord;
            in.seek(at);
        }
        if (!objectAt(file, r, at))
            return in.fail(text::format("object %d of %d isn't there", n + 1, out.objectCount));
        SolObject o;
        o.firstRecord = at;
        int32_t entity = 0;
        const SolRecord *rec;
        in.take(kSolShort, 2, rec);
        in.buffer(o.odf);
        in.integer(entity);
        o.entityId = uint32_t(entity);
        in.reals(kSolVector, o.position, 3);
        in.integer(o.team);
        in.buffer(o.label);
        in.take(kSolPointer, 4, rec);
        in.reals(kSolMatrix, o.transform, 12);
        out.objects.push_back(std::move(o));
    }
    return Error::success();
}

// [AiMission]'s class, script and rules: a 40-byte name, its address, and
// two 64-byte names. The record after its last; 0 when it isn't found.
size_t mission(const std::vector<uint8_t> &file, SolMap &out) {
    const std::vector<SolRecord> &r = out.records;
    const size_t from = out.objects.empty() ? 0 : out.objects.back().firstRecord + 8;
    for (size_t i = from; i + 3 < r.size(); ++i)
        if (r[i].type == kSolBytes && r[i].size == 40 && r[i + 1].type == kSolPointer && r[i + 2].type == kSolBytes &&
            r[i + 2].size == 64 && r[i + 3].type == kSolBytes && r[i + 3].size == 64) {
            out.missionClass = solText(file, r[i]);
            out.missionScript = solText(file, r[i + 2]);
            out.missionRules = solText(file, r[i + 3]);
            return i + 4;
        }
    return 0;
}

// A path (0x406790): its address when written, its name, its points, then
// what it keeps at +0, +4 and +8.
bool path(Reader &in, const std::vector<uint8_t> &file, const SolMap &map, SolPath &out) {
    const SolRecord *r;
    int32_t n;
    if (!in.take(kSolRaw, 4, r) || !in.integer(n) || n < 0)
        return false;
    // Its bytes are of type 2 in every map, even those before 3003, whose
    // strings are of type 0 (0x54d3af); either is taken.
    if (n > 0) {
        if (!in.take(kSolBytes, uint32_t(n), r) && !in.take(kSolRaw, uint32_t(n), r))
            return false;
        out.name = solText(file, *r);
    }
    int32_t points;
    if (!in.integer(points) || points < 0)
        return false;
    out.points.assign(size_t(points), {0, 0, 0});
    if (map.version >= kPathPointsFrom) {
        for (std::array<float, 3> &p : out.points)
            if (!in.reals(kSolVector, p.data(), 3))
                return false;
    } else if (points > 0) {
        if (!in.take(kSolVector, uint32_t(12 * points), r))
            return false;
        for (size_t i = 0; i < out.points.size(); ++i)
            for (size_t k = 0; k < 3; ++k)
                out.points[i][k] = readFloat(&file[r->offset + 12 * i + 4 * k]);
    }
    if (!in.take(kSolRaw, 4, r))
        return false;
    out.field0 = int32_t(readLE32(&file[r->offset]));
    return in.real(out.field4) && in.integer(out.field8);
}

// [AiPaths] (0x406d30), after the mission's records: 64 bytes and an
// integer not traced, the count, and the paths. A map whose records
// aren't so has none read.
void paths(const std::vector<uint8_t> &file, size_t from, SolMap &out) {
    Reader in(file, out);
    in.countInto(out.pathRecords);
    in.seek(from);
    const SolRecord *r;
    int32_t zero; // in every map
    int32_t count;
    if (!from || !in.take(kSolRaw, 64, r) || !in.integer(zero) || !in.integer(count) || count < 0) {
        out.pathRecords = 0;
        return;
    }
    for (int32_t i = 0; i < count; ++i) {
        SolPath p;
        if (!path(in, file, out, p)) {
            out.paths.clear();
            out.pathRecords = 0;
            return;
        }
        out.paths.push_back(std::move(p));
    }
    out.pathsRead = true;
}

} // namespace

std::string solText(const std::vector<uint8_t> &file, const SolRecord &record) {
    const char *p = reinterpret_cast<const char *>(&file[record.offset]);
    return std::string(p, strnlen(p, record.size));
}

Error readSol(const std::vector<uint8_t> &file, SolMap &out) {
    out = SolMap();
    std::string_view text(reinterpret_cast<const char *>(file.data()), file.size());
    const size_t length = text.size();
    std::string version;
    std::string binary;
    if (!textItem(text, "version", version) || !textItem(text, "BinaryMode", binary))
        return Error::fail("not a map: no version and BinaryMode lines");
    out.version = int32_t(std::strtol(version.c_str(), nullptr, 10));
    if (binary != "true")
        return Error::fail("a map in text mode: Reluva reads only binary ones");
    if (out.version < kOldestVersion)
        return Error::fail(
            text::format("version %d: the program refuses one older than %d", out.version, kOldestVersion));
    for (size_t at = length - text.size(); at < file.size();) {
        if (file.size() - at < 8)
            return Error::fail(text::format("%zu bytes at %#zx, too few for a record", file.size() - at, at));
        SolRecord r;
        r.type = readLE32(&file[at]);
        r.size = readLE32(&file[at + 4]);
        r.offset = at + 8;
        if (r.size > file.size() - r.offset)
            return Error::fail(text::format("the record at %#zx runs past the end", at));
        out.records.push_back(r);
        at = r.offset + r.size;
    }

    Reader in(file, out);
    if (out.version > kOldHeaderLast) {
        if (!in.string(out.description) || !in.integer(out.saveGameType))
            return in.fail("no description and type");
        if (out.saveGameType != 0)
            return in.fail("a saved game, not a map");
    }
    if (out.version <= kOldHeaderLast || out.version >= kTimeStampFrom) {
        int32_t stamp;
        if (!in.integer(stamp))
            return in.fail("no time stamp");
        out.timeStamp = uint32_t(stamp);
    }
    if (Error err = description(in, out))
        return err;
    if (Error err = world(in, out))
        return err;
    if (Error err = objects(in, file, out))
        return err;
    paths(file, mission(file, out), out);
    return Error::success();
}

} // namespace reluva::stlegacy
