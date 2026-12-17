// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

// The script file's own table: its classes, and its entries' names,
// classes and record counts (docs/engines/scoobydoo/games/jinx/formats/mmfw.md).

#include "engines/scoobydoo/formats/scripts.h"

#include "common/text.h"

#include <cstddef>
#include <cstring>

namespace reluva::scoobydoo {

namespace {

constexpr uint16_t kTableVersion = 12; // checked at 0x41a180

// An animation's records: four of its own first, then each frame and
// what changes in it.
enum AnimationRecord : uint16_t {
    kLayerCount = 1,
    kHeaderField2 = 2,
    kHeaderLast = 3,
    kFrame = 5,
    kLayer = 6,
    kPicture = 7,
    kEventFirst = 8,
    kEventLast = 11,
};
constexpr size_t kAnimationRecordSize = 10;
constexpr uint16_t kLayerEmpty = 0xffff;

// Reads the table's little-endian numbers, failing past its end.
class TableReader {
public:
    explicit TableReader(const std::vector<uint8_t> &data) : _data(data) {}

    bool ok() const { return _ok; }

    uint16_t u16() {
        if (!need(2))
            return 0;
        const uint8_t *p = _data.data() + _pos;
        _pos += 2;
        return uint16_t(p[1] << 8 | p[0]);
    }
    uint32_t u32() {
        const uint32_t low = u16();
        return uint32_t(u16()) << 16 | low;
    }

    // A count, a pool size, the names' offsets into the pool, then the pool.
    std::vector<std::string> names() {
        const uint16_t count = u16();
        const uint32_t poolSize = u32();
        std::vector<uint32_t> offsets(count);
        for (uint32_t &o : offsets)
            o = u32();
        if (!need(poolSize))
            return {};
        const char *pool = reinterpret_cast<const char *>(_data.data() + _pos);
        _pos += poolSize;
        std::vector<std::string> out;
        for (uint32_t o : offsets) {
            if (o >= poolSize) {
                _ok = false;
                return {};
            }
            out.emplace_back(pool + o, strnlen(pool + o, poolSize - o));
        }
        return out;
    }

private:
    bool need(uint64_t n) {
        if (_pos + n > _data.size())
            _ok = false;
        return _ok;
    }

    const std::vector<uint8_t> &_data;
    size_t _pos = 0;
    bool _ok = true;
};

} // namespace

Error ScriptFile::open(const std::filesystem::path &path) {
    _classes.clear();
    _entries.clear();
    if (Error err = _file.open(path))
        return err;
    const std::string file = path.filename().string();
    if (_file.kind() != ResourceKind::kScripts)
        return Error::fail(file + " isn't a scripts file");
    std::vector<uint8_t> table;
    if (Error err = _file.readTables(table))
        return err;

    TableReader r(table);
    if (const uint16_t version = r.u16(); version != kTableVersion)
        return Error::fail(file + ": its table is version " + std::to_string(version) + ", not 12");
    // Two 16-bit fields, 1, the last entry's number and 0, not used here.
    r.u16();
    r.u16();
    r.u32();
    r.u32();
    r.u16();
    _classes.resize(r.u16());
    for (ScriptClass &c : _classes)
        c.recordSize = r.u16();
    const std::vector<std::string> classNames = r.names();
    const size_t count = _file.entries().size();
    _entries.resize(count);
    for (ScriptEntry &e : _entries)
        e.records = r.u32();
    for (ScriptEntry &e : _entries)
        e.classIndex = r.u16();
    const std::vector<std::string> entryNames = r.names();
    if (!r.ok())
        return Error::fail(file + ": its table runs past its end");
    if (classNames.size() != _classes.size() || entryNames.size() != count)
        return Error::fail(file + ": its table names a different number of classes or entries");

    for (size_t i = 0; i < _classes.size(); i++)
        _classes[i].name = classNames[i];
    for (size_t i = 0; i < count; i++) {
        ScriptEntry &e = _entries[i];
        e.name = entryNames[i];
        e.offset = _file.entries()[i].offset;
        e.size = _file.entries()[i].size;
        if (e.classIndex >= _classes.size())
            return Error::fail(file + ": entry " + std::to_string(i) + " has no class " + std::to_string(e.classIndex));
        if (uint64_t(e.records) * classOf(i).recordSize > e.size)
            return Error::fail(file + ": entry " + std::to_string(i) + "'s records run past its end");
    }
    return Error::success();
}

int ScriptFile::find(const std::string &name) const {
    for (size_t i = 0; i < _entries.size(); i++)
        if (text::equalsIgnoreCase(_entries[i].name, name))
            return int(i);
    return -1;
}

bool ScriptFile::wholeRecords(size_t index) const {
    return uint64_t(_entries[index].records) * classOf(index).recordSize == _entries[index].size;
}

Error ScriptFile::readExtra(size_t index, std::vector<uint8_t> &out) const {
    if (index >= _entries.size())
        return Error::fail("no entry " + std::to_string(index));
    if (Error err = read(index, out))
        return err;
    out.erase(out.begin(), out.begin() + std::ptrdiff_t(size_t(_entries[index].records) * classOf(index).recordSize));
    return Error::success();
}

Error ScriptFile::readAnimation(size_t index, ScriptAnimation &out) const {
    out = {};
    if (index >= _entries.size())
        return Error::fail("no entry " + std::to_string(index));
    const std::string where = "entry " + std::to_string(index);
    if (classOf(index).name != "Animation" || classOf(index).recordSize != kAnimationRecordSize)
        return Error::fail(where + " isn't an animation");
    std::vector<uint8_t> data;
    if (Error err = read(index, data))
        return err;
    const size_t records = _entries[index].records;
    const char *extra = reinterpret_cast<const char *>(data.data() + records * kAnimationRecordSize);
    out.name.assign(extra, strnlen(extra, data.size() - records * kAnimationRecordSize));

    auto field = [&data](size_t record, size_t f) {
        const uint8_t *p = data.data() + record * kAnimationRecordSize + f * 2;
        return uint16_t(p[0] | p[1] << 8);
    };
    for (size_t r = 0; r < records; r++) {
        const uint16_t kind = field(r, 0);
        const std::string at = where + ", record " + std::to_string(r);
        if (r <= kHeaderLast) {
            if (kind != r)
                return Error::fail(at + ": not the animation's own record " + std::to_string(r));
            if (kind == kLayerCount)
                out.layers = field(r, 1);
            else if (kind == kHeaderField2)
                out.field2 = field(r, 1);
            continue;
        }
        if (kind == kFrame) {
            out.frames.push_back({field(r, 1), field(r, 2), {}, {}});
            continue;
        }
        if (out.frames.empty())
            return Error::fail(at + ": before the first frame");
        AnimationFrame &frame = out.frames.back();
        if (kind == kLayer) {
            AnimationLayerChange change;
            change.layer = field(r, 1);
            if (change.layer >= out.layers)
                return Error::fail(at + ": no layer " + std::to_string(change.layer));
            // The field is the layer's number plus one while it's shown.
            change.shown = field(r, 2) != kLayerEmpty;
            change.x = int16_t(field(r, 3));
            change.y = int16_t(field(r, 4));
            frame.layers.push_back(change);
        } else if (kind == kPicture) {
            if (frame.layers.empty() || !frame.layers.back().shown || frame.layers.back().newPicture)
                return Error::fail(at + ": a picture for no layer");
            frame.layers.back().newPicture = true;
            frame.layers.back().picture = {field(r, 1), field(r, 2)};
        } else if (kind >= kEventFirst && kind <= kEventLast) {
            frame.events.push_back({kind, field(r, 1), field(r, 2)});
        } else {
            return Error::fail(at + ": a record of kind " + std::to_string(kind) + ", not known");
        }
    }
    if (out.frames.empty() || out.frames.back().mark != kAnimationEnd)
        return Error::fail(where + ": its last frame isn't marked as the end");
    return Error::success();
}

int ScriptFile::reference(uint32_t value) const {
    const uint32_t index = 0u - value;
    if (value == 0xffffffffu || index == 0 || index >= _entries.size())
        return -1;
    return int(index);
}

std::string ScriptFile::recordText(size_t index, const std::vector<uint8_t> &data, uint32_t record) const {
    const size_t words = classOf(index).recordSize / 2;
    const size_t start = size_t(record) * words * 2;
    if (start + words * 2 > data.size())
        return {};
    const uint8_t *p = data.data() + start;
    auto word = [p](size_t w) { return uint16_t(p[2 * w] | p[2 * w + 1] << 8); };
    // The fields' sizes aren't known, so a number in 0xf000 to 0xfffe
    // could be taken for a reference; none in Mummy.mms seems to be.
    std::string line;
    for (size_t w = 0; w < words; w++) {
        if (!line.empty())
            line += ' ';
        const int ref = w + 1 < words ? reference(uint32_t(word(w + 1)) << 16 | word(w)) : -1;
        const int ref16 = reference16(word(w));
        if (ref >= 0) {
            line += "@" + _entries[size_t(ref)].name;
            w++;
        } else if (ref16 >= 0) {
            line += "@" + _entries[size_t(ref16)].name;
        } else {
            line += std::to_string(word(w));
        }
    }
    return line;
}

} // namespace reluva::scoobydoo
