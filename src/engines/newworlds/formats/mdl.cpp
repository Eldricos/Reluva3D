// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#include "engines/newworlds/formats/mdl.h"
#include "engines/newworlds/formats/bytes.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace reluva::newworlds {

namespace {

constexpr size_t kNameSize = 32;
constexpr size_t kEntrySize = kNameSize + 4; // name, then a u32 value
constexpr uint32_t kMaxEntries = 4096;

struct Reader : bytes::Reader {
    std::string name(size_t o) const {
        std::string s;
        for (size_t i = 0; i < kNameSize && d[o + i]; ++i)
            s += char(d[o + i]);
        return s;
    }
    // A plausible name: 1-31 printable characters starting with a letter.
    bool isName(size_t o) const {
        if (!has(o, kNameSize))
            return false;
        const std::string s = name(o);
        if (s.empty() || s.size() >= kNameSize || !std::isalpha(static_cast<unsigned char>(s[0])))
            return false;
        for (char c : s)
            if (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) > 126)
                return false;
        return true;
    }
};

// Entries (name, u32 value) up to one named "terminate".
Error readEntries(const Reader &r, size_t &p, std::vector<MdlModel::Name> &out) {
    for (uint32_t i = 0; i <= kMaxEntries; ++i) {
        if (!r.has(p, kEntrySize))
            return Error::fail("model ends inside a name list");
        MdlModel::Name n{r.name(p), int32_t(r.u32(p + kNameSize))};
        p += kEntrySize;
        if (n.name == "terminate")
            return Error::success();
        out.push_back(std::move(n));
    }
    return Error::fail("name list without an end");
}

} // namespace

// Layout: char[32] title; four lists, each a u32 count and entries (char[32]
// name, u32 value) up to "terminate"; after the first list there can be
// leftovers (memory addresses) when its count is larger than the entries
// written, so the next list is found by its count and first name; then
// (usually) u32 0, the state count and the states as entries (their names;
// an unnamed state leaves the list empty).
Error parseMdl(const std::vector<uint8_t> &data, MdlModel &out) {
    out = MdlModel{};
    const Reader r{{data}};
    if (!r.has(0, kNameSize + 4))
        return Error::fail("model too small");
    out.title = r.name(0);
    size_t p = kNameSize;
    std::vector<MdlModel::Name> *lists[4] = {&out.parts, &out.points, &out.places, &out.animated};
    for (int t = 0; t < 4; ++t) {
        if (t == 1) {
            // Skip leftovers: find a count followed by a name or an empty list.
            size_t q = p;
            while (r.has(q, 4 + kEntrySize) && !(r.u32(q) <= kMaxEntries && r.isName(q + 4)))
                q += 4;
            if (!r.has(q, 4 + kEntrySize))
                return Error::fail("second name list not found after " + std::to_string(p));
            p = q;
        }
        if (!r.has(p, 4))
            return Error::fail("model ends before name list " + std::to_string(t));
        p += 4; // the count, which can include deleted entries
        if (Error err = readEntries(r, p, *lists[t]))
            return err;
    }
    // Usually a u32 0 before the state count (not in crewman or conbee).
    if (!r.isName(p + 4) && r.isName(p + 8))
        p += 4;
    if (!r.has(p, 4))
        return Error::fail("model ends before its states");
    const uint32_t stateCount = r.u32(p);
    p += 4;
    if (stateCount > kMaxEntries)
        return Error::fail("model has " + std::to_string(stateCount) + " states");
    // The states; the list ends at "terminate" or after the count (karazi
    // has no "terminate" after its one state).
    for (uint32_t i = 0; i < stateCount; ++i) {
        if (!r.has(p, kEntrySize))
            return Error::fail("model ends inside its states");
        const std::string name = r.name(p);
        p += kEntrySize;
        if (name == "terminate")
            break;
        out.states.push_back(name);
    }
    // Animated models: after the states, u32 count, pairs of numbers (part
    // and node?) and a few values, then the reference pose, one transform per
    // animated part; found by its first position chunk.
    if (!out.animated.empty()) {
        for (size_t q = p; r.has(q, kTransformSize * out.animated.size()); ++q) {
            PartTransform t;
            if (!readTransform(data, q, t) || std::fabs(t.scale - 1) > 0.01f)
                continue;
            for (size_t i = 0; i < out.animated.size(); ++i) {
                if (!readTransform(data, q + i * kTransformSize, t))
                    return Error::fail("reference pose at " + std::to_string(q) + " ends after " + std::to_string(i));
                out.reference.push_back(t);
            }
            break;
        }
    }
    return Error::success();
}

std::vector<int> mdlSlotLayers(const std::vector<uint8_t> &data, size_t slots) {
    std::vector<int> out;
    const size_t words = data.size() / 4;
    if (slots == 0 || words < slots + 2)
        return out;
    auto word = [&](size_t i) {
        const size_t at = (words - i) * 4; // i words from the end
        return uint32_t(data[at]) | uint32_t(data[at + 1]) << 8 | uint32_t(data[at + 2]) << 16 |
               uint32_t(data[at + 3]) << 24;
    };
    if (word(slots + 2) != slots || word(slots + 1) != 1)
        return out;
    for (size_t k = slots; k >= 1; --k) {
        const int v = int(int32_t(word(k)));
        if (v < -1 || v > 2)
            return {};
        out.push_back(v);
    }
    return out;
}

std::vector<MdlMaterial> mdlMaterials(const std::vector<uint8_t> &data, size_t slots) {
    auto word = [&](size_t at) {
        return uint32_t(data[at]) | uint32_t(data[at + 1]) << 8 | uint32_t(data[at + 2]) << 16 |
               uint32_t(data[at + 3]) << 24;
    };
    auto real = [&](size_t at) {
        const uint32_t bits = word(at);
        float f;
        std::memcpy(&f, &bits, sizeof f);
        return f;
    };
    // One record at r: a texture or a colour; false if it isn't one.
    auto record = [&](size_t r, MdlMaterial &m) {
        if (r + 16 > data.size())
            return false;
        m.kind = word(r);
        if (m.kind == 8 || m.kind == 9) {
            // Three components, each 0 or an ordinary float up to 1 (small
            // integers read as floats are denormal: not a colour), not all
            // near black.
            float most = 0;
            for (size_t i = 0; i < 3; ++i) {
                m.colour[i] = real(r + 4 + 4 * i);
                if (!(m.colour[i] == 0 || (m.colour[i] >= 1e-4f && m.colour[i] <= 1.0001f)))
                    return false;
                most = std::max(most, m.colour[i]);
            }
            m.textureSet = 0;
            return most >= 0.01f;
        }
        m.textureSet = word(r + 12);
        m.env = m.kind == kMdlEnvironmentMap || m.kind == kMdlFixedEnvironmentMap;
        m.envSet = m.kind == kMdlFixedEnvironmentMap ? m.textureSet : 0;
        if (m.kind == kMdlAnimatedSheet) {
            if (r + 40 > data.size())
                return false;
            m.columns = word(r + 16), m.rows = word(r + 20);
            if (m.columns < 1 || m.columns > 16 || m.rows < 1 || m.rows > 16)
                return false;
        }
        return m.kind > 0 && m.kind < 0x40 && word(r + 4) == 0 && word(r + 8) == 0 && m.textureSet != 0 &&
               (m.textureSet >> 24) < 24;
    };
    // A record's length: the environment map's and the animated sheet's
    // are longer.
    auto size = [](const MdlMaterial &m) -> size_t {
        return m.kind == kMdlEnvironmentMap        ? 28
               : m.kind == kMdlFixedEnvironmentMap ? 24
               : m.kind == kMdlAnimatedSheet       ? 40
                                                   : 16;
    };
    std::vector<MdlMaterial> out;
    if (slots == 0 || slots > 64)
        return out;
    // (Every second byte: a state's list follows its copy of the model's
    // geometry, which ends on a 2-byte boundary, so in about half the
    // model descriptions, ptank's, fedapcwt's and fedapc's among them, the list
    // lies 2 past a multiple of 4. Reluva had looked at multiples of 4
    // alone, found only the low-detail state's list, and guessed those
    // vehicles' textures by name, without their glow and reflections.)
    for (size_t at = 0; at + 4 + 16 <= data.size(); at += 2) {
        const uint32_t count = word(at);
        if (count < slots || count > 16)
            continue;
        out.clear();
        size_t r = at + 4;
        bool ok = true;
        for (uint32_t k = 0; k < count && ok; ++k) {
            MdlMaterial m;
            if (record(r, m)) {
                out.push_back(m);
                r += size(m);
                continue;
            }
            // A layered material: a type (1 or 2; 0x16 for the flat tiles'
            // and concrete's) and the number of layers after the first,
            // then its layers. A lone 3, one word, heads an animated sheet.
            if (r + 8 > data.size()) {
                ok = false;
                break;
            }
            const uint32_t type = word(r);
            uint32_t more = word(r + 4);
            if (type == 3 && more == kMdlAnimatedSheet)
                more = 0, r -= 4;
            ok = (type == 1 || type == 2 || type == 3 || type == 0x16) && more <= 4;
            r += 8;
            MdlMaterial taken;
            bool any = false;
            bool env = false;
            for (uint32_t l = 0; l <= more && ok; ++l) {
                MdlMaterial layer;
                ok = record(r, layer);
                r += size(layer);
                if (ok && layer.env)
                    env = true, taken.envSet = layer.envSet;
                if (ok && !layer.env && any && layer.kind == kMdlUnlitTexture && !taken.glowSet)
                    taken.glowSet = layer.textureSet;
                else if (ok && !layer.env && !any) {
                    const uint32_t envSet = taken.envSet;
                    taken = layer, any = true, taken.envSet = envSet;
                }
            }
            ok = ok && any;
            taken.env = env;
            taken.layered = type != 3;
            if (ok)
                out.push_back(taken);
        }
        if (ok)
            return out;
    }
    out.clear();
    return out;
}

} // namespace reluva::newworlds
