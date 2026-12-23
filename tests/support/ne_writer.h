// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// 16-bit Windows executables (NE) made up for tests.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace reluva::test {

using Bytes = std::vector<uint8_t>;

inline void add16(Bytes &b, uint32_t v) {
    b.push_back(uint8_t(v));
    b.push_back(uint8_t(v >> 8));
}
inline void set16(Bytes &b, size_t at, size_t v) {
    b[at] = uint8_t(v);
    b[at + 1] = uint8_t(v >> 8);
}
inline void addName(Bytes &b, std::string_view s) {
    b.push_back(uint8_t(s.size()));
    b.insert(b.end(), s.begin(), s.end());
}

/** A relocation, as the file has it. */
struct Fixup {
    int source = 0;
    int target = 0; // with 4 for additive
    uint16_t offset = 0;
    uint16_t first = 0;
    uint16_t second = 0;
};
/** A segment, and its relocations. */
struct TestSegment {
    Bytes data;
    uint16_t flags = 0; // 1: data, 8: iterated
    std::vector<Fixup> fixups{};
    uint16_t memorySize = 0; // 0: the data's
};
/** A resource, its type and itself by number. */
struct TestResource {
    uint16_t type = 0;
    uint16_t id = 0;
    Bytes data;
};
/** A module; one that isn't a library has its stack in its automatic data segment. */
struct TestModule {
    std::string name;
    uint16_t flags = 0;
    std::vector<TestSegment> segments;
    std::vector<std::string> imports; // modules
    std::string importedName;         // at 1 in the names
    Bytes entries;                    // the entry table
    std::vector<std::pair<std::string, uint16_t>> exports;
    uint16_t autoData = 0;
    uint16_t heap = 0;
    uint16_t stack = 0;
    uint16_t start = 0; // in segment 1
    std::vector<TestResource> resources;
};

/** The file. */
inline Bytes buildNe(const TestModule &m) {
    constexpr size_t kNe = 0x40;
    constexpr size_t kUnit = 16;
    Bytes f(kNe + 0x40);
    f[0] = 'M';
    f[1] = 'Z';
    f[0x3c] = kNe;
    f[kNe] = 'N';
    f[kNe + 1] = 'E';
    f[kNe + 0x36] = 2;
    const auto here = [&](size_t field) { set16(f, kNe + field, f.size() - kNe); };
    set16(f, kNe + 0x0c, m.flags);
    set16(f, kNe + 0x0e, m.autoData);
    set16(f, kNe + 0x10, m.heap);
    set16(f, kNe + 0x12, m.stack);
    set16(f, kNe + 0x14, m.start);
    set16(f, kNe + 0x16, 1);
    set16(f, kNe + 0x1a, m.flags & 0x8000 ? 0 : m.autoData);
    set16(f, kNe + 0x1c, m.segments.size());
    set16(f, kNe + 0x1e, m.imports.size());
    set16(f, kNe + 0x32, 4);
    here(0x22);
    const size_t table = f.size();
    f.resize(table + m.segments.size() * 8);
    // Each resource with its type by itself: a type, how many, and where they
    // are, in units.
    constexpr size_t kPerResource = 20;
    const size_t resources = f.size();
    here(0x24);
    if (!m.resources.empty()) {
        add16(f, 4);
        for (const TestResource &r : m.resources) {
            add16(f, r.type | 0x8000u);
            add16(f, 1);
            f.resize(f.size() + 10);
            add16(f, r.id | 0x8000u);
            f.resize(f.size() + 4);
        }
        add16(f, 0);
    }
    here(0x26);
    addName(f, m.name);
    add16(f, 0);
    for (const auto &[name, ordinal] : m.exports) {
        addName(f, name);
        add16(f, ordinal);
    }
    f.push_back(0);
    Bytes names = {0};
    if (!m.importedName.empty())
        addName(names, m.importedName);
    here(0x28);
    for (const std::string &module : m.imports) {
        add16(f, uint32_t(names.size()));
        addName(names, module);
    }
    here(0x2a);
    f.insert(f.end(), names.begin(), names.end());
    here(0x04);
    set16(f, kNe + 0x06, m.entries.size());
    f.insert(f.end(), m.entries.begin(), m.entries.end());
    for (size_t i = 0; i < m.segments.size(); ++i) {
        const TestSegment &s = m.segments[i];
        f.resize((f.size() + kUnit - 1) / kUnit * kUnit);
        set16(f, table + i * 8, f.size() / kUnit);
        set16(f, table + i * 8 + 2, s.data.size());
        set16(f, table + i * 8 + 4, s.flags | (s.fixups.empty() ? 0u : 0x100u));
        set16(f, table + i * 8 + 6, s.memorySize ? s.memorySize : s.data.size());
        f.insert(f.end(), s.data.begin(), s.data.end());
        if (s.fixups.empty())
            continue;
        add16(f, uint32_t(s.fixups.size()));
        for (const Fixup &x : s.fixups) {
            f.push_back(uint8_t(x.source));
            f.push_back(uint8_t(x.target));
            add16(f, x.offset);
            add16(f, x.first);
            add16(f, x.second);
        }
    }
    for (size_t i = 0; i < m.resources.size(); ++i) {
        const Bytes &data = m.resources[i].data;
        const size_t entry = resources + 2 + i * kPerResource + 8;
        f.resize((f.size() + kUnit - 1) / kUnit * kUnit);
        set16(f, entry, f.size() / kUnit);
        set16(f, entry + 2, (data.size() + kUnit - 1) / kUnit);
        f.insert(f.end(), data.begin(), data.end());
    }
    if (!m.resources.empty())
        f.resize((f.size() + kUnit - 1) / kUnit * kUnit);
    return f;
}

} // namespace reluva::test
