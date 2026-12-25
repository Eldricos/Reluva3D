// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// 32-bit Windows DLLs and programs (PE) made up for tests: one section with
// the code, then the import and export tables a loader reads.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <numeric>
#include <string>
#include <utility>
#include <vector>

namespace reluva::test {

/** A function imported: by name, or by ordinal if the name is empty. */
struct PeImport {
    std::string name;
    uint16_t ordinal = 0;
};

/** A DLL or a program. Its one section is at RVA 0x1000, its data at 0x200 in the file. */
struct TestPe {
    uint32_t base = 0x10000000;
    bool dll = true;           // a program has its relocations stripped, as most programs of the time did
    std::vector<uint8_t> code; // at the section's start
    uint32_t entry = 0;        // the entry point's RVA; 0, none
    std::vector<std::pair<std::string, std::vector<PeImport>>> imports;
    std::string exportName;                                // the DLL's own name, in its export directory
    std::vector<std::pair<std::string, uint32_t>> exports; // names and RVAs, ordinals from 1 in this order
};

/** The file. */
inline std::vector<uint8_t> buildPe(const TestPe &pe) {
    constexpr uint32_t kRva = 0x1000;
    constexpr size_t kHeaders = 0x200;
    const auto put16 = [](std::vector<uint8_t> &b, size_t at, uint32_t v) {
        b[at] = uint8_t(v);
        b[at + 1] = uint8_t(v >> 8);
    };
    const auto put32 = [&](std::vector<uint8_t> &b, size_t at, uint32_t v) {
        put16(b, at, v & 0xffff);
        put16(b, at + 2, v >> 16);
    };
    std::vector<uint8_t> s = pe.code; // the section
    const auto here = [&] { return kRva + uint32_t(s.size()); };
    const auto grow = [&](size_t n) {
        const uint32_t at = here();
        s.resize(s.size() + n);
        return at;
    };
    const auto text = [&](const std::string &t) {
        const uint32_t at = here();
        s.insert(s.end(), t.begin(), t.end());
        s.push_back(0);
        return at;
    };

    // Each DLL's descriptor (with an empty one to end them), lookup table
    // and address table, which the loader fills.
    s.resize((s.size() + 3) & ~size_t(3));
    const uint32_t imports = pe.imports.empty() ? 0 : grow(20 * (pe.imports.size() + 1));
    for (size_t d = 0; d < pe.imports.size(); ++d) {
        const auto &[dll, functions] = pe.imports[d];
        const uint32_t lookup = grow(4 * (functions.size() + 1));
        const uint32_t iat = grow(4 * (functions.size() + 1));
        for (size_t f = 0; f < functions.size(); ++f) {
            uint32_t entry = 0x80000000u | functions[f].ordinal;
            if (!functions[f].name.empty()) {
                s.resize((s.size() + 1) & ~size_t(1));
                entry = grow(2); // the hint, 0
                text(functions[f].name);
            }
            put32(s, lookup - kRva + 4 * f, entry);
            put32(s, iat - kRva + 4 * f, entry);
        }
        const size_t descriptor = imports - kRva + 20 * d;
        put32(s, descriptor, lookup);
        put32(s, descriptor + 12, text(dll));
        put32(s, descriptor + 16, iat);
    }

    uint32_t exports = 0;
    uint32_t exportsSize = 0;
    if (!pe.exportName.empty() || !pe.exports.empty()) {
        s.resize((s.size() + 3) & ~size_t(3));
        exports = grow(40);
        const auto count = uint32_t(pe.exports.size());
        const uint32_t addresses = grow(4 * count);
        const uint32_t names = grow(4 * count);
        const uint32_t ordinals = grow(2 * count);
        // The names in order, as Windows looks them up by halves.
        std::vector<uint32_t> order(count);
        std::iota(order.begin(), order.end(), 0u);
        std::stable_sort(order.begin(), order.end(),
                         [&](uint32_t a, uint32_t b) { return pe.exports[a].first < pe.exports[b].first; });
        for (uint32_t i = 0; i < count; ++i) {
            put32(s, addresses - kRva + 4 * i, pe.exports[i].second);
            put32(s, names - kRva + 4 * i, text(pe.exports[order[i]].first));
            put16(s, ordinals - kRva + 2 * i, order[i]);
        }
        const size_t e = exports - kRva;
        put32(s, e + 12, text(pe.exportName));
        put32(s, e + 16, 1); // the first ordinal
        put32(s, e + 20, count);
        put32(s, e + 24, count);
        put32(s, e + 28, addresses);
        put32(s, e + 32, names);
        put32(s, e + 36, ordinals);
        exportsSize = here() - exports;
    }

    const auto size = uint32_t(s.size());
    s.resize((s.size() + 0x1ff) & ~size_t(0x1ff));
    std::vector<uint8_t> f(kHeaders, 0);
    f[0] = 'M';
    f[1] = 'Z';
    put32(f, 0x3c, 0x40);
    put32(f, 0x40, 0x00004550); // "PE\0\0"
    const size_t coff = 0x44;
    put16(f, coff, 0x14c); // i386
    put16(f, coff + 2, 1); // a section
    put16(f, coff + 16, 224);
    put16(f, coff + 18, pe.dll ? 0x2102 : 0x0103); // a DLL; or a program without relocations
    const size_t opt = coff + 20;
    put16(f, opt, 0x10b); // PE32
    put32(f, opt + 16, pe.entry);
    put32(f, opt + 28, pe.base);
    put32(f, opt + 32, 0x1000); // section alignment
    put32(f, opt + 36, 0x200);  // file alignment
    put32(f, opt + 56, kRva + ((size + 0xfff) & ~0xfffu));
    put32(f, opt + 60, kHeaders);
    put16(f, opt + 68, 2); // a Windows program
    put32(f, opt + 92, 16);
    put32(f, opt + 96, exports);
    put32(f, opt + 100, exportsSize);
    put32(f, opt + 104, imports);
    put32(f, opt + 108, imports ? uint32_t(20 * (pe.imports.size() + 1)) : 0);
    const size_t section = opt + 224;
    f[section] = '.';
    f[section + 1] = 't';
    f[section + 2] = 'e';
    f[section + 3] = 'x';
    f[section + 4] = 't';
    put32(f, section + 8, size);
    put32(f, section + 12, kRva);
    put32(f, section + 16, uint32_t(s.size()));
    put32(f, section + 20, kHeaders);
    put32(f, section + 36, 0xe0000060); // code and data, run, read and written
    f.insert(f.end(), s.begin(), s.end());
    return f;
}

} // namespace reluva::test
