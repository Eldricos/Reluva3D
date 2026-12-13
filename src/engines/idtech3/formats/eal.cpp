// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/idtech3/formats/eal.h"

#include "common/bytes.h"

#include <cstring>
#include <map>
#include <span>

namespace reluva::idtech3 {

namespace {

using Bytes = std::span<const uint8_t>;

constexpr size_t kListenerSize = 112; // EAXLISTENERPROPERTIES
constexpr size_t kMaterialSize = 16;
constexpr size_t kNameSize = 32;
constexpr size_t kNodeSize = 44;
constexpr size_t kLeafSize = 8;
constexpr size_t kBoxSize = 28;

float readFloat(const uint8_t *p) {
    const uint32_t bits = readLE32(p);
    float f = 0;
    std::memcpy(&f, &bits, 4);
    return f;
}

int32_t readInt(const uint8_t *p) {
    return int32_t(readLE32(p));
}

// A chunk's tag and its bytes, in the order EaxMan.dll's walker meets them
// (it never pads odd sizes).
std::multimap<uint32_t, Bytes> chunks(Bytes data) {
    std::multimap<uint32_t, Bytes> out;
    size_t p = 0;
    while (p + 8 <= data.size()) {
        const uint32_t size = readLE32(&data[p + 4]);
        if (size > data.size() - p - 8)
            break;
        out.emplace(readLE32(&data[p]), data.subspan(p + 8, size));
        p += 8 + size;
    }
    return out;
}

const Bytes *find(const std::multimap<uint32_t, Bytes> &in, uint32_t tag) {
    const auto it = in.find(tag);
    return it == in.end() ? nullptr : &it->second;
}

// A LIST chunk's sub-chunks, by the list's type.
std::map<uint32_t, std::multimap<uint32_t, Bytes>> lists(const std::multimap<uint32_t, Bytes> &top) {
    std::map<uint32_t, std::multimap<uint32_t, Bytes>> out;
    const auto [from, to] = top.equal_range(tagLE('L', 'I', 'S', 'T'));
    for (auto it = from; it != to; ++it)
        if (it->second.size() >= 4)
            out.emplace(readLE32(it->second.data()), chunks(it->second.subspan(4)));
    return out;
}

audio::ReverbSettings listener(const uint8_t *p) {
    audio::ReverbSettings s;
    s.environment = readLE32(p);
    s.environmentSize = readFloat(p + 4);
    s.diffusion = readFloat(p + 8);
    s.room = readInt(p + 12);
    s.roomHF = readInt(p + 16);
    s.roomLF = readInt(p + 20);
    s.decayTime = readFloat(p + 24);
    s.decayHFRatio = readFloat(p + 28);
    s.decayLFRatio = readFloat(p + 32);
    s.reflections = readInt(p + 36);
    s.reflectionsDelay = readFloat(p + 40);
    for (int i = 0; i < 3; ++i)
        s.reflectionsPan[i] = readFloat(p + 44 + 4 * i);
    s.reverb = readInt(p + 56);
    s.reverbDelay = readFloat(p + 60);
    for (int i = 0; i < 3; ++i)
        s.reverbPan[i] = readFloat(p + 64 + 4 * i);
    s.echoTime = readFloat(p + 76);
    s.echoDepth = readFloat(p + 80);
    s.modulationTime = readFloat(p + 84);
    s.modulationDepth = readFloat(p + 88);
    s.airAbsorptionHF = readFloat(p + 92);
    s.hfReference = readFloat(p + 96);
    s.lfReference = readFloat(p + 100);
    s.roomRolloffFactor = readFloat(p + 104);
    s.flags = readLE32(p + 108);
    return s;
}

EalFile::Material material(const uint8_t *p) {
    return {readInt(p), readFloat(p + 4), readFloat(p + 8), readLE32(p + 12)};
}

Vec3f vector(const uint8_t *p) {
    return {readFloat(p), readFloat(p + 4), readFloat(p + 8)};
}

// A list's entry count; 0 when it has none, which the DLL takes as no list.
uint32_t count(const std::multimap<uint32_t, Bytes> &list) {
    const Bytes *num = find(list, tagLE('n', 'u', 'm', ' '));
    return num && num->size() >= 4 ? readLE32(num->data()) : 0;
}

// The records of a list's `tag`, if there are `n` of `size` bytes.
const uint8_t *records(const std::multimap<uint32_t, Bytes> &list, uint32_t tag, uint32_t n, size_t size) {
    const Bytes *b = find(list, tag);
    return b && b->size() / size >= n ? b->data() : nullptr;
}

std::string name(const uint8_t *p) {
    return {reinterpret_cast<const char *>(p), strnlen(reinterpret_cast<const char *>(p), kNameSize)};
}

class Reader {
public:
    explicit Reader(Bytes data) : _data(data) {}
    bool has(size_t n) const { return _pos <= _data.size() && n <= _data.size() - _pos; }
    const uint8_t *take(size_t n) {
        const uint8_t *p = &_data[_pos];
        _pos += n;
        return p;
    }
    int32_t integer() { return readInt(take(4)); }

private:
    Bytes _data;
    size_t _pos = 0;
};

// Counts are checked against what's left before anything is sized by them.
bool geometry(Bytes data, EalFile &out) {
    Reader r(data);
    if (!r.has(20))
        return false;
    const int32_t instances = r.integer();
    const int32_t rooms = r.integer();
    out.root = r.integer();
    const int32_t nodeCount = r.integer();
    const int32_t leafCount = r.integer();
    if (instances < 0 || rooms < 0 || nodeCount < 0 || leafCount < 0)
        return false;
    // The instances (sound sources placed in the level) are the authoring
    // tool's; the game never asks for them.
    if (!r.has(size_t(instances) * 16))
        return false;
    r.take(size_t(instances) * 16);
    if (!r.has(size_t(rooms) * 8))
        return false;
    for (int32_t i = 0; i < rooms; ++i)
        out.roomEnvironments.push_back(r.integer());
    r.take(size_t(rooms) * 4); // a column the DLL skips
    const size_t width = size_t(rooms) + 1;
    if (!r.has(width * width * 4))
        return false;
    for (size_t i = 0; i < width * width; ++i)
        out.roomMaterials.push_back(r.integer());
    if (!r.has(size_t(nodeCount) * kNodeSize))
        return false;
    for (int32_t i = 0; i < nodeCount; ++i) {
        const uint8_t *p = r.take(kNodeSize);
        out.nodes.push_back({vector(p), vector(p + 12), readInt(p + 24), readInt(p + 28)});
    }
    if (!r.has(size_t(leafCount) * kLeafSize))
        return false;
    for (int32_t i = 0; i < leafCount; ++i)
        out.leafRooms.push_back(readInt(r.take(kLeafSize) + 4));
    if (!r.has(4))
        return false;
    const int32_t boxCount = r.integer();
    if (boxCount < 0 || !r.has(size_t(boxCount) * kBoxSize))
        return false;
    for (int32_t i = 0; i < boxCount; ++i) {
        const uint8_t *p = r.take(kBoxSize);
        out.boxes.push_back({readInt(p), vector(p + 4), vector(p + 16)});
    }
    return true;
}

} // namespace

bool parseEal(const std::vector<uint8_t> &data, EalFile &out) {
    out = {};
    if (data.size() < 12 || readLE32(data.data()) != tagLE('R', 'I', 'F', 'F') ||
        readLE32(&data[8]) != tagLE('e', 'a', 'l', ' '))
        return false;
    const auto top = chunks(Bytes(data).subspan(12));
    const Bytes *major = find(top, tagLE('m', 'a', 'j', 'v'));
    const Bytes *minor = find(top, tagLE('m', 'i', 'n', 'v'));
    if (!major || !minor || major->size() < 4 || minor->size() < 4 || readLE32(major->data()) != 3 ||
        readLE32(minor->data()) != 0)
        return false;
    if (const Bytes *b = find(top, tagLE('g', 'd', 'f', 'm')); b && b->size() >= 12) {
        out.diffractionLevel = readInt(b->data());
        out.diffractionLFRatio = readFloat(b->data() + 4);
        out.diffractionAngle = readInt(b->data() + 8);
    }
    if (const Bytes *b = find(top, tagLE('d', 'e', 'n', 'v')); b && b->size() >= kListenerSize)
        out.defaultEnvironment = listener(b->data());
    if (const Bytes *b = find(top, tagLE('d', 'm', 'a', 't')); b && b->size() >= kMaterialSize)
        out.defaultMaterial = material(b->data());

    const auto all = lists(top);
    if (const auto it = all.find(tagLE('e', 'n', 'v', 'p')); it != all.end()) {
        const uint32_t n = count(it->second);
        const uint8_t *names = records(it->second, tagLE('n', 'a', 'm', 's'), n, kNameSize);
        const uint8_t *values = records(it->second, tagLE('l', 'i', 's', 'p'), n, kListenerSize);
        if (n && (!names || !values))
            return false;
        for (uint32_t i = 0; i < n; ++i)
            out.environments.push_back({name(names + i * kNameSize), listener(values + i * kListenerSize)});
    }
    if (const auto it = all.find(tagLE('m', 'a', 't', 'p')); it != all.end()) {
        const uint32_t n = count(it->second);
        const uint8_t *values = records(it->second, tagLE('m', 'a', 't', 'a'), n, kMaterialSize);
        if (n && !values)
            return false;
        for (uint32_t i = 0; i < n; ++i)
            out.materials.push_back(material(values + i * kMaterialSize));
    }
    if (const auto it = all.find(tagLE('g', 'e', 'm', 'p')); it != all.end() && count(it->second) > 0) {
        const Bytes *sets = find(it->second, tagLE('g', 'e', 'm', 'a'));
        if (!sets || !geometry(*sets, out))
            return false;
    }
    return true;
}

} // namespace reluva::idtech3
