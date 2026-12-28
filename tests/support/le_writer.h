// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// 32-bit LE and LX programs made up for tests, laid out as IBM's LX
// description gives them (and LE as docs/common/le.md has it): an MZ stub,
// perhaps after a DOS extender's bytes, the header and its tables, the
// pages, and the non-resident names.

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** An object: its bytes, in pages of the program's page size. */
struct TestLeObject {
    std::vector<uint8_t> data;
    uint32_t size = 0; // in memory; 0: the data's
    uint32_t base = 0;
    uint32_t flags = 0x2005;           // readable, executable, 32-bit
    std::vector<uint16_t> pageKinds{}; // each page's kind; those not given are 0, stored
};

/** What writeLe puts in a program. */
struct TestLe {
    bool lx = false;
    std::vector<uint8_t> extender; // before the program's own stub, as a bound DOS extender is
    // false: no stub of its own, the header right after the extender's bytes
    // (their e_lfanew set by the test), or at the file's start without them
    bool stub = true;
    uint32_t pageSize = 0x1000;
    uint32_t shift = 2; // LX: the page offsets' shift
    std::vector<TestLeObject> objects;
    std::vector<std::vector<uint8_t>> fixups; // each page's records, in page table order
    std::vector<uint8_t> entries;             // the entry table, without the 0 that ends it
    std::string name = "TEST";
    std::vector<std::pair<std::string, uint16_t>> exports; // resident names after the module's
    std::string description;                               // with a non-resident names table, if not empty
    std::vector<std::string> imports;
    // The import procedures' names, one after another from offset 0:
    // leProcedure gives each one's offset.
    std::vector<std::string> procedures;
    uint32_t eipObject = 1;
    uint32_t eip = 0;
    uint32_t espObject = 0;
    uint32_t esp = 0;
    uint16_t cpu = 2;
    uint16_t system = 1;
};

/** A fixup record: an internal one to an object's offset, 32-bit or 16-bit. */
inline std::vector<uint8_t> leFixup(uint8_t source, int16_t at, uint16_t object, uint32_t offset,
                                    bool offset32 = true) {
    std::vector<uint8_t> r = {source, uint8_t(offset32 ? 0x10 : 0), uint8_t(at), uint8_t(uint16_t(at) >> 8),
                              uint8_t(object)};
    if ((source & 0x0f) != 2) {
        r.push_back(uint8_t(offset));
        r.push_back(uint8_t(offset >> 8));
        if (offset32) {
            r.push_back(uint8_t(offset >> 16));
            r.push_back(uint8_t(offset >> 24));
        }
    }
    return r;
}

/** An internal 32-bit one with a list of places. */
inline std::vector<uint8_t> leFixupList(uint8_t source, const std::vector<int16_t> &at, uint16_t object,
                                        uint32_t offset) {
    std::vector<uint8_t> r = {uint8_t(source | 0x20), 0x10,
                              uint8_t(at.size()),     uint8_t(object),
                              uint8_t(offset),        uint8_t(offset >> 8),
                              uint8_t(offset >> 16),  uint8_t(offset >> 24)};
    for (int16_t a : at) {
        r.push_back(uint8_t(a));
        r.push_back(uint8_t(uint16_t(a) >> 8));
    }
    return r;
}

/** One to a module's ordinal (8-bit), or to an entry with a 32-bit additive. */
///@{
inline std::vector<uint8_t> leFixupImport(uint8_t source, int16_t at, uint8_t module, uint8_t ordinal) {
    return {source, 0x81, uint8_t(at), uint8_t(uint16_t(at) >> 8), module, ordinal};
}
inline std::vector<uint8_t> leFixupEntry(uint8_t source, int16_t at, uint8_t ordinal, uint32_t additive) {
    return {source,
            0x27,
            uint8_t(at),
            uint8_t(uint16_t(at) >> 8),
            ordinal,
            uint8_t(additive),
            uint8_t(additive >> 8),
            uint8_t(additive >> 16),
            uint8_t(additive >> 24)};
}
///@}

/** One to a procedure a module exports by name, at `offset` in the import procedures' names. */
inline std::vector<uint8_t> leFixupImportName(uint8_t source, int16_t at, uint8_t module, uint16_t offset) {
    return {source, 0x02, uint8_t(at), uint8_t(uint16_t(at) >> 8), module, uint8_t(offset), uint8_t(offset >> 8)};
}

/** Where `TestLe::procedures[i]` is in the import procedures' names. */
inline uint16_t leProcedure(const TestLe &le, size_t i) {
    size_t at = 0;
    for (size_t k = 0; k < i; ++k)
        at += 1 + le.procedures[k].size();
    return uint16_t(at);
}

/** The file. */
inline std::vector<uint8_t> writeLe(const TestLe &le) {
    using Bytes = std::vector<uint8_t>;
    auto put32 = [](Bytes &b, size_t at, uint32_t v) {
        if (b.size() < at + 4)
            b.resize(at + 4);
        for (int i = 0; i < 4; ++i)
            b[at + i] = uint8_t(v >> (8 * i));
    };
    auto add = [](Bytes &b, const Bytes &more) { b.insert(b.end(), more.begin(), more.end()); };
    auto addName = [](Bytes &b, const std::string &s, uint16_t ordinal) {
        b.push_back(uint8_t(s.size()));
        b.insert(b.end(), s.begin(), s.end());
        b.push_back(uint8_t(ordinal));
        b.push_back(uint8_t(ordinal >> 8));
    };

    Bytes f = le.extender;
    const size_t stub = le.stub ? f.size() : 0;
    if (le.stub) {
        f.resize(stub + 0x40);
        f[stub] = 'M';
        f[stub + 1] = 'Z';
        f[stub + 0x18] = 0x40;
        put32(f, stub + 0x3c, 0x40);
    }
    const size_t h = f.size();
    f.resize(h + 0xb0);
    f[h] = 'L';
    f[h + 1] = le.lx ? 'X' : 'E';
    f[h + 8] = uint8_t(le.cpu);
    f[h + 0x0a] = uint8_t(le.system);
    const auto here = [&](size_t field) { put32(f, h + field, uint32_t(f.size() - h)); };

    // Each object's pages, in the file's order.
    struct PageOut {
        Bytes data;
        uint16_t kind = 0;
    };
    std::vector<PageOut> pages;
    std::vector<std::pair<uint32_t, uint32_t>> objectPages; // first from 1, count
    for (const TestLeObject &o : le.objects) {
        const uint32_t first = uint32_t(pages.size()) + 1;
        for (size_t at = 0, k = 0; at < o.data.size(); at += le.pageSize, ++k) {
            PageOut p;
            p.data.assign(o.data.begin() + long(at), o.data.begin() + long(std::min(o.data.size(), at + le.pageSize)));
            p.kind = k < o.pageKinds.size() ? o.pageKinds[k] : 0;
            pages.push_back(std::move(p));
        }
        objectPages.push_back({first, uint32_t(pages.size()) + 1 - first});
    }
    // LE's pages are a page size apart: all but the last are whole.
    if (!le.lx)
        for (size_t i = 0; i + 1 < pages.size(); ++i)
            pages[i].data.resize(le.pageSize, 0);
    put32(f, h + 0x14, uint32_t(pages.size()));
    put32(f, h + 0x18, le.eipObject);
    put32(f, h + 0x1c, le.eip);
    put32(f, h + 0x20, le.espObject);
    put32(f, h + 0x24, le.esp);
    put32(f, h + 0x28, le.pageSize);
    put32(f, h + 0x2c, le.lx ? le.shift : (pages.empty() ? 0 : uint32_t(pages.back().data.size())));

    here(0x40);
    put32(f, h + 0x44, uint32_t(le.objects.size()));
    for (size_t i = 0; i < le.objects.size(); ++i) {
        const TestLeObject &o = le.objects[i];
        const size_t at = f.size();
        put32(f, at, o.size ? o.size : uint32_t(o.data.size()));
        put32(f, at + 4, o.base);
        put32(f, at + 8, o.flags);
        put32(f, at + 12, objectPages[i].first);
        put32(f, at + 16, objectPages[i].second);
        put32(f, at + 20, 0);
    }
    here(0x48);
    const size_t pageTable = f.size();
    f.resize(pageTable + pages.size() * (le.lx ? 8 : 4));

    here(0x58);
    addName(f, le.name, 0);
    for (const auto &[name, ordinal] : le.exports)
        addName(f, name, ordinal);
    f.push_back(0);
    here(0x5c);
    add(f, le.entries);
    f.push_back(0);

    here(0x68);
    uint32_t records = 0;
    for (size_t i = 0; i <= pages.size(); ++i) {
        put32(f, f.size(), records);
        if (i < le.fixups.size())
            records += uint32_t(le.fixups[i].size());
    }
    here(0x6c);
    for (const Bytes &r : le.fixups)
        add(f, r);
    here(0x70);
    put32(f, h + 0x74, uint32_t(le.imports.size()));
    for (const std::string &m : le.imports) {
        f.push_back(uint8_t(m.size()));
        f.insert(f.end(), m.begin(), m.end());
    }
    here(0x78);
    for (const std::string &p : le.procedures) {
        f.push_back(uint8_t(p.size()));
        f.insert(f.end(), p.begin(), p.end());
    }
    f.push_back(0);

    // The pages, from 16 bytes on; LX's at multiples of the shift's unit.
    f.resize((f.size() + 15) & ~size_t(15));
    put32(f, h + 0x80, uint32_t(f.size() - stub));
    const size_t dataPages = f.size();
    for (size_t i = 0; i < pages.size(); ++i) {
        const size_t unit = le.lx ? size_t(1) << le.shift : 1;
        f.resize((f.size() + unit - 1) / unit * unit);
        const size_t entry = pageTable + i * (le.lx ? 8 : 4);
        if (le.lx) {
            put32(f, entry, uint32_t((f.size() - dataPages) >> le.shift));
            f[entry + 4] = uint8_t(pages[i].data.size());
            f[entry + 5] = uint8_t(pages[i].data.size() >> 8);
            f[entry + 6] = uint8_t(pages[i].kind);
        } else {
            const uint32_t n = uint32_t(i + 1);
            f[entry] = uint8_t(n >> 16);
            f[entry + 1] = uint8_t(n >> 8);
            f[entry + 2] = uint8_t(n);
            f[entry + 3] = uint8_t(pages[i].kind);
        }
        add(f, pages[i].data);
    }
    if (!le.description.empty()) {
        put32(f, h + 0x88, uint32_t(f.size() - stub));
        const size_t start = f.size();
        addName(f, le.description, 0);
        f.push_back(0);
        put32(f, h + 0x8c, uint32_t(f.size() - start));
    }
    return f;
}

} // namespace reluva::test
