// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 The Reluva contributors

#pragma once

// 32-bit Windows images (PE32) made up for tests, laid out as the PE/COFF
// specification gives them: imports by name, code, exports (forwarders
// among them), and a version resource.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <optional>
#include <vector>

namespace reluva::test {

/** What writePe puts in an image. */
struct TestPe {
    bool dll = true;
    uint32_t base = 0x10000000; // where it asks to be; elsewhere if that's taken, as nothing marks it fixed
    // The DLLs it imports from, each with the functions it takes by name.
    std::vector<std::pair<std::string, std::vector<std::string>>> imports;
    // Code, in a .text section of its own, for the exports to point into.
    std::vector<uint8_t> code;
    /** A function the image exports. */
    struct Export {
        std::string name; // empty: by its ordinal alone
        uint32_t ordinal = 1;
        uint32_t offset = 0;   // into `code`
        std::string forwarder; // in its place, "DLL.Function" or "DLL.#12"
    };
    // Ordinals from 1 to the largest given; those not given are empty.
    std::vector<Export> exports;
    std::string exportName = "test.dll";
    // An RT_VERSION resource, number 1 in language 0x0409, if not empty.
    std::vector<uint8_t> version;
    uint32_t versionType = 16; // its type: 24 makes it an RT_MANIFEST
    uint32_t stackReserve = 0; // SizeOfStackReserve and SizeOfStackCommit
    uint32_t stackCommit = 0;
    bool largeAddressAware = false; // IMAGE_FILE_LARGE_ADDRESS_AWARE
    // Into `code`, where a program starts (AddressOfEntryPoint); none if not set.
    std::optional<uint32_t> entry;
    // Into `code`, the 32-bit addresses a loader relocates (IMAGE_REL_BASED_HIGHLOW).
    std::vector<uint32_t> relocations;
};

/**
 * The image: its headers, then .idata at RVA 0x1000 if it imports, then
 * .text if it has code, .edata if it exports, .rsrc if it has a
 * version and .reloc if it has relocations, each section in pages of its own and a multiple of 0x200
 * bytes of the file.
 */
inline std::vector<uint8_t> writePe(const TestPe &pe) {
    using Bytes = std::vector<uint8_t>;
    auto set16 = [](Bytes &b, size_t at, uint32_t v) {
        if (b.size() < at + 2)
            b.resize(at + 2);
        b[at] = uint8_t(v);
        b[at + 1] = uint8_t(v >> 8);
    };
    auto set32 = [&](Bytes &b, size_t at, uint32_t v) {
        set16(b, at, v & 0xffff);
        set16(b, at + 2, v >> 16);
    };
    auto up = [](size_t v, size_t to) { return (v + to - 1) / to * to; };
    struct Section {
        const char *name;
        uint32_t rva;
        Bytes data;
        uint32_t characteristics;
        int directory = -1; // its data directory's index, if it's one's
    };
    std::vector<Section> sections;
    uint32_t nextRva = 0x1000;

    if (!pe.imports.empty()) {
        // Descriptors (20 bytes each, then an empty one); each DLL's lookup
        // table and address table (a word per function, then 0); the names;
        // the hint/name entries.
        Bytes d;
        size_t at = 20 * (pe.imports.size() + 1);
        std::vector<size_t> lookups;
        std::vector<size_t> iats;
        for (const auto &dll : pe.imports) {
            lookups.push_back(at);
            at += 4 * (dll.second.size() + 1);
            iats.push_back(at);
            at += 4 * (dll.second.size() + 1);
        }
        d.resize(at);
        for (size_t i = 0; i < pe.imports.size(); ++i) {
            const auto &[dllName, functions] = pe.imports[i];
            const size_t name = d.size();
            d.insert(d.end(), dllName.begin(), dllName.end());
            d.push_back(0);
            if (d.size() % 2)
                d.push_back(0);
            set32(d, 20 * i, nextRva + uint32_t(lookups[i]));
            set32(d, 20 * i + 12, nextRva + uint32_t(name));
            set32(d, 20 * i + 16, nextRva + uint32_t(iats[i]));
            for (size_t k = 0; k < functions.size(); ++k) {
                const size_t hint = d.size();
                d.push_back(0);
                d.push_back(0);
                d.insert(d.end(), functions[k].begin(), functions[k].end());
                d.push_back(0);
                if (d.size() % 2)
                    d.push_back(0);
                set32(d, lookups[i] + 4 * k, nextRva + uint32_t(hint));
                set32(d, iats[i] + 4 * k, nextRva + uint32_t(hint));
            }
        }
        sections.push_back({".idata", nextRva, d, 0xc0000040, 1});
        nextRva += uint32_t(up(d.size(), 0x1000));
    }
    const uint32_t textRva = nextRva;
    if (!pe.code.empty()) {
        sections.push_back({".text", nextRva, pe.code, 0x60000020});
        nextRva += uint32_t(up(pe.code.size(), 0x1000));
    }
    if (!pe.exports.empty()) {
        // The directory (40 bytes); the address table, a word per ordinal;
        // the name pointers and their ordinals, sorted by name; the DLL's
        // name, the names and the forwarders' strings.
        std::vector<const TestPe::Export *> named;
        uint32_t count = 0;
        for (const TestPe::Export &e : pe.exports) {
            count = std::max(count, e.ordinal);
            if (!e.name.empty())
                named.push_back(&e);
        }
        std::stable_sort(named.begin(), named.end(),
                         [](const TestPe::Export *a, const TestPe::Export *b) { return a->name < b->name; });
        const size_t functions = 40;
        const size_t names = functions + 4 * size_t(count);
        const size_t ordinals = names + 4 * named.size();
        Bytes d(ordinals + 2 * named.size());
        auto text = [&](const std::string &str) {
            const auto at = uint32_t(d.size());
            d.insert(d.end(), str.begin(), str.end());
            d.push_back(0);
            return nextRva + at;
        };
        set32(d, 12, text(pe.exportName));
        set32(d, 16, 1); // the ordinals' base
        set32(d, 20, count);
        set32(d, 24, uint32_t(named.size()));
        set32(d, 28, nextRva + uint32_t(functions));
        set32(d, 32, nextRva + uint32_t(names));
        set32(d, 36, nextRva + uint32_t(ordinals));
        for (const TestPe::Export &e : pe.exports)
            set32(d, functions + 4 * size_t(e.ordinal - 1),
                  e.forwarder.empty() ? textRva + e.offset : text(e.forwarder));
        for (size_t i = 0; i < named.size(); ++i) {
            set32(d, names + 4 * i, text(named[i]->name));
            set16(d, ordinals + 2 * i, named[i]->ordinal - 1);
        }
        sections.push_back({".edata", nextRva, d, 0x40000040, 0});
        nextRva += uint32_t(up(d.size(), 0x1000));
    }
    if (!pe.version.empty()) {
        // Its type, number 1, language 0x0409: three directories of one
        // entry each, then the data entry, then the data.
        Bytes r;
        set16(r, 14, 1);
        set32(r, 16, pe.versionType);
        set32(r, 20, 0x80000000u | 0x18);
        set16(r, 0x18 + 14, 1);
        set32(r, 0x18 + 16, 1);
        set32(r, 0x18 + 20, 0x80000000u | 0x30);
        set16(r, 0x30 + 14, 1);
        set32(r, 0x30 + 16, 0x0409);
        set32(r, 0x30 + 20, 0x48);
        set32(r, 0x48, nextRva + 0x58);
        set32(r, 0x48 + 4, uint32_t(pe.version.size()));
        r.resize(0x58);
        r.insert(r.end(), pe.version.begin(), pe.version.end());
        sections.push_back({".rsrc", nextRva, r, 0x40000040, 2});
        nextRva += uint32_t(up(r.size(), 0x1000));
    }
    if (!pe.relocations.empty() && !pe.code.empty()) {
        // A block per page of 4 KB: its RVA, the block's size, then an
        // entry each, type 3 in the top four bits over the offset in the page.
        Bytes r;
        std::vector<uint32_t> rvas;
        for (const uint32_t at : pe.relocations)
            rvas.push_back(textRva + at);
        std::stable_sort(rvas.begin(), rvas.end());
        for (size_t i = 0; i < rvas.size();) {
            const uint32_t page = rvas[i] & ~0xfffu;
            const size_t block = r.size();
            r.resize(block + 8);
            for (; i < rvas.size() && (rvas[i] & ~0xfffu) == page; ++i)
                set16(r, r.size(), 0x3000 | (rvas[i] & 0xfff));
            if (r.size() % 4)
                set16(r, r.size(), 0);
            set32(r, block, page);
            set32(r, block + 4, uint32_t(r.size() - block));
        }
        sections.push_back({".reloc", nextRva, r, 0x42000040, 5});
        nextRva += uint32_t(up(r.size(), 0x1000));
    }

    Bytes f(0x400, 0);
    f[0] = 'M';
    f[1] = 'Z';
    set32(f, 0x3c, 0x80);
    set32(f, 0x80, 0x00004550);
    set16(f, 0x84, 0x14c);
    set16(f, 0x86, uint32_t(sections.size()));
    set16(f, 0x94, 224);
    // executable, 32-bit, a DLL or not; relocations not stripped
    set16(f, 0x96, (pe.dll ? 0x2102 : 0x0102) | (pe.largeAddressAware ? 0x20 : 0));
    const size_t opt = 0x98;
    set16(f, opt, 0x10b);
    if (pe.entry && !pe.code.empty())
        set32(f, opt + 16, textRva + *pe.entry);
    set32(f, opt + 28, pe.base);
    set32(f, opt + 32, 0x1000);
    set32(f, opt + 36, 0x200);
    set32(f, opt + 56, nextRva);
    set32(f, opt + 60, 0x400);
    set16(f, opt + 68, 2); // the Windows GUI subsystem
    set32(f, opt + 72, pe.stackReserve);
    set32(f, opt + 76, pe.stackCommit);
    set32(f, opt + 92, 16);
    for (const Section &s : sections)
        if (s.directory >= 0) {
            set32(f, opt + 96 + 8 * size_t(s.directory), s.rva);
            set32(f, opt + 96 + 8 * size_t(s.directory) + 4, uint32_t(s.data.size()));
        }
    for (size_t i = 0; i < sections.size(); ++i) {
        const Section &s = sections[i];
        const size_t h = opt + 224 + 40 * i;
        for (size_t k = 0; s.name[k]; ++k)
            f[h + k] = uint8_t(s.name[k]);
        const auto raw = uint32_t(up(s.data.size(), 0x200));
        set32(f, h + 8, uint32_t(s.data.size()));
        set32(f, h + 12, s.rva);
        set32(f, h + 16, raw);
        set32(f, h + 20, uint32_t(f.size()));
        set32(f, h + 36, s.characteristics);
        Bytes data = s.data;
        data.resize(raw);
        f.insert(f.end(), data.begin(), data.end());
    }
    return f;
}

} // namespace reluva::test
